#include "imaging.hpp"

#include "common/exif.hpp"
#include "common/translate.hpp"
#include "resample.hpp"

#include <QImageReader>

#include <algorithm>
#include <cmath>
#include <cstdint>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Pillow's limit for images that could be decompression bombs, enforced as an error
constexpr qint64 maxImagePixels = 89'478'485;

// Store a value in [0, 1] as an 8-bit channel, rounding halves to even
std::uint8_t toByte(float value)
{
    return static_cast<std::uint8_t>(std::nearbyint(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

QString bombMessage(QSize size)
{
    const qint64 pixels = static_cast<qint64>(size.width()) * size.height();
    return translate("Image size (%1 pixels) exceeds the limit of %2 pixels and could be a decompression bomb.").arg(pixels).arg(maxImagePixels);
}

// Put a separately resized alpha channel back on RGB pixels
QImage withAlpha(const QImage &rgb, const QImage &alpha)
{
    QImage output(rgb.size(), QImage::Format_RGBA8888);
    for (int y = 0; y < rgb.height(); ++y) {
        const std::uint8_t *colors = rgb.constScanLine(y);
        const std::uint8_t *opacity = alpha.constScanLine(y);
        std::uint8_t *target = output.scanLine(y);
        for (qsizetype x = 0; x < rgb.width(); ++x) {
            target[x * 4] = colors[x * 3];
            target[(x * 4) + 1] = colors[(x * 3) + 1];
            target[(x * 4) + 2] = colors[(x * 3) + 2];
            target[(x * 4) + 3] = opacity[x];
        }
    }
    return output;
}

}

std::expected<SourceImage, QString> loadImage(const QString &path)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);

    if (reader.imageCount() > 1) {
        return std::unexpected(translate("Animated and multipage images are not supported yet."));
    }

    // Refuse decompression bombs before decoding them
    if (const QSize size = reader.size(); size.isValid() && static_cast<qint64>(size.width()) * size.height() > maxImagePixels) {
        return std::unexpected(bombMessage(size));
    }

    const Orientation upright = orientation(reader);
    QImage image = reader.read();
    if (image.isNull()) {
        return std::unexpected(reader.errorString());
    }

    // Qt only honors EXIF orientation in some formats, so turn the rest upright here
    if (upright.container != QImageIOHandler::TransformationNone) {
        image = applyOrientation(image, upright.container);
    }
    if (static_cast<qint64>(image.width()) * image.height() > maxImagePixels) {
        return std::unexpected(bombMessage(image.size()));
    }

    // Models only see RGB, so transparency is kept apart and scaled on its own
    const bool transparent = image.hasAlphaChannel();
    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    SourceImage result{
        .rgb = QImage(image.size(), QImage::Format_RGB888),
        .alpha = transparent ? QImage(image.size(), QImage::Format_Grayscale8) : QImage(),
        .colorSpace = image.colorSpace(),
    };
    if (rgba.isNull() || result.rgb.isNull() || (transparent && result.alpha.isNull())) {
        return std::unexpected(translate("Not enough memory to load the image."));
    }

    for (int y = 0; y < rgba.height(); ++y) {
        const std::uint8_t *source = rgba.constScanLine(y);
        std::uint8_t *colors = result.rgb.scanLine(y);
        for (qsizetype x = 0; x < rgba.width(); ++x) {
            colors[x * 3] = source[x * 4];
            colors[(x * 3) + 1] = source[(x * 4) + 1];
            colors[(x * 3) + 2] = source[(x * 4) + 2];
        }
        if (transparent) {
            std::uint8_t *opacity = result.alpha.scanLine(y);
            for (qsizetype x = 0; x < rgba.width(); ++x) {
                opacity[x] = source[(x * 4) + 3];
            }
        }
    }
    return result;
}

std::expected<QImage, QString> enhance(const QImage &rgb, TileRunner &runner, Tiling tiling, const ProgressCallback &progress)
{
    const int scale = runner.scale();
    const int width = rgb.width();
    const int height = rgb.height();
    QImage output(width * scale, height * scale, QImage::Format_RGB888);
    if (output.isNull()) {
        return std::unexpected(translate("Not enough memory for the enlarged image."));
    }

    const int columns = (width + tiling.size - 1) / tiling.size;
    const int rows = (height + tiling.size - 1) / tiling.size;
    const int total = columns * rows;
    int completed = 0;

    for (int top = 0; top < height; top += tiling.size) {
        for (int left = 0; left < width; left += tiling.size) {
            const int right = std::min(left + tiling.size, width);
            const int bottom = std::min(top + tiling.size, height);

            // Feed the model some context around the tile so its edges do not show seams
            const int x0 = std::max(0, left - tiling.padding);
            const int y0 = std::max(0, top - tiling.padding);
            const int x1 = std::min(width, right + tiling.padding);
            const int y1 = std::min(height, bottom + tiling.padding);

            FloatImage tile{.width = x1 - x0, .height = y1 - y0, .pixels = {}};
            tile.pixels.resize(static_cast<std::size_t>(tile.width) * tile.height * 3);
            for (int y = y0; y < y1; ++y) {
                const std::uint8_t *source = rgb.constScanLine(y) + (static_cast<std::ptrdiff_t>(x0) * 3);
                float *target = tile.pixels.data() + (static_cast<std::ptrdiff_t>(y - y0) * tile.width * 3);
                for (int i = 0; i < tile.width * 3; ++i) {
                    target[i] = static_cast<float>(source[i]) / 255.0F;
                }
            }

            const auto result = runner.infer(tile);
            if (!result) {
                return std::unexpected(result.error());
            }
            Q_ASSERT(result->width == tile.width * scale && result->height == tile.height * scale);

            // Cut the padding back off and paste only the tile itself
            const int offsetX = (left - x0) * scale;
            const int offsetY = (top - y0) * scale;
            const int cropWidth = (right - left) * scale;
            const int cropHeight = (bottom - top) * scale;
            for (int y = 0; y < cropHeight; ++y) {
                const float *source = result->pixels.data() + (((static_cast<std::ptrdiff_t>(offsetY + y) * result->width) + offsetX) * 3);
                std::uint8_t *target = output.scanLine((top * scale) + y) + (static_cast<std::ptrdiff_t>(left) * scale * 3);
                for (int i = 0; i < cropWidth * 3; ++i) {
                    target[i] = toByte(source[i]);
                }
            }

            progress(++completed, total);
        }
    }
    return output;
}

QImage compose(const SourceImage &source, const QImage &rgb, double outputScale)
{
    // The model always enlarges by its native scale, so resize to what was asked for,
    // rounding halves to even and keeping at least one pixel
    const QSize size(std::max(1, static_cast<int>(std::nearbyint(source.rgb.width() * outputScale))),
                     std::max(1, static_cast<int>(std::nearbyint(source.rgb.height() * outputScale))));
    QImage output = rgb.size() == size ? rgb : resizeLanczos(rgb, size);

    // Models only see RGB, so transparency is scaled on its own and put back
    if (!source.alpha.isNull()) {
        output = withAlpha(output, resizeLanczos(source.alpha, size));
    }

    // Non-RGB profiles, such as CMYK ones, cannot describe an RGB PNG
    if (source.colorSpace.isValid() && source.colorSpace.colorModel() == QColorSpace::ColorModel::Rgb) {
        output.setColorSpace(source.colorSpace);
    }
    return output;
}
}
