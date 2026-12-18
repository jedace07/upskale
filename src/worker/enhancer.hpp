#pragma once

#include "engine.hpp"
#include "imaging.hpp"
#include "models.hpp"

#include <QImage>
#include <QString>

#include <expected>
#include <functional>
#include <memory>

namespace Upskale
{
// Enhances a batch's images with the model, on a hardware GPU while it works. A GPU
// that fails mid-batch is dropped: the image it failed on starts over on the CPU,
// which the rest of the batch keeps using
class Enhancer
{
public:
    // Told which backend the batch runs on, once it opens and again if it moves
    using BackendChanged = std::function<void(const Backend &backend)>;

    // Load the model on a GPU if one is allowed and works, otherwise on the CPU
    [[nodiscard]] static std::expected<Enhancer, QString> open(const Model &model, bool allowGpu, Tiling tiling, BackendChanged backendChanged);

    // Enlarge RGB888 pixels by the model's scale
    [[nodiscard]] std::expected<QImage, QString> enhance(const QImage &rgb, const ProgressCallback &progress);

private:
    Enhancer(Model model, std::unique_ptr<NcnnRunner> runner, Tiling tiling, BackendChanged backendChanged);

    Model m_model;
    // Null only after the CPU could not take over from a failed GPU
    std::unique_ptr<NcnnRunner> m_runner;
    Tiling m_tiling;
    BackendChanged m_backendChanged;
};
}
