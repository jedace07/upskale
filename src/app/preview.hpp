#pragma once

#include <QLatin1StringView>
#include <QQuickImageProvider>
#include <QString>
#include <QStringView>
#include <QUrl>

// Bounded, upright previews that Qt Quick decodes on its image thread
namespace Upskale
{
// Registered by the UI as the image provider that decodes previewUrl() tokens
inline constexpr QLatin1StringView previewProvider{"preview"};

// Encode a local path as an unambiguous image provider URL
[[nodiscard]] QUrl previewUrl(const QString &path);

// Decode a token produced by previewUrl()
[[nodiscard]] QString previewPath(QStringView token);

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
