// The isolated inference process, which reports typed events on stdout. ncnn logs
// device details to stderr and a faulty GPU driver can crash native code, so keeping
// it out of the app's process keeps the interface responsive and cancelling immediate

#include "common/macos_sandbox.hpp"
#include "common/protocol.hpp"
#include "common/translate.hpp"
#include "engine.hpp"
#include "enhancer.hpp"
#include "imaging.hpp"
#include "models.hpp"
#include "output.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QLoggingCategory>

#ifdef Q_OS_WIN
#include <fcntl.h>
#include <io.h>
#endif

#include <cstdio>
#include <exception>
#include <optional>

using namespace Qt::StringLiterals;
using namespace Upskale;

namespace
{
Q_LOGGING_CATEGORY(lcWorker, "upskale.worker")

// Qt refuses to decode images needing more memory than this, in MiB; the pixel limit
// that loadImage() checks is the real one, this only has to stay out of its way
constexpr int allocationLimitMiB = 1024;

// Write one event, starting a fresh line in case native code left one unfinished
void send(const WorkerEvent &event)
{
    const QByteArray line = '\n' + encodeEvent(event) + '\n';
    std::fwrite(line.constData(), 1, line.size(), stdout);
    std::fflush(stdout);
}

// Report a failure of the whole worker and return its exit code
int fail(const QString &message)
{
    qCCritical(lcWorker).noquote() << "Worker failed:" << message;
    send(Events::Error{.message = message});
    return 1;
}

// Check the bundled model and tell the app it is ready
std::expected<Model, QString> prepareModel()
{
    auto model = bundledModel();
    if (model) {
        send(Events::ModelReady{});
    }
    return model;
}

// Report the backend batches will start on, Vulkan if a hardware GPU initializes
void probeRuntime(bool allowGpu)
{
    const Backend backend = selectBackend(allowGpu);
    send(Events::RuntimeReady{.backend = backend.name, .gpu = backend.gpu, .runtimePath = runtimeDescription()});
}

// Load, resize and publish one image, returning where it was saved. Only enlarging
// needs the enhancer, which the batch opens for it
std::expected<QString, QString> processImage(const QString &path, const UpscaleRequest &request, std::optional<Enhancer> &enhancer, int index)
{
    const auto progress = [index](int done, int total) {
        send(Events::Progress{.index = index, .done = done, .total = total});
    };

    const auto image = loadImage(path);
    if (!image) {
        return std::unexpected(image.error());
    }

    QImage rgb = image->rgb;
    if (enhancer) {
        auto enhanced = enhancer->enhance(image->rgb, progress);
        if (!enhanced) {
            return std::unexpected(enhanced.error());
        }
        rgb = std::move(*enhanced);
    } else {
        progress(1, 1);
    }
    return saveOutput(compose(*image, rgb, request.outputScale), path, request.outputDir, request.outputScale, request.stagingPath());
}

// Process a batch in order and report every image's outcome honestly
int runBatch(const UpscaleRequest &request)
{
    if (!QDir().mkpath(request.outputDir)) {
        return fail(translate("Could not create the output folder %1.").arg(request.outputDir));
    }

    // Shrinking and plain resizing never need the model, so only load it to enlarge
    std::optional<Enhancer> enhancer;
    if (request.outputScale > 1) {
        const auto model = prepareModel();
        if (!model) {
            return fail(model.error());
        }

        send(Events::Status{.message = translate("Preparing enhancement…")});
        auto opened = Enhancer::open(*model, request.allowGpu, Tiling{.size = request.tileSize, .padding = request.padding}, [](const Backend &backend) {
            send(Events::EngineReady{.backend = backend.name, .gpu = backend.gpu});
        });
        if (!opened) {
            return fail(opened.error());
        }
        enhancer = std::move(*opened);
    }

    int failed = 0;
    for (int index = 0; index < request.images.size(); ++index) {
        const QString &path = request.images.at(index);
        send(Events::Started{.index = index, .source = path});

        // One bad image must not stop the batch, so it is reported and skipped
        std::expected<QString, QString> saved;
        try {
            saved = processImage(path, request, enhancer, index);
        } catch (const std::exception &error) {
            saved = std::unexpected(QString::fromLocal8Bit(error.what()));
        }

        if (saved) {
            send(Events::Saved{.index = index, .source = path, .output = *saved, .outputScale = request.outputScale});
        } else {
            qCWarning(lcWorker).noquote() << "Failed to upscale" << path << '-' << saved.error();
            ++failed;
            send(Events::ImageError{.index = index, .message = saved.error()});
        }
    }

    send(Events::Complete{.succeeded = static_cast<int>(request.images.size()) - failed, .failed = failed});
    return failed > 0 ? 1 : 0;
}

// Read the job's request from stdin, which has no length limit unlike the arguments
std::expected<UpscaleRequest, QString> readRequest()
{
    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly)) {
        return std::unexpected(input.errorString());
    }
    return decodeRequest(input.readAll());
}

int run(const QStringList &arguments)
{
    const QString mode = arguments.size() == 1 ? arguments.first() : QString();

    // Setup, or setup again without touching a GPU that crashed or hung
    if (mode == "--prepare"_L1 || mode == "--prepare-cpu"_L1) {
        const auto model = prepareModel();
        if (!model) {
            return fail(model.error());
        }
        probeRuntime(mode == "--prepare"_L1);
        return 0;
    }

    // The packaged macOS app checks that its signed worker starts inside the sandbox
    if (mode == "--check-bundle"_L1 && usesMacosSandbox()) {
        if (const auto denied = checkSandboxWriteDenied(); !denied) {
            return fail(denied.error());
        }
        if (const auto model = bundledModel(); !model) {
            return fail(model.error());
        }
        send(Events::ModelReady{});
        return 0;
    }

    if (mode == "--job"_L1) {
        const auto request = readRequest();
        if (!request) {
            return fail(request.error());
        }
        // A sandboxed worker can only reach the files while it holds the access
        const auto access = resolveBookmarks(request->sandboxBookmarks);
        if (!access) {
            return fail(access.error());
        }
        return runBatch(*request);
    }

    return fail(translate("Expected --prepare, --prepare-cpu, --check-bundle, or --job with the request JSON on stdin."));
}
}

int main(int argc, char *argv[])
{
    // Logs go to stderr even without a console, so the app can show them as diagnostics
    qputenv("QT_FORCE_STDERR_LOGGING", "1");

#ifdef Q_OS_WIN
    // Events end in \n, which text mode would turn into \r\n
    _setmode(_fileno(stdout), _O_BINARY);
#endif

    const QCoreApplication app(argc, argv);
    QImageReader::setAllocationLimit(allocationLimitMiB);

    // This is the process boundary, so the app must hear of every failure
    try {
        return run(QCoreApplication::arguments().mid(1));
    } catch (const std::exception &error) {
        return fail(QString::fromLocal8Bit(error.what()));
    }
}
