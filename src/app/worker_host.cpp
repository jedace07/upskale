#include "worker_host.hpp"

#include <QCoreApplication>
#include <QDir>

#include <chrono>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace Upskale
{
namespace
{
// Generous enough for a cold driver, short enough to surface a hung GPU probe
constexpr auto probeTimeout = 30s;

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
    m_probeTimeout.setSingleShot(true);
    connect(&m_probeTimeout, &QTimer::timeout, this, &WorkerHost::timeout);
}

std::optional<WorkerMode> WorkerHost::mode() const
{
    return m_mode;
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

    m_mode = mode;
    m_buffer.clear();
    m_cancelled = false;
    m_timedOut = false;
    m_crashed = false;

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

void WorkerHost::cancel()
{
    if (m_process) {
        m_cancelled = true;
        m_process->kill();
    }
}

void WorkerHost::shutdown()
{
    const QPointer<QProcess> process = m_process;
    if (process) {
        cancel();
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

        // A setup run only starts its GPU probe once the model is in place
        const WorkerEvent &event = **decoded;
        if ((m_mode == WorkerMode::Prepare || m_mode == WorkerMode::PrepareCpu) && std::holds_alternative<Events::ModelReady>(event)) {
            m_probeTimeout.start(probeTimeout);
        }
        Q_EMIT received(event);
    }
}

void WorkerHost::readStderr()
{
    if (m_process) {
        Q_EMIT diagnostic(QString::fromUtf8(m_process->readAllStandardError()));
    }
}

void WorkerHost::timeout()
{
    m_timedOut = true;
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(probeTimeout).count();
    Q_EMIT received(Events::Error{.message = tr("GPU setup check timed out after %1 seconds.").arg(seconds)});
    if (m_process) {
        m_process->kill();
    }
}

void WorkerHost::handleError(QProcess::ProcessError error)
{
    // Every other error is followed by finished(), which handles it there
    if (error == QProcess::FailedToStart && m_process) {
        Q_EMIT received(Events::Error{.message = m_process->errorString()});
        finish(-1);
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

    // A kill that was asked for also counts as a crash, but is not one to report
    if (status == QProcess::CrashExit && !m_cancelled && !m_timedOut) {
        m_crashed = true;
        Q_EMIT received(Events::Error{.message = tr("The native ncnn worker crashed. See details below.")});
    }
    finish(code);
}

void WorkerHost::finish(int code)
{
    QProcess *process = m_process;
    if (process == nullptr) {
        return;
    }

    m_probeTimeout.stop();
    m_process = nullptr;
    process->deleteLater();
    Q_EMIT finished(code, m_cancelled, m_crashed || m_timedOut);
}
}
