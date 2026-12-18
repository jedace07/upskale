#include "worker_host.hpp"

#include <QCoreApplication>
#include <QDir>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// How long closing the window waits for a killed worker to exit
constexpr int shutdownWaitMs = 3000;

QString modeArgument(WorkerMode mode)
{
    switch (mode) {
    case WorkerMode::Prepare:
        return u"--prepare"_s;
    case WorkerMode::PrepareCpu:
        return u"--prepare-cpu"_s;
    case WorkerMode::Job:
        return u"--job"_s;
    case WorkerMode::CheckBundle:
        return u"--check-bundle"_s;
    }
    Q_UNREACHABLE_RETURN(QString());
}

// The worker installed beside the app, unless UPSKALE_WORKER points elsewhere
QString workerExecutable()
{
    if (const QString override = qEnvironmentVariable("UPSKALE_WORKER"); !override.isEmpty()) {
        return override;
    }
#ifdef Q_OS_WIN
    constexpr auto name = "upskale-worker.exe"_L1;
#else
    constexpr auto name = "upskale-worker"_L1;
#endif
    return QDir(QCoreApplication::applicationDirPath()).filePath(name);
}
}

WorkerHost::WorkerHost(QObject *parent)
    : QObject(parent)
{
}

bool WorkerHost::running() const
{
    return !m_process.isNull();
}

void WorkerHost::start(WorkerMode mode, const std::optional<UpscaleRequest> &request)
{
    Q_ASSERT_X(!running(), "WorkerHost::start", "a worker is already running");
    Q_ASSERT_X((mode == WorkerMode::Job) == request.has_value(), "WorkerHost::start", "a request is required for a job and only for a job");
    if (running()) {
        return;
    }

    m_buffer.clear();
    m_stopReason.reset();

    auto *process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::readyReadStandardOutput, this, &WorkerHost::readStdout);
    connect(process, &QProcess::readyReadStandardError, this, &WorkerHost::readStderr);
    connect(process, &QProcess::finished, this, &WorkerHost::handleFinished);
    connect(process, &QProcess::errorOccurred, this, &WorkerHost::handleError);

    process->start(workerExecutable(), {modeArgument(mode)});

    // QProcess buffers the request until the child starts, and closing stdin ends it
    if (request) {
        process->write(encodeRequest(*request));
    }
    process->closeWriteChannel();
}

void WorkerHost::stop(StopReason reason)
{
    if (m_process) {
        m_stopReason = reason;
        m_process->kill();
    }
}

void WorkerHost::shutdown()
{
    const QPointer<QProcess> process = m_process;
    if (process) {
        stop(StopReason::Cancelled);
        process->waitForFinished(shutdownWaitMs);
    }
}

void WorkerHost::readStdout()
{
    if (!m_process) {
        return;
    }

    // Output arrives in arbitrary chunks, so keep any unfinished line for next time
    m_buffer += m_process->readAllStandardOutput();
    qsizetype newline = 0;
    while ((newline = m_buffer.indexOf('\n')) >= 0) {
        const QByteArray line = m_buffer.first(newline);
        m_buffer.remove(0, newline + 1);

        const auto decoded = decodeEvent(line);
        if (!decoded) {
            Q_EMIT diagnostic(u"Invalid worker event: "_s + QString::fromUtf8(line));
            continue;
        }

        // Not an event, so it is native output
        if (!decoded->has_value()) {
            if (const QString text = QString::fromUtf8(line); !text.trimmed().isEmpty()) {
                Q_EMIT diagnostic(text);
            }
            continue;
        }

        Q_EMIT received(**decoded);
    }
}

void WorkerHost::readStderr()
{
    if (m_process) {
        Q_EMIT diagnostic(QString::fromUtf8(m_process->readAllStandardError()));
    }
}

void WorkerHost::handleError(QProcess::ProcessError error)
{
    // Every other error is followed by finished(), which handles it there
    if (error == QProcess::FailedToStart && m_process) {
        finish(WorkerExits::FailedToStart{.error = m_process->errorString()});
    }
}

void WorkerHost::handleFinished(int code, QProcess::ExitStatus status)
{
    if (!m_process) {
        return;
    }

    // Drain whatever the worker wrote right before exiting
    readStdout();
    readStderr();

    // A kill that was asked for also exits as a crash, so it is reported for its reason
    if (m_stopReason == StopReason::Cancelled) {
        finish(WorkerExits::Cancelled{});
    } else if (m_stopReason == StopReason::TimedOut) {
        finish(WorkerExits::TimedOut{});
    } else if (status == QProcess::CrashExit) {
        finish(WorkerExits::Crashed{});
    } else {
        finish(WorkerExits::Exited{.code = code});
    }
}

void WorkerHost::finish(const WorkerExit &exit)
{
    QProcess *process = m_process;
    if (process == nullptr) {
        return;
    }

    m_process = nullptr;
    process->deleteLater();
    Q_EMIT finished(exit);
}
}
