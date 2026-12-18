#pragma once

#include "common/protocol.hpp"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QString>

#include <optional>
#include <variant>

namespace Upskale
{
enum class WorkerMode {
    Prepare,
    PrepareCpu,
    Job,
    CheckBundle,
};

// How a worker run ended
namespace WorkerExits
{
// The worker exited by itself; a batch with failed images exits with 1
struct Exited {
    int code = 0;
};

// The executable could not be started
struct FailedToStart {
    QString error;
};

// stop() killed it because the user cancelled or the app is closing
struct Cancelled { };

// Native code crashed, which usually means the GPU driver
struct Crashed { };

// stop() killed it because it stopped responding
struct TimedOut { };
}

using WorkerExit = std::variant<WorkerExits::Exited, WorkerExits::FailedToStart, WorkerExits::Cancelled, WorkerExits::Crashed, WorkerExits::TimedOut>;

// Runs the inference worker as a child process and relays its typed events, so native
// inference never runs in the interface's process
class WorkerHost : public QObject
{
    Q_OBJECT

public:
    // Why stop() killed the worker, which finished() reports
    enum class StopReason {
        Cancelled,
        TimedOut,
    };

    explicit WorkerHost(QObject *parent = nullptr);

    // Whether a worker process is currently owned by this host
    [[nodiscard]] bool running() const;

    // Start a setup, a bundle check, or a job that the worker reads from stdin
    void start(WorkerMode mode, const std::optional<UpscaleRequest> &request = std::nullopt);

    // Kill the worker, including a native GPU call that blocks
    void stop(StopReason reason);

    // Reap the worker before the window closes
    void shutdown();

Q_SIGNALS:
    void received(const Upskale::WorkerEvent &event);
    void diagnostic(const QString &text);

    // Emitted once per start(), after the last event, when running() is false again
    void finished(const Upskale::WorkerExit &exit);

private:
    void readStdout();
    void readStderr();
    void handleError(QProcess::ProcessError error);
    void handleFinished(int code, QProcess::ExitStatus status);
    void finish(const WorkerExit &exit);

    QPointer<QProcess> m_process;
    QByteArray m_buffer;
    std::optional<StopReason> m_stopReason;
};
}
