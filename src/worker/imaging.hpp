#pragma once

#include <QColorSpace>
#include <QImage>
#include <QString>

#include <expected>
#include <functional>
#include <vector>

namespace Upskale
{
// Pixels in [0, 1], row by row, with three floats per pixel in RGB order
struct FloatImage {
    int width = 0;
    int height = 0;
    std::vector<float> pixels;
};

// Upscales one normalized RGB tile by a fixed scale; the engine implements it
class TileRunner
{
public:
    TileRunner() = default;
    TileRunner(const TileRunner &) = delete;
    TileRunner &operator=(const TileRunner &) = delete;
    TileRunner(TileRunner &&) = delete;
    TileRunner &operator=(TileRunner &&) = delete;
    virtual ~TileRunner() = default;

    // How many times each tile grows
    [[nodiscard]] virtual int scale() const = 0;

    // Return the enlarged tile with values clamped to [0, 1], or why inference failed
    [[nodiscard]] virtual std::expected<FloatImage, QString> infer(const FloatImage &tile) = 0;
};

// How an image is split for the model: tiles of this edge, each fed this much of the
// surrounding image as context
struct Tiling {
    int size = 128;
    int padding = 16;
};

// A static image split into what the pipeline works on, already upright
struct SourceImage {
    // RGB888, since models only see RGB
    QImage rgb;
    // Grayscale8 alpha, or a null image when the source has no transparency
    QImage alpha;
    // Kept on the output when it describes RGB
    QColorSpace colorSpace;
};

using ProgressCallback = std::function<void(int done, int total)>;

// Load a static image, honoring its orientation and keeping its color profile
[[nodiscard]] std::expected<SourceImage, QString> loadImage(const QString &path);

// Enlarge RGB888 pixels by the runner's scale, tile by tile. Tile padding reduces seams
// but cannot match full-frame inference for models with large receptive fields or
// global operations
[[nodiscard]] std::expected<QImage, QString> enhance(const QImage &rgb, TileRunner &runner, Tiling tiling, const ProgressCallback &progress);

// Resize RGB pixels, enhanced or not, to the source's size times the output scale, then
// put back its alpha channel and color profile
[[nodiscard]] QImage compose(const SourceImage &source, const QImage &rgb, double outputScale);
}
