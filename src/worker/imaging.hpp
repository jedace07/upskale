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

// Upscales one normalized RGB tile; the engine implements it
class TileRunner
{
public:
    TileRunner() = default;
    TileRunner(const TileRunner &) = delete;
    TileRunner &operator=(const TileRunner &) = delete;
    TileRunner(TileRunner &&) = delete;
    TileRunner &operator=(TileRunner &&) = delete;
    virtual ~TileRunner() = default;

    // Return the enlarged tile with values clamped to [0, 1], or why inference failed
    [[nodiscard]] virtual std::expected<FloatImage, QString> infer(const FloatImage &tile) = 0;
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

// Why one image failed, and whether the model failed, which the CPU may recover from
struct UpscaleFailure {
    QString message;
    bool inference = false;
};

using ProgressCallback = std::function<void(int done, int total)>;

// Load a static image, honoring its orientation and keeping its color profile
[[nodiscard]] std::expected<SourceImage, QString> loadImage(const QString &path);

// Enhance padded tiles with the runner and resize to the requested output scale;
// scales at or below 1 bypass inference, so the runner may be null for them. Tile
// padding reduces seams but cannot match full-frame inference for models with large
// receptive fields or global operations
[[nodiscard]] std::expected<QImage, UpscaleFailure>
upscaleImage(const SourceImage &image, TileRunner *runner, int modelScale, double outputScale, int tileSize, int padding, const ProgressCallback &progress);

// Publish a complete PNG under a new name in the output folder and never overwrite a
// file. The scratch file shares the folder, so an exclusive hard link publishes it
// atomically; file systems without hard links get an exclusive copy instead
[[nodiscard]] std::expected<QString, QString>
saveOutput(const QImage &image, const QString &source, const QString &outputDir, double scale, const QString &stagingPath);
}
