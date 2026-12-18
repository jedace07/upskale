#pragma once

#include <QAbstractItemModel>
#include <QObject>
#include <QString>
#include <QUrl>
#include <QVariantList>
#include <QtQmlIntegration>

namespace Upskale
{
class ImageQueue;

// The QML view model: exposes session state and actions to QML and holds no state of
// its own once the session is ported; until then it keeps placeholder values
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

    // Preferences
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
    [[nodiscard]] bool busy() const;
    [[nodiscard]] bool canEdit() const;
    [[nodiscard]] bool canStart() const;
    [[nodiscard]] QString statusText() const;
    [[nodiscard]] double progress() const;
    [[nodiscard]] bool indeterminate() const;
    [[nodiscard]] bool hasError() const;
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

    // Install the default model and probe the GPU again, even after it failed
    Q_INVOKABLE void prepare();

    // Start processing the queue
    Q_INVOKABLE void startBatch();

    // Stop the native worker immediately
    Q_INVOKABLE void cancel();

    // Reveal the output folder in the desktop file manager
    Q_INVOKABLE void openOutput();

    // Reap the worker and persist preferences before the window closes
    Q_INVOKABLE void shutdown();

Q_SIGNALS:
    void stateChanged();
    void settingsChanged();
    void selectionChanged();
    void diagnosticsChanged();

private:
    ImageQueue *m_queue;

    // Placeholder preferences, which move into the session in phase 2
    QString m_outputDirectory;
    double m_outputScale = 4.0;
    int m_tileSize = 128;
    int m_padding = 16;
};
}
