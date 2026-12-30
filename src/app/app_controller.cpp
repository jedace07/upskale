#include "app_controller.hpp"

#include "file_transfer.hpp"
#include "preview.hpp"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numeric>
#include <utility>

using namespace Qt::StringLiterals;
using namespace std::chrono_literals;

namespace Upskale
{
namespace
{
// Generous enough for a cold driver, short enough to surface a hung GPU probe
constexpr auto probeTimeout = 30s;

// Enough history to diagnose a failure without the log growing forever
constexpr qsizetype maxLogLines = 500;

// Shown before any result exists, matching the default 4x model
constexpr double defaultResultScale = 4.0;

// A typical photo shape, used while nothing is selected
constexpr double defaultAspect = 1.5;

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
    QString expanded = path.trimmed();
    if (expanded == u'~' || expanded.startsWith("~/"_L1)) {
        expanded.replace(0, 1, QDir::homePath());
    }
    const QFileInfo info(expanded);
    const QString canonical = info.canonicalFilePath();
    return canonical.isEmpty() ? QDir::cleanPath(info.absoluteFilePath()) : canonical;
}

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

// Visits a variant with one lambda per alternative
template<typename... Handlers>
struct Overloaded : Handlers... { // NOLINT(misc-multiple-inheritance)
    using Handlers::operator()...;
};
}

AppController::AppController(QObject *parent)
    : QObject(parent)
    , m_queue(new ImageQueue(this))
    , m_worker(new WorkerHost(this))
    , m_status(tr("Ready"))
{
    connect(m_queue, &ImageQueue::changed, this, &AppController::stateChanged);
    connect(m_worker, &WorkerHost::received, this, &AppController::handleEvent);
    connect(m_worker, &WorkerHost::diagnostic, this, &AppController::log);
    connect(m_worker, &WorkerHost::finished, this, &AppController::handleExit);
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
    return m_worker->running();
}

bool AppController::canEdit() const
{
    return !busy() || std::holds_alternative<Preparing>(m_state);
}

bool AppController::canStart() const
{
    return !busy() && m_queue->count() > 0 && !m_preferences.outputDirectory().trimmed().isEmpty()
        && (m_preferences.outputScale() <= 1 || m_engine.has_value());
}

QString AppController::statusText() const
{
    return m_status;
}

double AppController::progress() const
{
    return m_progress;
}

bool AppController::indeterminate() const
{
    return m_indeterminate;
}

bool AppController::hasError() const
{
    return m_hasError;
}

bool AppController::cpuOnly() const
{
    return m_engine && !m_engine->gpu;
}

QString AppController::diagnostics() const
{
    return m_logs.join(u'\n');
}

int AppController::selectedIndex() const
{
    return m_selected;
}

const QueueEntry *AppController::selectedEntry() const
{
    return m_selected >= 0 ? &m_queue->entries().at(static_cast<std::size_t>(m_selected)) : nullptr;
}

QString AppController::selectedName() const
{
    const QueueEntry *entry = selectedEntry();
    return entry != nullptr ? QFileInfo(entry->path).fileName() : QString();
}

QUrl AppController::originalPreviewUrl() const
{
    const QueueEntry *entry = selectedEntry();
    return entry != nullptr ? previewUrl(entry->path) : QUrl();
}

QUrl AppController::resultUrl() const
{
    const QueueEntry *entry = selectedEntry();
    return entry != nullptr && entry->result ? QUrl::fromLocalFile(entry->result->path) : QUrl();
}

bool AppController::hasResult() const
{
    const QueueEntry *entry = selectedEntry();
    return entry != nullptr && entry->result.has_value();
}

double AppController::resultScale() const
{
    const QueueEntry *entry = selectedEntry();
    return entry != nullptr && entry->result ? entry->result->scale : defaultResultScale;
}

double AppController::previewAspect() const
{
    const QueueEntry *entry = selectedEntry();
    return entry != nullptr ? imageAspect(entry->path) : defaultAspect;
}

QString AppController::outputPath() const
{
    return resolvePath(m_preferences.outputDirectory());
}

QUrl AppController::outputUrl() const
{
    return QUrl::fromLocalFile(outputPath());
}

QString AppController::outputDirectory() const
{
    return m_preferences.outputDirectory();
}

void AppController::setOutputDirectory(const QString &directory)
{
    if (canEdit() && m_preferences.setOutputDirectory(directory)) {
        Q_EMIT settingsChanged();
        Q_EMIT stateChanged();
    }
}

double AppController::outputScale() const
{
    return m_preferences.outputScale();
}

void AppController::setOutputScale(double scale)
{
    if (canEdit() && m_preferences.setOutputScale(scale)) {
        Q_EMIT settingsChanged();
        Q_EMIT stateChanged();
    }
}

int AppController::tileSize() const
{
    return m_preferences.tileSize();
}

void AppController::setTileSize(int size)
{
    if (canEdit() && m_preferences.setTileSize(size)) {
        Q_EMIT settingsChanged();
    }
}

int AppController::padding() const
{
    return m_preferences.padding();
}

void AppController::setPadding(int padding)
{
    if (canEdit() && m_preferences.setPadding(padding)) {
        Q_EMIT settingsChanged();
    }
}

QString AppController::transferFormat() const
{
    return Upskale::transferFormat;
}

void AppController::select(int row)
{
    if (-1 <= row && row < m_queue->count() && row != m_selected) {
        m_selected = row;
        Q_EMIT selectionChanged();
    }
}

void AppController::addUrls(const QVariantList &urls)
{
    addPaths(localPaths(urls));
}

void AppController::addDrop(const QVariantList &urls, const QString &transfer)
{
    QStringList paths = localPaths(urls);
    // Inside a tighter sandbox a drop can carry unreachable host paths alongside a portal key
    const bool accessible = !paths.isEmpty() && std::ranges::all_of(paths, [](const QString &path) {
        return QFileInfo::exists(path);
    });
    if (!accessible && !transfer.isEmpty()) {
        if (QStringList transferred = retrieveFiles(transfer); !transferred.isEmpty()) {
            paths = std::move(transferred);
        }
    }
    addPaths(paths);
}

void AppController::addPaths(const QStringList &paths)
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
    if (images.isEmpty()) {
        if (!paths.isEmpty()) {
            reportError(tr("No supported images were found."));
        }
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

void AppController::removeSelected()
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

void AppController::clearQueue()
{
    if (canEdit()) {
        m_selected = -1;
        m_queue->clear();
        Q_EMIT selectionChanged();
    }
}

void AppController::setOutputFolder(const QUrl &url)
{
    if (url.isLocalFile()) {
        setOutputDirectory(url.toLocalFile());
    }
}

void AppController::prepare()
{
    startPrepare(true);
}

void AppController::startPrepare(bool gpu)
{
    if (busy()) {
        return;
    }

    m_state.emplace<Preparing>().gpu = gpu;
    m_engine.reset();
    m_hasError = false;
    m_status = tr("Setting up…");

    m_worker->start(gpu ? WorkerMode::Prepare : WorkerMode::PrepareCpu);
    Q_EMIT stateChanged();
}

void AppController::startBatch()
{
    if (canStart()) {
        std::vector<int> rows(static_cast<std::size_t>(m_queue->count()));
        std::ranges::iota(rows, 0);
        startJob(rows);
    }
}

void AppController::startJob(const std::vector<int> &rows)
{
    UpscaleRequest request;
    for (const int row : rows) {
        request.images.append(m_queue->entries().at(static_cast<std::size_t>(row)).path);
    }
    request.outputDir = outputPath();
    request.outputScale = m_preferences.outputScale();
    request.tileSize = m_preferences.tileSize();
    request.padding = m_preferences.padding();
    request.allowGpu = m_engine && m_engine->gpu;

    m_hasError = false;
    for (const int row : rows) {
        m_queue->setQueued(row);
    }
    Q_EMIT selectionChanged();

    // Indeterminate until the first tile reports, since loading the model takes a moment
    m_progress = 0.0;
    m_indeterminate = true;
    m_status = request.outputScale <= 1 ? tr("Resizing images…") : tr("Loading the model…");

    Running &running = m_state.emplace<Running>();
    running.request = request;
    running.rows = rows;
    running.clock.start();

    m_worker->start(WorkerMode::Job, request);
    Q_EMIT stateChanged();
}

void AppController::cancel()
{
    m_worker->stop(WorkerHost::StopReason::Cancelled);
}

AppController::Run *AppController::currentRun()
{
    return std::visit(Overloaded{
                          [](Idle &) -> Run * {
                              return nullptr;
                          },
                          [](Run &run) -> Run * {
                              return &run;
                          },
                      },
                      m_state);
}

void AppController::handleEvent(const WorkerEvent &event)
{
    auto *running = std::get_if<Running>(&m_state);

    // The queue row of an image in the running batch, or -1 for an event without one
    const auto row = [running](int index) {
        return running != nullptr && 0 <= index && std::cmp_less(index, running->rows.size()) ? running->rows.at(static_cast<std::size_t>(index)) : -1;
    };

    std::visit(Overloaded{
                   [this](const Events::ModelReady &) {
                       startProbeTimeout();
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
                   [this, &row](const Events::Started &started) {
                       if (const int queueRow = row(started.index); queueRow >= 0) {
                           m_queue->setProcessing(queueRow);
                       }
                       m_status = tr("Processing %1…").arg(QFileInfo(started.source).fileName());
                   },
                   [this, running](const Events::Progress &progress) {
                       // Progress without a batch belongs to a run that already finished
                       if (running != nullptr) {
                           showProgress(*running, progress);
                       }
                   },
                   [this, &row](const Events::Saved &saved) {
                       if (const int queueRow = row(saved.index); queueRow >= 0) {
                           m_queue->setDone(queueRow, QueueEntry::Result{.path = saved.output, .scale = saved.outputScale});
                       }
                       log(u"Saved: "_s + saved.output);
                       Q_EMIT selectionChanged();
                   },
                   [this, &row](const Events::ImageError &error) {
                       if (const int queueRow = row(error.index); queueRow >= 0) {
                           m_queue->setFailed(queueRow, error.message);
                       }
                       log(error.message);
                   },
                   [this](const Events::Error &error) {
                       failRun(error.message);
                   },
                   [this](const Events::Complete &complete) {
                       if (Run *run = currentRun()) {
                           run->reported = true;
                       }
                       m_progress = 1.0;
                       m_indeterminate = false;
                       m_hasError = complete.failed > 0;
                       m_status = tr("Finished · %1 saved · %2 failed").arg(complete.succeeded).arg(complete.failed);
                   },
               },
               event);
    Q_EMIT stateChanged();
}

void AppController::startProbeTimeout()
{
    // Batches check the model too, but only setup probes the GPU next
    auto *preparing = std::get_if<Preparing>(&m_state);
    if (preparing == nullptr) {
        return;
    }
    preparing->probeTimeout = std::make_unique<QTimer>();
    preparing->probeTimeout->setSingleShot(true);
    connect(preparing->probeTimeout.get(), &QTimer::timeout, this, &AppController::probeTimedOut);
    preparing->probeTimeout->start(probeTimeout);
}

void AppController::probeTimedOut()
{
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(probeTimeout).count();
    failRun(tr("GPU setup check timed out after %1 seconds.").arg(seconds));
    m_worker->stop(WorkerHost::StopReason::TimedOut);
    Q_EMIT stateChanged();
}

void AppController::applyRuntime(const Events::RuntimeReady &event)
{
    // Setup ends here, and the CPU always works
    if (Run *run = currentRun()) {
        run->reported = true;
    }
    m_engine = Engine{.backend = event.backend, .gpu = event.gpu};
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

void AppController::applyEngine(const Events::EngineReady &event)
{
    // A GPU the batch had to leave stays dropped
    if (m_engine && m_engine->gpu && !event.gpu) {
        log(m_engine->backend + u" failed during the batch, continuing on the CPU"_s);
    }
    m_engine = Engine{.backend = event.backend, .gpu = event.gpu};
}

void AppController::handleExit(const WorkerExit &exit)
{
    m_indeterminate = false;
    const bool cancelled = std::holds_alternative<WorkerExits::Cancelled>(exit);

    std::visit(Overloaded{
                   [this](const WorkerExits::Exited &exited) {
                       const Run *run = currentRun();
                       if (run != nullptr && !run->reported) {
                           setError(tr("The worker stopped unexpectedly. See diagnostics."));
                           log(u"Worker exit code: %1"_s.arg(exited.code));
                       }
                   },
                   [this](const WorkerExits::FailedToStart &failed) {
                       failRun(failed.error);
                   },
                   [this](const WorkerExits::Cancelled &) {
                       m_status = std::holds_alternative<Preparing>(m_state) ? tr("Setup cancelled") : tr("Cancelled. Finished images were saved.");
                   },
                   [this](const WorkerExits::Crashed &) {
                       failRun(tr("The native ncnn worker crashed. See details below."));
                   },
                   // Reported when the probe timed out
                   [](const WorkerExits::TimedOut &) { },
               },
               exit);

    // Native code that crashed or hung on the GPU gets the same run again on the CPU
    const bool crashed = std::holds_alternative<WorkerExits::Crashed>(exit) || std::holds_alternative<WorkerExits::TimedOut>(exit);
    if (crashed && recoverOnCpu()) {
        return;
    }

    if (const auto *running = std::get_if<Running>(&m_state)) {
        settleBatch(running->request, cancelled);
    }
    m_state = Idle{};
    Q_EMIT selectionChanged();
    Q_EMIT stateChanged();
}

bool AppController::recoverOnCpu()
{
    if (const auto *preparing = std::get_if<Preparing>(&m_state)) {
        // Only the GPU probe runs native code once the model is in place
        if (!preparing->gpu || !preparing->probeTimeout) {
            return false;
        }
        dropGpu();
        startPrepare(false);
        return true;
    }

    const auto *running = std::get_if<Running>(&m_state);
    if (running == nullptr || !running->request.allowGpu || running->request.outputScale <= 1) {
        return false;
    }

    // Finished images keep their results, and the rest run again from the start
    std::vector<int> unfinished;
    for (const int row : running->rows) {
        const EntryState state = m_queue->entries().at(static_cast<std::size_t>(row)).state;
        if (state == EntryState::Queued || state == EntryState::Processing) {
            unfinished.push_back(row);
        }
    }
    if (unfinished.empty()) {
        return false;
    }

    dropGpu();
    settleBatch(running->request, false);
    m_state = Idle{};
    startJob(unfinished);
    return std::holds_alternative<Running>(m_state);
}

void AppController::dropGpu()
{
    const bool named = m_engine && !m_engine->backend.isEmpty();
    log((named ? m_engine->backend : u"The GPU"_s) + u" crashed or stopped responding, using the CPU"_s);
    m_engine = Engine{.backend = u"CPU"_s, .gpu = false};
}

void AppController::settleBatch(const UpscaleRequest &request, bool cancelled)
{
    // Mark the images the worker never finished
    for (int row = 0; row < m_queue->count(); ++row) {
        const EntryState state = m_queue->entries().at(static_cast<std::size_t>(row)).state;
        if (state == EntryState::Queued || state == EntryState::Processing) {
            m_queue->setStopped(row, cancelled);
        }
    }

    // A killed worker cannot clean up after itself
    QFile staging(request.stagingPath());
    if (staging.exists() && !staging.remove()) {
        log(u"Could not remove scratch output: "_s + staging.errorString());
    }
}

void AppController::failRun(const QString &message)
{
    // A failed setup leaves no backend to run batches on
    if (Run *run = currentRun()) {
        run->reported = true;
    }
    if (std::holds_alternative<Preparing>(m_state)) {
        m_engine.reset();
    }
    setError(message);
}

void AppController::openOutput()
{
    const QString path = outputPath();
    if (!QFileInfo(path).isDir()) {
        reportError(tr("The output folder has not been created yet."));
    } else if (!QDesktopServices::openUrl(QUrl::fromLocalFile(path))) {
        reportError(tr("Could not open the output folder."));
    }
}

void AppController::reportError(const QString &message)
{
    setError(message);
    Q_EMIT stateChanged();
}

void AppController::setError(const QString &message)
{
    m_status = message;
    m_hasError = true;
    log(message);
}

void AppController::log(const QString &message)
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

void AppController::showProgress(const Running &running, const Events::Progress &progress)
{
    const int images = static_cast<int>(running.request.images.size());
    m_indeterminate = false;
    m_progress = (progress.index + (progress.total > 0 ? static_cast<double>(progress.done) / progress.total : 0.0)) / std::max(1, images);
    if (m_progress <= 0.0) {
        return;
    }

    // Assume the rest of the batch runs at the average speed so far
    const double elapsed = static_cast<double>(running.clock.elapsed()) / 1000.0;
    const double remaining = elapsed * (1 - m_progress) / m_progress;
    const int seconds = std::max(1, static_cast<int>(std::nearbyint(remaining)));
    m_status = tr("Image %1 of %2 · about %3 seconds remaining").arg(progress.index + 1).arg(images).arg(seconds);
}

void AppController::shutdown()
{
    m_worker->shutdown();
    m_preferences.save();
}
}
