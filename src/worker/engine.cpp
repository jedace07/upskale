#include "engine.hpp"

#include "common/translate.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QLoggingCategory>
#include <QThread>

#include <gpu.h>
#include <net.h>
#include <platform.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <exception>
#include <optional>
#include <utility>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcEngine, "upskale.engine")

// Values of ncnn's GpuInfo::type(); software Vulkan is slower than native CPU SIMD
constexpr int gpuTypeDiscrete = 0;
constexpr int gpuTypeIntegrated = 1;
constexpr int gpuTypeVirtual = 2;
constexpr int gpuTypeCpu = 3;

struct FileCloser {
    void operator()(std::FILE *file) const
    {
        std::fclose(file);
    }
};
using File = std::unique_ptr<std::FILE, FileCloser>;

File openFile(const QString &path)
{
    return File(std::fopen(QFile::encodeName(path).constData(), "rb"));
}

struct GpuDevice {
    int index = 0;
    QString name;
};

GpuDevice describeDevice(int index)
{
    return GpuDevice{.index = index, .name = QString::fromUtf8(ncnn::get_gpu_info(index).device_name()).trimmed()};
}

// Select the preferred hardware Vulkan GPU, ignoring CPU software drivers
std::optional<GpuDevice> pickGpuDevice()
{
    const int count = ncnn::get_gpu_count();
    if (count <= 0) {
        return std::nullopt;
    }

    const int defaultIndex = ncnn::get_default_gpu_index();
    if (0 <= defaultIndex && defaultIndex < count && ncnn::get_gpu_info(defaultIndex).type() != gpuTypeCpu) {
        return describeDevice(defaultIndex);
    }

    // Fall back to the highest-priority hardware device if the default is a CPU driver
    for (const int preferred : {gpuTypeDiscrete, gpuTypeIntegrated, gpuTypeVirtual}) {
        for (int index = 0; index < count; ++index) {
            if (ncnn::get_gpu_info(index).type() == preferred) {
                return describeDevice(index);
            }
        }
    }
    return std::nullopt;
}

Backend vulkanBackend(const GpuDevice &device)
{
    const QString name = device.name.isEmpty() ? u"Vulkan"_s : u"Vulkan (%1)"_s.arg(device.name);
    return Backend{.name = name, .gpu = true, .deviceIndex = device.index};
}

// A hardware GPU and the Vulkan instance it was found through
struct Gpu {
    GpuInstance instance;
    Backend backend;
};

// Create a Vulkan instance and pick a hardware GPU on it, if there is one
std::optional<Gpu> openGpu()
{
    auto instance = GpuInstance::create();
    if (!instance) {
        return std::nullopt;
    }
    const auto device = pickGpuDevice();
    if (!device) {
        return std::nullopt;
    }
    return Gpu{.instance = std::move(*instance), .backend = vulkanBackend(*device)};
}
}

Backend cpuBackend()
{
    return Backend{.name = u"CPU"_s, .gpu = false, .deviceIndex = -1};
}

Backend selectBackend(bool allowGpu)
{
    if (!allowGpu) {
        return cpuBackend();
    }

    // The probe's instance is released right away, so nothing holds a GPU handle
    const auto gpu = openGpu();
    return gpu ? gpu->backend : cpuBackend();
}

QString runtimeDescription()
{
    return u"ncnn %1, linked into %2"_s.arg(QLatin1StringView(NCNN_VERSION_STRING), QCoreApplication::applicationFilePath());
}

std::optional<GpuInstance> GpuInstance::create()
{
    if (ncnn::create_gpu_instance() != 0) {
        return std::nullopt;
    }
    return GpuInstance();
}

GpuInstance::GpuInstance(GpuInstance &&other) noexcept
    : m_owned(std::exchange(other.m_owned, false))
{
}

GpuInstance::~GpuInstance()
{
    if (m_owned) {
        ncnn::destroy_gpu_instance();
    }
}

NcnnRunner::NcnnRunner(int scale, Backend backend, std::optional<GpuInstance> instance)
    : m_instance(std::move(instance))
    , m_net(std::make_unique<ncnn::Net>())
    , m_backend(std::move(backend))
    , m_scale(scale)
{
}

NcnnRunner::~NcnnRunner() = default;

std::expected<std::unique_ptr<NcnnRunner>, QString> NcnnRunner::create(const Model &model, const Backend &backend, std::optional<GpuInstance> instance)
{
    Q_ASSERT(backend.gpu == instance.has_value());

    // The runner owns the instance from here on, so every failure below releases it
    std::unique_ptr<NcnnRunner> runner(new NcnnRunner(model.scale, backend, std::move(instance)));
    ncnn::Net &net = *runner->m_net;
    net.opt.use_vulkan_compute = backend.gpu;
    net.opt.num_threads = std::max(1, QThread::idealThreadCount());
    if (backend.gpu && backend.deviceIndex >= 0) {
        net.set_vulkan_device(backend.deviceIndex);
    }

    const File param = openFile(model.param);
    if (!param || net.load_param(param.get()) != 0) {
        return std::unexpected(translate("%1 could not load the model graph.").arg(backend.name));
    }
    const File weights = openFile(model.weights);
    if (!weights || net.load_model(weights.get()) != 0) {
        return std::unexpected(translate("%1 could not load the model weights.").arg(backend.name));
    }

    if (net.input_names().size() != 1 || net.output_names().size() != 1) {
        return std::unexpected(translate("The model must have exactly one image input and output."));
    }
    runner->m_input = net.input_names().front();
    runner->m_output = net.output_names().front();
    return runner;
}

const Backend &NcnnRunner::backend() const
{
    return m_backend;
}

bool NcnnRunner::failed() const
{
    return m_failed;
}

int NcnnRunner::scale() const
{
    return m_scale;
}

std::expected<FloatImage, QString> NcnnRunner::infer(const FloatImage &tile)
{
    auto result = run(tile);
    if (!result) {
        m_failed = true;
    }
    return result;
}

std::expected<FloatImage, QString> NcnnRunner::run(const FloatImage &tile)
{
    try {
        // Move channels first into a float32 CHW blob, keeping values in [0, 1]
        const std::size_t area = static_cast<std::size_t>(tile.width) * tile.height;
        ncnn::Mat input(tile.width, tile.height, 3);
        if (input.empty()) {
            return std::unexpected(translate("Not enough memory for the input tile."));
        }
        for (int channel = 0; channel < 3; ++channel) {
            float *plane = input.channel(channel);
            for (std::size_t i = 0; i < area; ++i) {
                plane[i] = tile.pixels[(i * 3) + channel];
            }
        }

        ncnn::Mat output;
        {
            ncnn::Extractor extractor = m_net->create_extractor();
            if (extractor.input(m_input.c_str(), input) != 0) {
                return std::unexpected(translate("%1 rejected the input tile.").arg(m_backend.name));
            }
            if (extractor.extract(m_output.c_str(), output) != 0) {
                return std::unexpected(translate("%1 failed to extract the output tile.").arg(m_backend.name));
            }
        }

        // A wrong scale shows up here as a shape mismatch, not as garbage pixels
        const int width = tile.width * m_scale;
        const int height = tile.height * m_scale;
        if (output.dims != 3 || output.c != 3 || output.h != height || output.w != width) {
            return std::unexpected(
                translate("Model returned (%1, %2, %3); expected (3, %4, %5).").arg(output.c).arg(output.h).arg(output.w).arg(height).arg(width));
        }

        FloatImage result{.width = width, .height = height, .pixels = {}};
        const std::size_t outputArea = static_cast<std::size_t>(width) * height;
        result.pixels.resize(outputArea * 3);
        for (int channel = 0; channel < 3; ++channel) {
            const float *plane = output.channel(channel);
            for (std::size_t i = 0; i < outputArea; ++i) {
                if (!std::isfinite(plane[i])) {
                    return std::unexpected(translate("Model returned non-finite pixels on %1.").arg(m_backend.name));
                }
                result.pixels[(i * 3) + channel] = std::clamp(plane[i], 0.0F, 1.0F);
            }
        }
        return result;
    } catch (const std::exception &error) {
        return std::unexpected(translate("%1 could not run the model: %2").arg(m_backend.name, QString::fromLocal8Bit(error.what())));
    }
}

std::expected<std::unique_ptr<NcnnRunner>, QString> openRunner(const Model &model, bool allowGpu)
{
    if (allowGpu) {
        if (auto gpu = openGpu()) {
            auto runner = NcnnRunner::create(model, gpu->backend, std::move(gpu->instance));
            if (runner) {
                return runner;
            }
            qCWarning(lcEngine) << gpu->backend.name << "could not load the model, using the CPU:" << runner.error();
        }
    }
    return NcnnRunner::create(model, cpuBackend(), std::nullopt);
}
}
