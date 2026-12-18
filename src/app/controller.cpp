#include "controller.hpp"

#include "common/paths.hpp"
#include "image_queue.hpp"

#include <QDir>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcController, "upskale.controller")

// Shown before any result exists, matching the default 4x model
constexpr double defaultResultScale = 4.0;

// A typical photo shape, used while nothing is selected
constexpr double defaultAspect = 1.5;

// Actions log this until the session is ported in phase 2
void notPorted(const char *action)
{
    qCInfo(lcController) << action << "is not ported yet";
}
}

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_queue(new ImageQueue(this))
{
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    m_outputDirectory = (pictures.isEmpty() ? QDir::homePath() : pictures) + u"/Upscaled"_s;
}

QAbstractItemModel *AppController::queueModel() const
{
    return m_queue;
}

int AppController::queueCount() const
{
    return m_queue->count();
}

bool AppController::busy() const
{
    return false;
}

bool AppController::canEdit() const
{
    return true;
}

bool AppController::canStart() const
{
    return false;
}

QString AppController::statusText() const
{
    return tr("Ready");
}

double AppController::progress() const
{
    return 0.0;
}

bool AppController::indeterminate() const
{
    return false;
}

bool AppController::hasError() const
{
    return false;
}

bool AppController::cpuOnly() const
{
    return false;
}

QString AppController::diagnostics() const
{
    return {};
}

int AppController::selectedIndex() const
{
    return -1;
}

QString AppController::selectedName() const
{
    return {};
}

QUrl AppController::originalPreviewUrl() const
{
    return {};
}

QUrl AppController::resultUrl() const
{
    return {};
}

bool AppController::hasResult() const
{
    return false;
}

double AppController::resultScale() const
{
    return defaultResultScale;
}

double AppController::previewAspect() const
{
    return defaultAspect;
}

QUrl AppController::outputUrl() const
{
    return QUrl::fromLocalFile(QFileInfo(m_outputDirectory).absoluteFilePath());
}

QString AppController::outputDirectory() const
{
    return m_outputDirectory;
}

void AppController::setOutputDirectory(const QString &directory)
{
    if (directory != m_outputDirectory) {
        m_outputDirectory = directory;
        Q_EMIT settingsChanged();
    }
}

bool AppController::outputFolderOnly() const
{
    return usesMacosSandbox();
}

double AppController::outputScale() const
{
    return m_outputScale;
}

void AppController::setOutputScale(double scale)
{
    if (scale != m_outputScale) {
        m_outputScale = scale;
        Q_EMIT settingsChanged();
    }
}

int AppController::tileSize() const
{
    return m_tileSize;
}

void AppController::setTileSize(int size)
{
    if (size != m_tileSize) {
        m_tileSize = size;
        Q_EMIT settingsChanged();
    }
}

int AppController::padding() const
{
    return m_padding;
}

void AppController::setPadding(int padding)
{
    if (padding != m_padding) {
        m_padding = padding;
        Q_EMIT settingsChanged();
    }
}

QString AppController::transferFormat() const
{
    return u"application/vnd.portal.filetransfer"_s;
}

void AppController::select(int row)
{
    Q_UNUSED(row)
    notPorted("select");
}

void AppController::addUrls(const QVariantList &urls)
{
    Q_UNUSED(urls)
    notPorted("addUrls");
}

void AppController::addDrop(const QVariantList &urls, const QString &transfer)
{
    Q_UNUSED(urls)
    Q_UNUSED(transfer)
    notPorted("addDrop");
}

void AppController::removeSelected()
{
    notPorted("removeSelected");
}

void AppController::clearQueue()
{
    notPorted("clearQueue");
}

void AppController::setOutputFolder(const QUrl &url)
{
    if (url.isLocalFile()) {
        setOutputDirectory(url.toLocalFile());
    }
}

void AppController::prepare()
{
    notPorted("prepare");
}

void AppController::startBatch()
{
    notPorted("startBatch");
}

void AppController::cancel()
{
    notPorted("cancel");
}

void AppController::openOutput()
{
    notPorted("openOutput");
}

void AppController::shutdown()
{
    notPorted("shutdown");
}
}
