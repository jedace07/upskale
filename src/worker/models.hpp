#pragma once

#include <QString>

#include <expected>

namespace Upskale
{
// An ncnn model: verified local paths to its graph and weights, and how many times it
// enlarges an image
struct Model {
    QString param;
    QString weights;
    int scale = 1;
};

// Return the model shipped with this build once its size and SHA-256 check out
[[nodiscard]] std::expected<Model, QString> bundledModel();
}
