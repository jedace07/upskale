#include "session.hpp"

#include "common/macos_sandbox.hpp"
#include "common/paths.hpp"
#include "worker_host.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

#include <algorithm>
#include <array>
#include <cmath>
#include <numeric>
#include <variant>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Limits on preferences, which mirror the choices the interface offers
constexpr std::array tileSizes{32, 64, 128, 256, 512};

// Defaults for a first launch or for a stored value that is out of range
constexpr int defaultTileSize = 128;
constexpr int defaultPadding = 16;

// Enough history to diagnose a failure without the log growing forever
constexpr qsizetype maxLogLines = 500;

// Image types the queue accepts, which every platform's Qt can decode
const QSet<QString> &supportedSuffixes()
{
    static const QSet<QString> suffixes{u"png"_s, u"jpg"_s, u"jpeg"_s, u"webp"_s, u"tif"_s, u"tiff"_s, u"bmp"_s};
    return suffixes;
}

bool isSupportedImage(const QFileInfo &info)
{
    return info.isFile() && supportedSuffixes().contains(info.suffix().toLower());
}

// An absolute path with a leading ~ expanded and symbolic links resolved where it exists
QString resolvePath(const QString &path)
{
    QString expanded = path;
    if (expanded == u'~' || expanded.startsWith("~/"_L1)) {
        expanded.replace(0, 1, QDir::homePath());
    }
    const QFileInfo info(expanded);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

// Visits a variant with one lambda per alternative
template<typename... Handlers>
struct Overloaded : Handlers... { // NOLINT(misc-multiple-inheritance)
    using Handlers::operator()...;
};
}

Session::Session(QObject *parent)
    : QObject(parent)
    , m_queue(new ImageQueue(this))
    , m_worker(new WorkerHost(this))
    , m_status(tr("Ready"))
{
    connect(m_queue, &ImageQueue::changed, this, &Session::stateChanged);
    connect(m_worker, &WorkerHost::received, this, &Session::handleEvent);
    connect(m_worker, &WorkerHost::diagnostic, this, &Session::log);
    connect(m_worker, &WorkerHost::finished, this, &Session::handleFinished);
    loadSettings();
}

void Session::loadSettings()
{
    if (usesMacosSandbox()) {
        m_output = QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)).filePath(u"Upscaled"_s);
    } else {
        const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
        m_output = m_settings.text("output", QDir(pictures.isEmpty() ? QDir::homePath() : pictures).filePath(u"Upscaled"_s));
    }

    const int tile = m_settings.integer("tileSize", defaultTileSize);
    m_tileSize = std::ranges::contains(tileSizes, tile) ? tile : defaultTileSize;

    const int padding = m_settings.integer("padding", defaultPadding);
    m_padding = 0 <= padding && padding <= maxPadding ? padding : defaultPadding;

    const double scale = m_settings.number("outputScale", maxOutputScale);
    m_outputScale = minOutputScale <= scale && scale <= maxOutputScale ? scale : maxOutputScale;
}

void Session::saveSettings()
{
    if (!usesMacosSandbox()) {
        m_settings.setValue("output", m_output);
    }
    m_settings.setValue("tileSize", m_tileSize);
    m_settings.setValue("padding", m_padding);
    m_settings.setValue("outputScale", m_outputScale);
}

ImageQueue *Session::queue() const
{
    return m_queue;
}

WorkerHost *Session::worker() const
{
    return m_worker;
}

bool Session::busy() const
{
    return m_worker->running();
}

bool Session::canEdit() const
{
    return !busy() || m_preparing;
}

bool Session::canStart() const
{
    return !busy() && m_queue->count() > 0 && !m_output.trimmed().isEmpty() && (m_outputScale <= 1 || (m_modelReady && m_runtimeReady));
}

QString Session::status() const
{
    return m_status;
}

double Session::progress() const
{
    return m_progress;
}

bool Session::indeterminate() const
{
    return m_indeterminate;
}

bool Session::hasError() const
{
    return m_hasError;
}

bool Session::cpuOnly() const
{
    return m_runtimeReady && !m_gpu;
}

const QStringList &Session::logs() const
{
    return m_logs;
}

int Session::selected() const
{
    return m_selected;
}

const QueueEntry *Session::selectedEntry() const
{
    return m_selected >= 0 ? &m_queue->entries().at(static_cast<std::size_t>(m_selected)) : nullptr;
}

QString Session::outputPath() const
{
    return resolvePath(m_output);
}

QString Session::outputDirectory() const
{
    return m_output;
}

void Session::setOutputDirectory(const QString &directory)
{
    if (canEdit() && directory != m_output) {
        m_output = directory;
        Q_EMIT settingsChanged();
        Q_EMIT stateChanged();
    }
}

double Session::outputScale() const
{
    return m_outputScale;
}

void Session::setOutputScale(double scale)
{
    const bool valid = std::isfinite(scale) && minOutputScale <= scale && scale <= maxOutputScale;
    if (canEdit() && valid && scale != m_outputScale) {
        m_outputScale = scale;
        Q_EMIT settingsChanged();
        Q_EMIT stateChanged();
    }
}

int Session::tileSize() const
{
    return m_tileSize;
}

void Session::setTileSize(int size)
{
    if (canEdit() && std::ranges::contains(tileSizes, size)) {
        m_tileSize = size;
        Q_EMIT settingsChanged();
    }
}

int Session::padding() const
{
    return m_padding;
}

void Session::setPadding(int padding)
{
    if (canEdit() && 0 <= padding && padding <= maxPadding) {
        m_padding = padding;
        Q_EMIT settingsChanged();
    }
}

void Session::select(int row)
{
    if (-1 <= row && row < m_queue->count() && row != m_selected) {
        m_selected = row;
        Q_EMIT selectionChanged();
    }
}

void Session::addPaths(const QStringList &paths)
{
    if (!canEdit()) {
        return;
    }

    QStringList images;
    for (const QString &path : paths) {
        const QFileInfo info(resolvePath(path));
        if (!info.isDir()) {
            if (isSupportedImage(info)) {
                images.append(info.filePath());
            }
            continue;
        }

        // Folders add the images directly inside them, in name order
        QStringList children = QDir(info.filePath()).entryList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
        std::ranges::sort(children);
        for (const QString &child : std::as_const(children)) {
            const QFileInfo childInfo(resolvePath(QDir(info.filePath()).filePath(child)));
            if (isSupportedImage(childInfo)) {
                images.append(childInfo.filePath());
            }
        }
    }

    // A drop the app cannot read would otherwise do nothing at all
    if (!paths.isEmpty() && images.isEmpty()) {
        reportError(tr("No supported images were found."));
        return;
    }

    m_queue->append(images);

    // Show the first image straight away so the comparison view is not empty
    if (m_selected < 0 && m_queue->count() > 0) {
        select(0);
    }

    m_status = m_queue->count() == 1 ? tr("1 image ready") : tr("%1 images ready").arg(m_queue->count());
    m_hasError = false;
    Q_EMIT stateChanged();
}

void Session::removeSelected()
{
    if (!canEdit() || m_selected < 0) {
        return;
    }

    // Deselect first so nothing reads the row while it is being removed
    const int row = m_selected;
    m_selected = -1;
    m_queue->remove(row);

    // Move to the next image, or the new last one if the last was removed
    select(std::min(row, m_queue->count() - 1));
    Q_EMIT selectionChanged();
}

void Session::clearQueue()
{
    if (canEdit()) {
        m_selected = -1;
        m_queue->clear();
        Q_EMIT selectionChanged();
    }
}

void Session::prepare(bool cpu)
{
    if (busy()) {
        return;
    }

    m_preparing = true;
    m_runtimeReady = false;
    m_terminalEvent = false;
    m_hasError = false;
    m_status = tr("Setting up…");

    m_worker->start(cpu ? WorkerMode::PrepareCpu : WorkerMode::Prepare);
    Q_EMIT stateChanged();
}

void Session::startBatch()
{
    if (canStart()) {
        std::vector<int> rows(static_cast<std::size_t>(m_queue->count()));
        std::ranges::iota(rows, 0);
        startJob(rows);
    }
}

void Session::startJob(const std::vector<int> &rows)
{
    UpscaleRequest request;
    for (const int row : rows) {
        request.images.append(m_queue->entries().at(static_cast<std::size_t>(row)).path);
    }
    request.outputDir = outputPath();
    request.outputScale = m_outputScale;
    request.tileSize = m_tileSize;
    request.padding = m_padding;
    request.allowGpu = m_gpu;

    // Sharing the files with the sandboxed worker can still fail here
    if (usesMacosSandbox()) {
        auto bookmarks = shareJobPaths(request.images, request.outputDir);
        if (!bookmarks) {
            reportError(bookmarks.error());
            return;
        }
        request.sandboxBookmarks = std::move(*bookmarks);
    }

    m_request = request;
    m_rows = rows;
    m_preparing = false;
    m_terminalEvent = false;
    m_hasError = false;

    for (const int row : rows) {
        m_queue->updateEntry(row, EntryState::Queued);
    }
    Q_EMIT selectionChanged();

    // Indeterminate until the first tile reports, since loading the model takes a moment
    m_progress = 0.0;
    m_indeterminate = true;
    m_status = request.outputScale <= 1 ? tr("Resizing images…") : tr("Loading the model…");
    m_clock.start();

    m_worker->start(WorkerMode::Job, request);
    Q_EMIT stateChanged();
}

void Session::cancel()
{
    m_worker->cancel();
}

void Session::handleEvent(const WorkerEvent &event)
{
    std::visit(Overloaded{
                   [this](const Events::ModelReady &) {
                       m_modelReady = true;
                   },
                   [this](const Events::RuntimeReady &ready) {
                       applyRuntime(ready);
                   },
                   [this](const Events::EngineReady &ready) {
                       applyEngine(ready);
                   },
                   [this](const Events::Status &status) {
                       m_status = status.message;
                   },
                   [this](const Events::Started &started) {
                       m_queue->updateEntry(m_rows.at(static_cast<std::size_t>(started.index)), EntryState::Processing);
                       m_status = tr("Processing %1…").arg(QFileInfo(started.source).fileName());
                   },
                   [this](const Events::Progress &progress) {
                       // Progress without a batch belongs to a run that already finished
                       if (m_request) {
                           showProgress(progress.index, progress.done, progress.total, static_cast<int>(m_request->images.size()));
                       }
                   },
                   [this](const Events::Saved &saved) {
                       m_queue->updateEntry(m_rows.at(static_cast<std::size_t>(saved.index)), EntryState::Done, saved.output, saved.outputScale);
                       log(u"Saved: "_s + saved.output);
                       Q_EMIT selectionChanged();
                   },
                   [this](const Events::ImageError &error) {
                       m_queue->updateEntry(m_rows.at(static_cast<std::size_t>(error.index)), EntryState::Failed, {}, std::nullopt, error.message);
                       log(error.message);
                   },
                   [this](const Events::Error &error) {
                       m_terminalEvent = true;
                       setError(error.message);
                       if (m_preparing) {
                           m_runtimeReady = false;
                       }
                   },
                   [this](const Events::Complete &complete) {
                       m_terminalEvent = true;
                       m_progress = 1.0;
                       m_indeterminate = false;
                       m_hasError = complete.failed > 0;
                       m_status = tr("Finished · %1 saved · %2 failed").arg(complete.succeeded).arg(complete.failed);
                   },
               },
               event);
    Q_EMIT stateChanged();
}

void Session::applyRuntime(const Events::RuntimeReady &event)
{
    // Setup ends here, and the CPU always works
    m_terminalEvent = true;
    m_runtimeReady = true;
    m_backend = event.backend;
    m_gpu = event.gpu;
    m_status = tr("Ready");

    if (event.gpu) {
        log(u"GPU runtime: ready, using "_s + event.backend);
    } else {
        log(u"GPU runtime: unavailable, upscaling runs on the CPU"_s);
    }
    if (event.runtimePath && !event.runtimePath->isEmpty()) {
        log(u"ncnn runtime: "_s + *event.runtimePath);
    }
}

void Session::applyEngine(const Events::EngineReady &event)
{
    // A GPU the batch had to leave stays dropped
    if (m_gpu && !event.gpu) {
        log(m_backend + u" failed during the batch, continuing on the CPU"_s);
    }
    m_backend = event.backend;
    m_gpu = event.gpu;
}

void Session::handleFinished(int code, bool cancelled, bool crashed)
{
    m_indeterminate = false;

    // Native code that crashed or hung on the GPU gets the same run again on the CPU
    if (crashed && recoverOnCpu()) {
        return;
    }

    if (cancelled) {
        m_status = m_preparing ? tr("Setup cancelled") : tr("Cancelled. Finished images were saved.");
    } else if (!m_terminalEvent) {
        setError(tr("The worker stopped unexpectedly. See diagnostics."));
        log(u"Worker exit code: %1"_s.arg(code));
    }

    if (m_request) {
        settleBatch(*m_request, cancelled);
    }

    m_request.reset();
    m_preparing = false;
    Q_EMIT selectionChanged();
    Q_EMIT stateChanged();
}

bool Session::recoverOnCpu()
{
    if (m_preparing) {
        // Only the GPU probe runs native code once the model is in place
        if (!m_modelReady || m_worker->mode() != WorkerMode::Prepare) {
            return false;
        }
        dropGpu();
        m_preparing = false;
        prepare(true);
        return true;
    }

    if (!m_request || !m_request->allowGpu || m_request->outputScale <= 1) {
        return false;
    }
    const UpscaleRequest request = *m_request;

    // Finished images keep their results, and the rest run again from the start
    std::vector<int> unfinished;
    for (const int row : m_rows) {
        const EntryState state = m_queue->entries().at(static_cast<std::size_t>(row)).state;
        if (state == EntryState::Queued || state == EntryState::Processing) {
            unfinished.push_back(row);
        }
    }
    if (unfinished.empty()) {
        return false;
    }

    dropGpu();
    settleBatch(request, false);
    m_request.reset();
    startJob(unfinished);
    return m_request.has_value();
}

void Session::dropGpu()
{
    log((m_backend.isEmpty() ? u"The GPU"_s : m_backend) + u" crashed or stopped responding, using the CPU"_s);
    m_gpu = false;
    m_backend = u"CPU"_s;
}

void Session::settleBatch(const UpscaleRequest &request, bool cancelled)
{
    // Mark the images the worker never finished
    const EntryState unfinished = cancelled ? EntryState::Cancelled : EntryState::NotCompleted;
    for (int row = 0; row < m_queue->count(); ++row) {
        const EntryState state = m_queue->entries().at(static_cast<std::size_t>(row)).state;
        if (state == EntryState::Queued || state == EntryState::Processing) {
            m_queue->updateEntry(row, unfinished);
        }
    }

    // A killed worker cannot clean up after itself
    QFile staging(request.stagingPath());
    if (staging.exists() && !staging.remove()) {
        log(u"Could not remove scratch output: "_s + staging.errorString());
    }
}

void Session::reportError(const QString &message)
{
    setError(message);
    Q_EMIT stateChanged();
}

void Session::log(const QString &message)
{
    // Lines end in \n, \r\n or a lone \r, and trailing blank lines are dropped
    QString text = message;
    while (!text.isEmpty() && text.back().isSpace()) {
        text.chop(1);
    }
    if (!text.isEmpty()) {
        text.replace("\r\n"_L1, "\n"_L1).replace(u'\r', u'\n');
        m_logs.append(text.split(u'\n'));
        if (m_logs.size() > maxLogLines) {
            m_logs.remove(0, m_logs.size() - maxLogLines);
        }
    }
    Q_EMIT diagnosticsChanged();
}

void Session::setError(const QString &message)
{
    m_status = message;
    m_hasError = true;
    log(message);
}

void Session::showProgress(int index, int done, int total, int images)
{
    m_indeterminate = false;
    m_progress = (index + (total > 0 ? static_cast<double>(done) / total : 0.0)) / std::max(1, images);
    if (m_progress <= 0.0) {
        return;
    }

    // Assume the rest of the batch runs at the average speed so far
    const double elapsed = static_cast<double>(m_clock.elapsed()) / 1000.0;
    const double remaining = elapsed * (1 - m_progress) / m_progress;
    const int seconds = std::max(1, static_cast<int>(std::nearbyint(remaining)));
    m_status = tr("Image %1 of %2 · about %3 seconds remaining").arg(index + 1).arg(images).arg(seconds);
}

void Session::shutdown()
{
    m_worker->shutdown();
    saveSettings();
}
}
