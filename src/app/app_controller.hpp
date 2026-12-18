#pragma once

#include "common/protocol.hpp"
#include "image_queue.hpp"
#include "preferences.hpp"
#include "worker_host.hpp"

#include <QAbstractItemModel>
#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration>

#include <memory>
#include <optional>
#include <variant>
#include <vector>

namespace Upskale
{
// The QML view model, which holds the queue, batch and setup state of one desktop
// session. stateChanged() covers busy, status and readiness, selectionChanged() the
// selected image and its result, settingsChanged() the preferences and
// diagnosticsChanged() the log
class AppController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The application creates its controller")

    // Queue and status
    Q_PROPERTY(QAbstractItemModel *queueModel READ queueModel CONSTANT FINAL)
    Q_PROPERTY(int queueCount READ queueCount NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool canEdit READ canEdit NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool canStart READ canStart NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString statusText READ statusText NOTIFY stateChanged FINAL)
    Q_PROPERTY(double progress READ progress NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool indeterminate READ indeterminate NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool hasError READ hasError NOTIFY stateChanged FINAL)
    Q_PROPERTY(bool cpuOnly READ cpuOnly NOTIFY stateChanged FINAL)
    Q_PROPERTY(QString diagnostics READ diagnostics NOTIFY diagnosticsChanged FINAL)

    // Selection
    Q_PROPERTY(int selectedIndex READ selectedIndex NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QString selectedName READ selectedName NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QUrl originalPreviewUrl READ originalPreviewUrl NOTIFY selectionChanged FINAL)
    Q_PROPERTY(QUrl resultUrl READ resultUrl NOTIFY selectionChanged FINAL)
    Q_PROPERTY(bool hasResult READ hasResult NOTIFY selectionChanged FINAL)
    Q_PROPERTY(double resultScale READ resultScale NOTIFY selectionChanged FINAL)
    Q_PROPERTY(double previewAspect READ previewAspect NOTIFY selectionChanged FINAL)

    // Preferences, which ignore invalid values and changes while a batch runs
    Q_PROPERTY(QUrl outputUrl READ outputUrl NOTIFY settingsChanged FINAL)
    Q_PROPERTY(QString outputDirectory READ outputDirectory WRITE setOutputDirectory NOTIFY settingsChanged FINAL)
    Q_PROPERTY(bool outputFolderOnly READ outputFolderOnly CONSTANT FINAL)
    Q_PROPERTY(double outputScale READ outputScale WRITE setOutputScale NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int tileSize READ tileSize WRITE setTileSize NOTIFY settingsChanged FINAL)
    Q_PROPERTY(int padding READ padding WRITE setPadding NOTIFY settingsChanged FINAL)

    // The MIME type a sandboxed drop carries the file transfer portal's key in
    Q_PROPERTY(QString transferFormat READ transferFormat CONSTANT FINAL)

public:
    explicit AppController(QObject *parent = nullptr);

    [[nodiscard]] QAbstractItemModel *queueModel() const;
    [[nodiscard]] int queueCount() const;

    // Whether a worker is running, for setup or a batch
    [[nodiscard]] bool busy() const;

    // Whether the queue and preferences may change; setup does not lock them
    [[nodiscard]] bool canEdit() const;

    // Whether a batch can start; resizing at or below 1x needs no model or GPU
    [[nodiscard]] bool canStart() const;

    [[nodiscard]] QString statusText() const;
    [[nodiscard]] double progress() const;
    [[nodiscard]] bool indeterminate() const;
    [[nodiscard]] bool hasError() const;

    // Whether batches will run on the CPU because setup found no usable GPU
    [[nodiscard]] bool cpuOnly() const;

    [[nodiscard]] QString diagnostics() const;

    [[nodiscard]] int selectedIndex() const;
    [[nodiscard]] QString selectedName() const;
    [[nodiscard]] QUrl originalPreviewUrl() const;
    [[nodiscard]] QUrl resultUrl() const;
    [[nodiscard]] bool hasResult() const;
    [[nodiscard]] double resultScale() const;
    [[nodiscard]] double previewAspect() const;

    [[nodiscard]] QUrl outputUrl() const;
    [[nodiscard]] QString outputDirectory() const;
    void setOutputDirectory(const QString &directory);
    [[nodiscard]] bool outputFolderOnly() const;
    [[nodiscard]] double outputScale() const;
    void setOutputScale(double scale);
    [[nodiscard]] int tileSize() const;
    void setTileSize(int size);
    [[nodiscard]] int padding() const;
    void setPadding(int padding);

    [[nodiscard]] QString transferFormat() const;

    // Select an image for before/after comparison, or -1 for none
    Q_INVOKABLE void select(int row);

    // Accept local file and folder URLs from native dialogs
    Q_INVOKABLE void addUrls(const QVariantList &urls);

    // Accept dropped files, asking the portal for them when Qt could not
    Q_INVOKABLE void addDrop(const QVariantList &urls, const QString &transfer);

    // Remove the selected image without deleting its files
    Q_INVOKABLE void removeSelected();

    // Clear the queue without deleting source or output files
    Q_INVOKABLE void clearQueue();

    // Apply a folder URL returned by the native portal
    Q_INVOKABLE void setOutputFolder(const QUrl &url);

    // Check the model and probe the GPU again, even after it failed
    Q_INVOKABLE void prepare();

    // Snapshot the queue and preferences, then start the worker on them
    Q_INVOKABLE void startBatch();

    // Stop the native worker immediately
    Q_INVOKABLE void cancel();

    // Reveal the output folder in the desktop file manager
    Q_INVOKABLE void openOutput();

    // Reap the worker and persist preferences; safe to call more than once
    Q_INVOKABLE void shutdown();

Q_SIGNALS:
    void stateChanged();
    void settingsChanged();
    void selectionChanged();
    void diagnosticsChanged();

private:
    // What a worker run reports before it exits
    struct Run {
        // Whether the worker said how the run ended, which tells a clean exit apart
        // from a worker that died without saying why
        bool reported = false;
    };

    // Setup checks the model, then probes the GPU unless told not to
    struct Preparing : Run {
        bool gpu = true;
        // Only runs while the probe does, which starts once the model is in place
        std::unique_ptr<QTimer> probeTimeout;
    };

    // A batch, with the queue row of each of its images, which may skip finished rows
    struct Running : Run {
        UpscaleRequest request;
        std::vector<int> rows;
        QElapsedTimer clock;
    };

    struct Idle { };

    // Where batches run, once setup has found out
    struct Engine {
        QString backend;
        bool gpu = false;
    };

    [[nodiscard]] const QueueEntry *selectedEntry() const;
    [[nodiscard]] QString outputPath() const;
    [[nodiscard]] Run *currentRun();

    void addPaths(const QStringList &paths);
    void startPrepare(bool gpu);
    void startJob(const std::vector<int> &rows);
    void handleEvent(const WorkerEvent &event);
    void handleExit(const WorkerExit &exit);
    void startProbeTimeout();
    void probeTimedOut();
    void applyRuntime(const Events::RuntimeReady &event);
    void applyEngine(const Events::EngineReady &event);
    bool recoverOnCpu();
    void dropGpu();
    void settleBatch(const UpscaleRequest &request, bool cancelled);
    void failRun(const QString &message);
    void reportError(const QString &message);
    void setError(const QString &message);
    void log(const QString &message);
    void showProgress(const Running &running, const Events::Progress &progress);

    Preferences m_preferences;
    ImageQueue *m_queue;
    WorkerHost *m_worker;
    std::variant<Idle, Preparing, Running> m_state;

    // A GPU that crashes or fails is dropped until setup runs again
    std::optional<Engine> m_engine;

    // What the interface shows
    double m_progress = 0.0;
    bool m_indeterminate = false;
    int m_selected = -1;
    bool m_hasError = false;
    QString m_status;
    QStringList m_logs;
};
}
