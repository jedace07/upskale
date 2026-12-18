#include "common/exif.hpp"

#include <QByteArray>
#include <QByteArrayView>
#include <QFile>
#include <QString>
#include <QTransform>
#include <QtEndian>

#include <array>
#include <cstdint>
#include <optional>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
constexpr std::uint16_t orientationTag = 0x0112;
constexpr std::uint16_t shortType = 3;
constexpr qsizetype tiffEntrySize = 12;

// EXIF blocks bigger than this are not worth reading for one tag
constexpr std::uint32_t maxExifSize = 1024 * 1024;

std::uint16_t read16(QByteArrayView data, qsizetype offset, bool littleEndian)
{
    const void *bytes = data.sliced(offset).data();
    return littleEndian ? qFromLittleEndian<std::uint16_t>(bytes) : qFromBigEndian<std::uint16_t>(bytes);
}

std::uint32_t read32(QByteArrayView data, qsizetype offset, bool littleEndian)
{
    const void *bytes = data.sliced(offset).data();
    return littleEndian ? qFromLittleEndian<std::uint32_t>(bytes) : qFromBigEndian<std::uint32_t>(bytes);
}

// Qt's mapping of the eight EXIF orientations, which QImageReader uses for JPEG
QImageIOHandler::Transformations fromExif(std::uint16_t orientation)
{
    switch (orientation) {
    case 2:
        return QImageIOHandler::TransformationMirror;
    case 3:
        return QImageIOHandler::TransformationRotate180;
    case 4:
        return QImageIOHandler::TransformationFlip;
    case 5:
        return QImageIOHandler::TransformationFlipAndRotate90;
    case 6:
        return QImageIOHandler::TransformationRotate90;
    case 7:
        return QImageIOHandler::TransformationMirrorAndRotate90;
    case 8:
        return QImageIOHandler::TransformationRotate270;
    default:
        return QImageIOHandler::TransformationNone;
    }
}

// Find the orientation in a TIFF-structured EXIF block's first directory
QImageIOHandler::Transformations parseTiff(QByteArrayView data)
{
    // Some writers keep the JPEG APP1 signature in front of the TIFF header
    if (data.startsWith("Exif\0\0"_ba)) {
        data = data.sliced(6);
    }
    if (data.size() < 8) {
        return QImageIOHandler::TransformationNone;
    }

    bool littleEndian = false;
    if (data.startsWith("II"_ba)) {
        littleEndian = true;
    } else if (!data.startsWith("MM"_ba)) {
        return QImageIOHandler::TransformationNone;
    }
    if (read16(data, 2, littleEndian) != 42) {
        return QImageIOHandler::TransformationNone;
    }

    const qsizetype directory = read32(data, 4, littleEndian);
    if (directory + 2 > data.size()) {
        return QImageIOHandler::TransformationNone;
    }
    const int entries = read16(data, directory, littleEndian);
    for (int i = 0; i < entries; ++i) {
        const qsizetype entry = directory + 2 + (i * tiffEntrySize);
        if (entry + tiffEntrySize > data.size()) {
            break;
        }
        if (read16(data, entry, littleEndian) == orientationTag && read16(data, entry + 2, littleEndian) == shortType) {
            return fromExif(read16(data, entry + 8, littleEndian));
        }
    }
    return QImageIOHandler::TransformationNone;
}

// Read a chunk's payload when it is small enough to bother with
std::optional<QByteArray> readPayload(QFile &file, std::uint32_t size)
{
    if (size > maxExifSize) {
        return std::nullopt;
    }
    QByteArray payload = file.read(size);
    if (payload.size() != static_cast<qsizetype>(size)) {
        return std::nullopt;
    }
    return payload;
}

// PNG chunks are a big-endian length, a type, the data and a CRC
std::optional<QByteArray> pngExif(QFile &file)
{
    constexpr qint64 signatureSize = 8;
    if (!file.seek(signatureSize)) {
        return std::nullopt;
    }
    std::array<char, 8> header{};
    while (file.read(header.data(), header.size()) == static_cast<qint64>(header.size())) {
        const QByteArrayView view(header.data(), header.size());
        const std::uint32_t length = read32(view, 0, false);
        const QByteArrayView type = view.sliced(4);
        if (type == "eXIf"_ba) {
            return readPayload(file, length);
        }
        if (type == "IEND"_ba || !file.seek(file.pos() + length + 4)) {
            break;
        }
    }
    return std::nullopt;
}

// WebP is a RIFF file of little-endian sized chunks padded to an even length
std::optional<QByteArray> webpExif(QFile &file)
{
    const QByteArray riff = file.read(12);
    if (riff.size() != 12 || !riff.startsWith("RIFF") || riff.sliced(8) != "WEBP"_ba) {
        return std::nullopt;
    }
    std::array<char, 8> header{};
    while (file.read(header.data(), header.size()) == static_cast<qint64>(header.size())) {
        const QByteArrayView view(header.data(), header.size());
        const std::uint32_t length = read32(view, 4, true);
        if (view.first(4) == "EXIF"_ba) {
            return readPayload(file, length);
        }
        if (!file.seek(file.pos() + length + (length % 2))) {
            break;
        }
    }
    return std::nullopt;
}

// The orientation stored in a PNG eXIf or WebP EXIF chunk, or none for other formats
QImageIOHandler::Transformations containerOrientation(const QString &path, QByteArrayView format)
{
    const bool png = format.compare("png"_ba, Qt::CaseInsensitive) == 0;
    const bool webp = format.compare("webp"_ba, Qt::CaseInsensitive) == 0;
    if (!png && !webp) {
        return QImageIOHandler::TransformationNone;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QImageIOHandler::TransformationNone;
    }
    const std::optional<QByteArray> exif = png ? pngExif(file) : webpExif(file);
    return exif ? parseTiff(*exif) : QImageIOHandler::TransformationNone;
}
}

bool Orientation::transposed() const
{
    return (native | container).testFlag(QImageIOHandler::TransformationRotate90);
}

Orientation orientation(const QImageReader &reader)
{
    const QImageIOHandler::Transformations native = reader.transformation();
    if (native != QImageIOHandler::TransformationNone) {
        return Orientation{.native = native, .container = QImageIOHandler::TransformationNone};
    }
    return Orientation{.native = native, .container = containerOrientation(reader.fileName(), reader.format())};
}

QImage applyOrientation(const QImage &image, QImageIOHandler::Transformations orientation)
{
    // Mirror, flip, then rotate, in the order QImageReader applies them
    QImage result = image;
    Qt::Orientations flips;
    if (orientation.testFlag(QImageIOHandler::TransformationMirror)) {
        flips |= Qt::Horizontal;
    }
    if (orientation.testFlag(QImageIOHandler::TransformationFlip)) {
        flips |= Qt::Vertical;
    }
    if (flips != Qt::Orientations()) {
        result = result.flipped(flips);
    }
    if (orientation.testFlag(QImageIOHandler::TransformationRotate90)) {
        result = result.transformed(QTransform().rotate(90));
    }
    return result;
}
}
