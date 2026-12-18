#include "preview.hpp"

#include "common/exif.hpp"

#include <QByteArray>
#include <QImageReader>
#include <QLoggingCategory>

#include <algorithm>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcPreview, "upskale.preview")

// Caps decoding cost even if QML asks for a huge preview
constexpr int maxPreviewEdge = 2048;

// A typical photo shape, used while the real geometry is unknown
constexpr double fallbackAspect = 1.5;

// Decode an upright thumbnail no larger than the requested size
QImage loadThumbnail(const QString &path, QSize requested)
{
    QImageReader reader(path);
    reader.setAutoTransform(true);

    // Qt applies its own orientation after decoding; the container's is applied below
    const Orientation upright = orientation(reader);

    // Scaling happens before rotating, so sideways images get the box turned too
    const auto edge = [](int length) {
        return length > 0 ? std::min(maxPreviewEdge, length) : maxPreviewEdge;
    };
    QSize box(edge(requested.width()), edge(requested.height()));
    if (upright.transposed()) {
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
    return upright.container == QImageIOHandler::TransformationNone ? image : applyOrientation(image, upright.container);
}
}

QUrl previewUrl(const QString &path)
{
    if (path.isEmpty()) {
        return {};
    }

    // Base64 keeps slashes, spaces and non-ASCII names intact inside the URL
    const QByteArray token = path.toUtf8().toBase64(QByteArray::Base64UrlEncoding);
    return QUrl(u"image://"_s + previewProvider + u'/' + QString::fromLatin1(token));
}

QString previewPath(QStringView token)
{
    return QString::fromUtf8(QByteArray::fromBase64(token.toLatin1(), QByteArray::Base64UrlEncoding));
}

double imageAspect(const QString &path)
{
    const QImageReader reader(path);
    const QSize size = reader.size();
    if (size.isEmpty()) {
        qCWarning(lcPreview).noquote() << "Could not read preview geometry for" << path << '-' << reader.errorString();
        return fallbackAspect;
    }

    return orientation(reader).transposed() ? static_cast<double>(size.height()) / size.width() : static_cast<double>(size.width()) / size.height();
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
