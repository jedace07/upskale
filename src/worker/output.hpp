#pragma once

#include <QImage>
#include <QString>

#include <expected>

namespace Upskale
{
// Publish a complete PNG under a new name in the output folder and never overwrite a
// file. The scratch file shares the folder, so an exclusive hard link publishes it
// atomically; file systems without hard links get an exclusive copy instead
[[nodiscard]] std::expected<QString, QString>
saveOutput(const QImage &image, const QString &source, const QString &outputDir, double scale, const QString &stagingPath);
}
