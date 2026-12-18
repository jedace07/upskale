#pragma once

#include <QString>

#include <expected>

namespace Upskale
{
// Verified local paths to the ncnn model's graph and weights
struct ModelPaths {
    QString param;
    QString weights;
};

// Return the model shipped with this build once its size and SHA-256 check out
[[nodiscard]] std::expected<ModelPaths, QString> bundledModel();
}
