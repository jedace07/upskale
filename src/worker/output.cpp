#include "output.hpp"

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageWriter>
#include <QScopeGuard>

#include <filesystem>
#include <system_error>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
// Copy published files in pieces this large when hard links are unavailable
constexpr qint64 copyChunk = 1024LL * 1024;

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
