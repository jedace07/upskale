#pragma once

#include <QImage>
#include <QImageIOHandler>
#include <QImageReader>

// Upright decoding, including the EXIF orientation of the containers Qt reads without
// honoring it
namespace Upskale
{
// How a decoded image is turned upright. Qt applies its own transform when the reader
// auto-transforms, and only the PNG eXIf and WebP EXIF chunks it skips leave a container
// orientation to apply afterwards; at most one of the two is set
struct Orientation {
    QImageIOHandler::Transformations native;
    QImageIOHandler::Transformations container;

    // Whether the upright image swaps the stored width and height
    [[nodiscard]] bool transposed() const;
};

// The orientation of the file a reader was opened on. Call it before read(), since some
// handlers, such as PNG's, forget their format once they have decoded
[[nodiscard]] Orientation orientation(const QImageReader &reader);

// Turn an image upright the way QImageReader's automatic transform does
[[nodiscard]] QImage applyOrientation(const QImage &image, QImageIOHandler::Transformations orientation);
}
