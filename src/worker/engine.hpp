#pragma once

#include "imaging.hpp"
#include "models.hpp"

#include <QString>

#include <expected>
#include <memory>
#include <optional>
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

// Owns ncnn's process-wide Vulkan instance and destroys it when it goes away
class GpuInstance
{
public:
    // Create the instance through a Vulkan driver library, or through the system's
    // Vulkan loader when no driver is given
    [[nodiscard]] static std::optional<GpuInstance> create(const std::optional<QString> &driver);

    GpuInstance(const GpuInstance &) = delete;
    GpuInstance &operator=(const GpuInstance &) = delete;
    GpuInstance(GpuInstance &&other) noexcept;
    GpuInstance &operator=(GpuInstance &&) = delete;
    ~GpuInstance();

private:
    GpuInstance() = default;

    // False once the instance has moved to another owner
    bool m_owned = true;
};

// Runs a dynamic CHW RGB model through ncnn on Vulkan or the CPU
class NcnnRunner final : public TileRunner
{
public:
    // Load the model on a backend; a GPU backend comes with the Vulkan instance it was
    // found through, which the runner keeps until it is destroyed
    [[nodiscard]] static std::expected<std::unique_ptr<NcnnRunner>, QString>
    create(const Model &model, const Backend &backend, std::optional<GpuInstance> instance);

    NcnnRunner(const NcnnRunner &) = delete;
    NcnnRunner &operator=(const NcnnRunner &) = delete;
    NcnnRunner(NcnnRunner &&) = delete;
    NcnnRunner &operator=(NcnnRunner &&) = delete;
    ~NcnnRunner() override;

    [[nodiscard]] const Backend &backend() const;

    // Whether inference has failed on this runner, after which a GPU is not trusted
    [[nodiscard]] bool failed() const;

    [[nodiscard]] int scale() const override;

    // Execute one tile and validate its scale and pixel values
    [[nodiscard]] std::expected<FloatImage, QString> infer(const FloatImage &tile) override;

private:
    NcnnRunner(int scale, Backend backend, std::optional<GpuInstance> instance);

    [[nodiscard]] std::expected<FloatImage, QString> run(const FloatImage &tile);

    // Declared before the network, so the network releases its GPU resources first
    std::optional<GpuInstance> m_instance;
    std::unique_ptr<ncnn::Net> m_net;
    Backend m_backend;
    int m_scale;
    bool m_failed = false;
    std::string m_input;
    std::string m_output;
};

// Load the model on Vulkan when a hardware GPU works, ending on the CPU
[[nodiscard]] std::expected<std::unique_ptr<NcnnRunner>, QString> openRunner(const Model &model, bool allowGpu);
}
