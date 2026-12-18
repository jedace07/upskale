#include "controller.hpp"

#include "common/paths.hpp"
#include "file_transfer.hpp"
#include "image_queue.hpp"
#include "preview.hpp"
#include "session.hpp"

#include <QDesktopServices>
#include <QFileInfo>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Shown before any result exists, matching the default 4x model
constexpr double defaultResultScale = 4.0;

// A typical photo shape, used while nothing is selected
constexpr double defaultAspect = 1.5;

// Keep the local files among URLs, which QML hands over as strings or QUrl values
QStringList localPaths(const QVariantList &urls)
{
    QStringList paths;
    for (const QVariant &value : urls) {
        const QUrl url = value.metaType() == QMetaType::fromType<QUrl>() ? value.toUrl() : QUrl(value.toString());
        if (url.isLocalFile()) {
            paths.append(url.toLocalFile());
        }
    }
    return paths;
}
}

AppController::AppController(Session *session, QObject *parent)
    : QObject(parent)
    , m_session(session)
{
    // The session's signals drive every binding
    connect(session, &Session::stateChanged, this, &AppController::stateChanged);
    connect(session, &Session::settingsChanged, this, &AppController::settingsChanged);
    connect(session, &Session::selectionChanged, this, &AppController::selectionChanged);
    connect(session, &Session::diagnosticsChanged, this, &AppController::diagnosticsChanged);
}

QAbstractItemModel *AppController::queueModel() const
{
    return m_session->queue();
}

int AppController::queueCount() const
{
    return m_session->queue()->count();
}

bool AppController::busy() const
{
    return m_session->busy();
}

bool AppController::canEdit() const
{
    return m_session->canEdit();
}

bool AppController::canStart() const
{
    return m_session->canStart();
}

QString AppController::statusText() const
{
    return m_session->status();
}

double AppController::progress() const
{
    return m_session->progress();
}

bool AppController::indeterminate() const
{
    return m_session->indeterminate();
}

bool AppController::hasError() const
{
    return m_session->hasError();
}

bool AppController::cpuOnly() const
{
    return m_session->cpuOnly();
}

QString AppController::diagnostics() const
{
    return m_session->logs().join(u'\n');
}

int AppController::selectedIndex() const
{
    return m_session->selected();
}

QString AppController::selectedName() const
{
    const QueueEntry *entry = m_session->selectedEntry();
    return entry != nullptr ? QFileInfo(entry->path).fileName() : QString();
}

QUrl AppController::originalPreviewUrl() const
{
    const QueueEntry *entry = m_session->selectedEntry();
    return entry != nullptr ? previewUrl(entry->path) : QUrl();
}

QUrl AppController::resultUrl() const
{
    const QueueEntry *entry = m_session->selectedEntry();
    return entry != nullptr && !entry->output.isEmpty() ? QUrl::fromLocalFile(entry->output) : QUrl();
}

bool AppController::hasResult() const
{
    const QueueEntry *entry = m_session->selectedEntry();
    return entry != nullptr && !entry->output.isEmpty();
}

double AppController::resultScale() const
{
    const QueueEntry *entry = m_session->selectedEntry();
    return entry != nullptr && entry->outputScale ? *entry->outputScale : defaultResultScale;
}

double AppController::previewAspect() const
{
    const QueueEntry *entry = m_session->selectedEntry();
    return entry != nullptr ? imageAspect(entry->path) : defaultAspect;
}

QUrl AppController::outputUrl() const
{
    return QUrl::fromLocalFile(m_session->outputPath());
}

QString AppController::outputDirectory() const
{
    return m_session->outputDirectory();
}

void AppController::setOutputDirectory(const QString &directory)
{
    m_session->setOutputDirectory(directory);
}

bool AppController::outputFolderOnly() const
{
    return usesMacosSandbox();
}

double AppController::outputScale() const
{
    return m_session->outputScale();
}

void AppController::setOutputScale(double scale)
{
    m_session->setOutputScale(scale);
}

int AppController::tileSize() const
{
    return m_session->tileSize();
}

void AppController::setTileSize(int size)
{
    m_session->setTileSize(size);
}

int AppController::padding() const
{
    return m_session->padding();
}

void AppController::setPadding(int padding)
{
    m_session->setPadding(padding);
}

QString AppController::transferFormat() const
{
    return Upskale::transferFormat;
}

void AppController::select(int row)
{
    m_session->select(row);
}

void AppController::addUrls(const QVariantList &urls)
{
    m_session->addPaths(localPaths(urls));
}

void AppController::addDrop(const QVariantList &urls, const QString &transfer)
{
    QStringList paths = localPaths(urls);
    if (paths.isEmpty()) {
        paths = retrieveFiles(transfer);
    }
    m_session->addPaths(paths);
}

void AppController::removeSelected()
{
    m_session->removeSelected();
}

void AppController::clearQueue()
{
    m_session->clearQueue();
}

void AppController::setOutputFolder(const QUrl &url)
{
    if (url.isLocalFile()) {
        m_session->setOutputDirectory(url.toLocalFile());
    }
}

void AppController::prepare()
{
    m_session->prepare();
}

void AppController::startBatch()
{
    m_session->startBatch();
}

void AppController::cancel()
{
    m_session->cancel();
}

void AppController::openOutput()
{
    const QString path = m_session->outputPath();
    if (!QFileInfo(path).isDir()) {
        m_session->reportError(tr("The output folder has not been created yet."));
    } else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        m_session->reportError(tr("Could not open the output folder."));
    }
}

void AppController::shutdown()
{
    m_session->shutdown();
}
}
