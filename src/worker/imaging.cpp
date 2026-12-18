#include "imaging.hpp"

#include "common/exif.hpp"
#include "resample.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QScopeGuard>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <system_error>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Pillow's limit for images that could be decompression bombs, which the Python worker
// enforced as an error
constexpr qint64 maxImagePixels = 89'478'485;

// Qt refuses to decode images needing more memory than this, in MiB; the pixel limit
// above is the real check, this only has to stay out of its way
constexpr int allocationLimitMiB = 1024;

// Copy published files in pieces this large when hard links are unavailable
constexpr qint64 copyChunk = 1024LL * 1024;

QString text(const char *source)
{
    return QCoreApplication::translate("Upskale", source);
}

// Store a value in [0, 1] as an 8-bit channel, rounding halves to even like NumPy's rint
std::uint8_t toByte(float value)
{
    return static_cast<std::uint8_t>(std::nearbyint(std::clamp(value, 0.0F, 1.0F) * 255.0F));
}

QString bombMessage(QSize size)
{
    const qint64 pixels = static_cast<qint64>(size.width()) * size.height();
    return text("Image size (%1 pixels) exceeds the limit of %2 pixels and could be a decompression bomb.").arg(pixels).arg(maxImagePixels);
}

// Run the model tile by tile and stitch the enlarged tiles together
std::expected<QImage, UpscaleFailure> upscaleRgb(const QImage &rgb, TileRunner &runner, int scale, int tileSize, int padding, const ProgressCallback &progress)
{
    const int width = rgb.width();
    const int height = rgb.height();
    QImage output(width * scale, height * scale, QImage::Format_RGB888);
    if (output.isNull()) {
        return std::unexpected(UpscaleFailure{.message = text("Not enough memory for the enlarged image."), .inference = false});
    }

    const int columns = (width + tileSize - 1) / tileSize;
    const int rows = (height + tileSize - 1) / tileSize;
    const int total = columns * rows;
    int completed = 0;

    for (int top = 0; top < height; top += tileSize) {
        for (int left = 0; left < width; left += tileSize) {
            const int right = std::min(left + tileSize, width);
            const int bottom = std::min(top + tileSize, height);

            // Feed the model some context around the tile so its edges do not show seams
            const int x0 = std::max(0, left - padding);
            const int y0 = std::max(0, top - padding);
            const int x1 = std::min(width, right + padding);
            const int y1 = std::min(height, bottom + padding);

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
                return std::unexpected(UpscaleFailure{.message = result.error(), .inference = true});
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

enum class Publication {
    Published,
    NameTaken,
};

// Copy into a new file, removing the partial copy if writing fails
std::expected<Publication, QString> copyExclusive(const QString &stagingPath, const QString &destination)
{
    QFile target(destination);
    if (!target.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        if (target.exists()) {
            return Publication::NameTaken;
        }
        return std::unexpected(target.errorString());
    }
    auto removePartial = qScopeGuard([&target] {
        target.remove();
    });

    QFile source(stagingPath);
    if (!source.open(QIODevice::ReadOnly)) {
        return std::unexpected(source.errorString());
    }
    while (!source.atEnd()) {
        const QByteArray chunk = source.read(copyChunk);
        if (chunk.isEmpty() || target.write(chunk) != chunk.size()) {
            return std::unexpected(source.error() != QFileDevice::NoError ? source.errorString() : target.errorString());
        }
    }
    target.close();
    if (target.error() != QFileDevice::NoError) {
        return std::unexpected(target.errorString());
    }

    removePartial.dismiss();
    return Publication::Published;
}

// Give the finished scratch file its final name, unless that name is taken
std::expected<Publication, QString> publish(const QString &stagingPath, const QString &destination)
{
    std::error_code error;
    std::filesystem::create_hard_link(QFileInfo(stagingPath).filesystemFilePath(), QFileInfo(destination).filesystemFilePath(), error);
    if (!error) {
        return Publication::Published;
    }
    if (error == std::errc::file_exists) {
        return Publication::NameTaken;
    }

    // FAT and exFAT drives have no hard links, so fall back to an exclusive copy
    return copyExclusive(stagingPath, destination);
}
}

std::expected<SourceImage, QString> loadImage(const QString &path)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);
    QImageReader::setAllocationLimit(allocationLimitMiB);

    if (reader.imageCount() > 1) {
        return std::unexpected(text("Animated and multipage images are not supported yet."));
    }

    // Refuse decompression bombs before decoding them
    if (const QSize size = reader.size(); size.isValid() && static_cast<qint64>(size.width()) * size.height() > maxImagePixels) {
        return std::unexpected(bombMessage(size));
    }

    // Ask before decoding, since some handlers forget their format afterwards
    const QByteArray format = reader.format();
    QImage image = reader.read();
    if (image.isNull()) {
        return std::unexpected(reader.errorString());
    }

    // Qt only honors EXIF orientation in some formats, so turn the rest upright here
    if (reader.transformation() == QImageIOHandler::TransformationNone) {
        if (const auto orientation = containerOrientation(path, format); orientation != QImageIOHandler::TransformationNone) {
            image = applyOrientation(image, orientation);
        }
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
        return std::unexpected(text("Not enough memory to load the image."));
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

std::expected<QImage, UpscaleFailure>
upscaleImage(const SourceImage &image, TileRunner *runner, int modelScale, double outputScale, int tileSize, int padding, const ProgressCallback &progress)
{
    QImage output;

    // Shrinking or keeping the size needs no enhancement, only a resize below
    if (outputScale <= 1) {
        output = image.rgb;
        progress(1, 1);
    } else {
        if (runner == nullptr) {
            return std::unexpected(UpscaleFailure{.message = text("An enhancement model is required for upscaling."), .inference = false});
        }
        auto enhanced = upscaleRgb(image.rgb, *runner, modelScale, tileSize, padding, progress);
        if (!enhanced) {
            return std::unexpected(enhanced.error());
        }
        output = std::move(*enhanced);
    }

    // The model always enlarges by its native scale, so resize to what was asked for,
    // rounding halves to even as Python's round() did and keeping at least one pixel
    const QSize size(std::max(1, static_cast<int>(std::nearbyint(image.rgb.width() * outputScale))),
                     std::max(1, static_cast<int>(std::nearbyint(image.rgb.height() * outputScale))));
    if (output.size() != size) {
        output = resizeLanczos(output, size);
    }

    // Models only see RGB, so transparency is scaled on its own and put back
    if (!image.alpha.isNull()) {
        output = withAlpha(output, resizeLanczos(image.alpha, size));
    }

    // Non-RGB profiles, such as CMYK ones, cannot describe an RGB PNG
    if (image.colorSpace.isValid() && image.colorSpace.colorModel() == QColorSpace::ColorModel::Rgb) {
        output.setColorSpace(image.colorSpace);
    }
    return output;
}

std::expected<QString, QString> saveOutput(const QImage &image, const QString &source, const QString &outputDir, double scale, const QString &stagingPath)
{
    // Write the whole PNG first, so a half-written file is never visible
    QFile staging(stagingPath);
    if (!staging.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
        return std::unexpected(staging.errorString());
    }

    // Only a scratch file this call created is removed, and the published link survives it
    const auto removeStaging = qScopeGuard([&staging] {
        staging.remove();
    });

    QImageWriter writer(&staging, "png");
    if (!writer.write(image)) {
        return std::unexpected(writer.errorString());
    }
    staging.close();
    if (staging.error() != QFileDevice::NoError) {
        return std::unexpected(staging.errorString());
    }

    // Publishing fails if the name is taken, so count up until a free name is found
    const QString stem = QFileInfo(source).completeBaseName() + u'_' + QString::number(scale, 'g', 6) + u'x';
    const QDir directory(outputDir);
    for (int number = 0;; ++number) {
        const QString name = number == 0 ? stem + u".png"_s : u"%1_%2.png"_s.arg(stem).arg(number);
        QString destination = directory.filePath(name);

        const auto published = publish(stagingPath, destination);
        if (!published) {
            return std::unexpected(published.error());
        }
        if (*published == Publication::Published) {
            return destination;
        }
    }
}
}
