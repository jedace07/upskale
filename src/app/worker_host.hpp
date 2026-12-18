#pragma once

#include "common/protocol.hpp"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QTimer>

#include <optional>

namespace Upskale
{
enum class WorkerMode {
    Prepare,
    PrepareCpu,
    Job,
    CheckBundle,
};

// Runs the inference worker as a child process and relays its typed events, so native
// inference never runs in the interface's process. finished() carries the exit code,
// whether the run was cancelled, and whether native code crashed or hung, which
// usually means the GPU driver
class WorkerHost : public QObject
{
    Q_OBJECT

public:
    explicit WorkerHost(QObject *parent = nullptr);

    // The mode of the current run, or of the last one once it has finished
    [[nodiscard]] std::optional<WorkerMode> mode() const;

    // Whether a worker process is currently owned by this host
    [[nodiscard]] bool running() const;

    // Start a setup, a bundle check, or a job that the worker reads from stdin
    void start(WorkerMode mode, const std::optional<UpscaleRequest> &request = std::nullopt);

    // Kill the worker, including a native GPU call that blocks
    void cancel();

    // Reap the worker before the window closes
    void shutdown();

Q_SIGNALS:
    void received(const Upskale::WorkerEvent &event);
    void diagnostic(const QString &text);
    void finished(int code, bool cancelled, bool crashed);

private:
    void readStdout();
    void readStderr();
    void timeout();
    void handleError(QProcess::ProcessError error);
    void handleFinished(int code, QProcess::ExitStatus status);
    void finish(int code);

    QPointer<QProcess> m_process;
    std::optional<WorkerMode> m_mode;
    QByteArray m_buffer;
    bool m_cancelled = false;
    bool m_timedOut = false;
    bool m_crashed = false;

    // Only GPU probes are timed, since a batch may rightly run for hours
    QTimer m_probeTimeout;
};
}
