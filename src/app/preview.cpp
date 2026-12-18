#include "preview.hpp"

#include "common/exif.hpp"
#include "image_queue.hpp"

#include <QImageReader>
#include <QLoggingCategory>

#include <algorithm>

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcPreview, "upskale.preview")

// Caps decoding cost even if QML asks for a huge preview
constexpr int maxPreviewEdge = 2048;

// A typical photo shape, used while the real geometry is unknown
constexpr double fallbackAspect = 1.5;

// How the image is turned upright, whether Qt applies it or the container code does
QImageIOHandler::Transformations orientationOf(const QImageReader &reader, const QString &path)
{
    const QImageIOHandler::Transformations native = reader.transformation();
    return native != QImageIOHandler::TransformationNone ? native : containerOrientation(path, reader.format());
}

// Decode an upright thumbnail no larger than the requested size
QImage loadThumbnail(const QString &path, QSize requested)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);

    // Qt applies its own orientation after decoding; the container's is applied below
    const QImageIOHandler::Transformations native = reader.transformation();
    const QImageIOHandler::Transformations container =
        native == QImageIOHandler::TransformationNone ? containerOrientation(path, reader.format()) : QImageIOHandler::TransformationNone;
    const bool transposed = (native | container).testFlag(QImageIOHandler::TransformationRotate90);

    // Scaling happens before rotating, so sideways images get the box turned too
    const auto edge = [](int length) {
        return length > 0 ? std::min(maxPreviewEdge, length) : maxPreviewEdge;
    };
    QSize box(edge(requested.width()), edge(requested.height()));
    if (transposed) {
        box.transpose();
    }
    if (const QSize size = reader.size(); size.isValid() && (size.width() > box.width() || size.height() > box.height())) {
        reader.setScaledSize(size.scaled(box, Qt::KeepAspectRatio).expandedTo(QSize(1, 1)));
    }

    const QImage image = reader.read();
    if (image.isNull()) {
        qCWarning(lcPreview).noquote() << "Could not load image preview:" << path << '-' << reader.errorString();
        return {};
    }
    return container == QImageIOHandler::TransformationNone ? image : applyOrientation(image, container);
}
}

double imageAspect(const QString &path)
{
    const QImageReader reader(path);
    const QSize size = reader.size();
    if (size.isEmpty()) {
        qCWarning(lcPreview).noquote() << "Could not read preview geometry for" << path << '-' << reader.errorString();
        return fallbackAspect;
    }

    const bool transposed = orientationOf(reader, path).testFlag(QImageIOHandler::TransformationRotate90);
    return transposed ? static_cast<double>(size.height()) / size.width() : static_cast<double>(size.width()) / size.height();
}

PreviewProvider::PreviewProvider()
    : QQuickImageProvider(QQuickImageProvider::Image, QQuickImageProvider::ForceAsynchronousImageLoading)
{
}

QImage PreviewProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    // An empty image shows the delegate's placeholder instead of breaking the list
    QImage image = loadThumbnail(previewPath(id), requestedSize);
    if (size != nullptr) {
        *size = image.size();
    }
    return image;
}
}
