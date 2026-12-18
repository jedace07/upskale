#pragma once

#include "common/protocol.hpp"
#include "image_queue.hpp"
#include "settings.hpp"

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace Upskale
{
class WorkerHost;

// Queue, batch and setup state for one desktop session, independent of the interface;
// stateChanged() covers busy, status and readiness, selectionChanged() the selected
// image and its result, settingsChanged() the preferences and diagnosticsChanged()
// the log
class Session : public QObject
{
    Q_OBJECT

public:
    explicit Session(QObject *parent = nullptr);

    [[nodiscard]] ImageQueue *queue() const;
    [[nodiscard]] WorkerHost *worker() const;

    // Whether a worker is running, for setup or a batch
    [[nodiscard]] bool busy() const;

    // Whether the queue and preferences may change; setup does not lock them
    [[nodiscard]] bool canEdit() const;

    // Whether a batch can start; resizing at or below 1x needs no model or GPU
    [[nodiscard]] bool canStart() const;

    [[nodiscard]] QString status() const;
    [[nodiscard]] double progress() const;
    [[nodiscard]] bool indeterminate() const;
    [[nodiscard]] bool hasError() const;

    // Whether batches will run on the CPU because setup found no usable GPU
    [[nodiscard]] bool cpuOnly() const;

    [[nodiscard]] const QStringList &logs() const;

    // The selected row, or -1, and the entry shown in the comparison view
    [[nodiscard]] int selected() const;
    [[nodiscard]] const QueueEntry *selectedEntry() const;

    // The output folder as an absolute path
    [[nodiscard]] QString outputPath() const;

    // Preferences, which ignore invalid values and changes while a batch runs
    [[nodiscard]] QString outputDirectory() const;
    void setOutputDirectory(const QString &directory);
    [[nodiscard]] double outputScale() const;
    void setOutputScale(double scale);
    [[nodiscard]] int tileSize() const;
    void setTileSize(int size);
    [[nodiscard]] int padding() const;
    void setPadding(int padding);

    // Select an image for before/after comparison, or -1 for none
    void select(int row);

    // Expand folders without recursing and append the supported images
    void addPaths(const QStringList &paths);

    // Remove the selected image without deleting its files
    void removeSelected();

    // Clear the queue without deleting source or output files
    void clearQueue();

    // Check the model and probe the backend in the worker, the GPU unless told not to
    void prepare(bool cpu = false);

    // Snapshot the queue and preferences, then start the worker on them
    void startBatch();

    // Stop the native worker immediately
    void cancel();

    // Show an error in the status bar and the diagnostics log
    void reportError(const QString &message);

    // Append text to the diagnostics log, keeping the most recent lines
    void log(const QString &message);

    // Reap the worker and persist preferences; safe to call more than once
    void shutdown();

Q_SIGNALS:
    void stateChanged();
    void settingsChanged();
    void selectionChanged();
    void diagnosticsChanged();

private:
    void loadSettings();
    void saveSettings();
    void startJob(const std::vector<int> &rows);
    void handleEvent(const WorkerEvent &event);
    void handleFinished(int code, bool cancelled, bool crashed);
    void applyRuntime(const Events::RuntimeReady &event);
    void applyEngine(const Events::EngineReady &event);
    bool recoverOnCpu();
    void dropGpu();
    void settleBatch(const UpscaleRequest &request, bool cancelled);
    void setError(const QString &message);
    void showProgress(int index, int done, int total, int images);

    Settings m_settings;
    ImageQueue *m_queue;
    WorkerHost *m_worker;

    // Setup and batch progress
    std::optional<UpscaleRequest> m_request;
    bool m_preparing = false;
    bool m_modelReady = false;
    bool m_runtimeReady = false;

    // Where batches run; a GPU that crashes or fails is dropped until setup is retried
    QString m_backend;
    bool m_gpu = false;

    // Queue row of each image in the running request, which may skip finished rows
    std::vector<int> m_rows;
    double m_progress = 0.0;
    bool m_indeterminate = false;
    QElapsedTimer m_clock;

    // Tells a clean exit apart from a worker that died without saying why
    bool m_terminalEvent = false;

    // What the interface shows
    int m_selected = -1;
    bool m_hasError = false;
    QString m_status;
    QStringList m_logs;

    // Preferences
    QString m_output;
    int m_tileSize = 0;
    int m_padding = 0;
    double m_outputScale = 0.0;
};
}
