#pragma once

#include <QByteArrayView>
#include <QImage>
#include <QImageIOHandler>
#include <QString>

// EXIF orientation for the containers Qt reads without honoring it
namespace Upskale
{
// The orientation stored in a PNG eXIf or WebP EXIF chunk, or none for other formats
[[nodiscard]] QImageIOHandler::Transformations containerOrientation(const QString &path, QByteArrayView format);

// Turn an image upright the way QImageReader's automatic transform does
[[nodiscard]] QImage applyOrientation(const QImage &image, QImageIOHandler::Transformations orientation);
}
