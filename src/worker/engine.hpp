#pragma once

#include "imaging.hpp"
#include "models.hpp"

#include <QString>

#include <expected>
#include <memory>
#include <string>

namespace ncnn // NOLINT(readability-identifier-naming)
{
class Net;
}

namespace Upskale
{
// An ncnn execution target, either a hardware Vulkan GPU or the CPU
struct Backend {
    QString name;
    bool gpu = false;
    int deviceIndex = -1;
};

[[nodiscard]] Backend cpuBackend();

// Probe for a working hardware GPU and release it right away, ending on the CPU
[[nodiscard]] Backend selectBackend(bool allowGpu);

// Where the ncnn this worker uses comes from, for the diagnostics log
[[nodiscard]] QString runtimeDescription();

// Runs a dynamic CHW RGB model through ncnn on Vulkan or the CPU
class NcnnRunner final : public TileRunner
{
public:
    // Load the model on a backend; a GPU runner owns the Vulkan instance it was given
    [[nodiscard]] static std::expected<std::unique_ptr<NcnnRunner>, QString>
    create(const ModelPaths &model, int scale, const Backend &backend, bool ownsGpuInstance);

    NcnnRunner(const NcnnRunner &) = delete;
    NcnnRunner &operator=(const NcnnRunner &) = delete;
    NcnnRunner(NcnnRunner &&) = delete;
    NcnnRunner &operator=(NcnnRunner &&) = delete;

    // Release the network before destroying an owned Vulkan instance
    ~NcnnRunner() override;

    [[nodiscard]] const Backend &backend() const;

    // Execute one tile and validate its scale and pixel values
    [[nodiscard]] std::expected<FloatImage, QString> infer(const FloatImage &tile) override;

private:
    NcnnRunner(int scale, Backend backend, bool ownsGpuInstance);

    std::unique_ptr<ncnn::Net> m_net;
    Backend m_backend;
    int m_scale;
    bool m_ownsGpuInstance;
    std::string m_input;
    std::string m_output;
};

// Load the model on Vulkan when a hardware GPU works, ending on the CPU
[[nodiscard]] std::expected<std::unique_ptr<NcnnRunner>, QString> openRunner(const ModelPaths &model, int scale, bool allowGpu);
}
