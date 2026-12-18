#pragma once

#include <QQuickImageProvider>
#include <QString>

// Bounded, upright previews that Qt Quick decodes on its image thread
namespace Upskale
{
// Width over height as shown, from the header and the EXIF rotation inference uses
[[nodiscard]] double imageAspect(const QString &path);

// Loads upright thumbnails for previewUrl() tokens without blocking the interface
class PreviewProvider : public QQuickImageProvider
{
public:
    PreviewProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
}
