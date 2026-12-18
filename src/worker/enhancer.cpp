#include "enhancer.hpp"

#include "common/translate.hpp"

#include <QLoggingCategory>

#include <utility>

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcEnhancer, "upskale.enhancer")
}

Enhancer::Enhancer(Model model, std::unique_ptr<NcnnRunner> runner, Tiling tiling, BackendChanged backendChanged)
    : m_model(std::move(model))
    , m_runner(std::move(runner))
    , m_tiling(tiling)
    , m_backendChanged(std::move(backendChanged))
{
}

std::expected<Enhancer, QString> Enhancer::open(const Model &model, bool allowGpu, Tiling tiling, BackendChanged backendChanged)
{
    auto runner = openRunner(model, allowGpu);
    if (!runner) {
        return std::unexpected(runner.error());
    }
    backendChanged((*runner)->backend());
    return Enhancer(model, std::move(*runner), tiling, std::move(backendChanged));
}

std::expected<QImage, QString> Enhancer::enhance(const QImage &rgb, const ProgressCallback &progress)
{
    if (!m_runner) {
        return std::unexpected(translate("An enhancement model is required for upscaling."));
    }

    auto result = Upskale::enhance(rgb, *m_runner, m_tiling, progress);
    if (result || !m_runner->backend().gpu || !m_runner->failed()) {
        return result;
    }

    // A GPU that fails mid-batch stays out of it, so this image and the rest use the CPU
    qCWarning(lcEnhancer).noquote() << m_runner->backend().name << "failed, finishing the batch on the CPU:" << result.error();
    m_runner.reset();
    auto cpu = openRunner(m_model, false);
    if (!cpu) {
        return std::unexpected(cpu.error());
    }
    m_runner = std::move(*cpu);
    m_backendChanged(m_runner->backend());
    return Upskale::enhance(rgb, *m_runner, m_tiling, progress);
}
}
