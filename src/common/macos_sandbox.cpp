#include "common/macos_sandbox.hpp"

#include "common/translate.hpp"

#include <QtEnvironmentVariables>

#ifdef Q_OS_MACOS
#include <QByteArray>
#include <QDir>
#include <QFile>

#include <CoreFoundation/CoreFoundation.h>

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace Upskale
{
#ifdef Q_OS_MACOS
namespace
{
// Serialize a bookmark with implicit scope from a path the app can already reach
std::expected<QString, QString> bookmarkFor(const QString &path, bool directory)
{
    const QByteArray encoded = QFile::encodeName(path);
    const CFURLRef url = CFURLCreateFromFileSystemRepresentation(nullptr, reinterpret_cast<const UInt8 *>(encoded.constData()), encoded.size(), directory);
    if (url == nullptr) {
        return std::unexpected(translate("Could not create a file URL for %1").arg(path));
    }
    const CFDataRef data = CFURLCreateBookmarkData(nullptr, url, 0, nullptr, nullptr, nullptr);
    CFRelease(url);
    if (data == nullptr) {
        return std::unexpected(translate("Could not share access to %1. Choose it again in the file picker.").arg(path));
    }
    const QByteArray bytes(reinterpret_cast<const char *>(CFDataGetBytePtr(data)), CFDataGetLength(data));
    CFRelease(data);
    return QString::fromLatin1(bytes.toHex());
}
}
#endif

bool usesMacosSandbox()
{
#ifdef Q_OS_MACOS
    // macOS sets this in every sandboxed process, and development builds run without one
    return qEnvironmentVariableIsSet("APP_SANDBOX_CONTAINER_ID");
#else
    return false;
#endif
}

std::expected<QStringList, QString> shareJobPaths(const QStringList &images, const QString &outputDir)
{
    QStringList bookmarks;
    if (!usesMacosSandbox()) {
        return bookmarks;
    }
#ifdef Q_OS_MACOS
    if (!QDir().mkpath(outputDir)) {
        return std::unexpected(translate("Could not create the output folder %1.").arg(outputDir));
    }
    for (const QString &image : images) {
        auto bookmark = bookmarkFor(image, false);
        if (!bookmark) {
            return std::unexpected(bookmark.error());
        }
        bookmarks.append(*bookmark);
    }
    auto folder = bookmarkFor(outputDir, true);
    if (!folder) {
        return std::unexpected(folder.error());
    }
    bookmarks.append(*folder);
#else
    Q_UNUSED(images)
    Q_UNUSED(outputDir)
#endif
    return bookmarks;
}

std::expected<void, QString> checkSandboxWriteDenied()
{
#ifdef Q_OS_MACOS
    const QString fixture = qEnvironmentVariable("UPSKALE_SANDBOX_CHECK_FILE");
    if (fixture.isEmpty()) {
        return {};
    }

    // Only a permission error proves the sandbox works; any other failure is reported
    const int descriptor = ::open(QFile::encodeName(fixture).constData(), O_RDWR);
    if (descriptor >= 0) {
        ::close(descriptor);
        return std::unexpected(translate("App Sandbox allowed opening an unselected file for writing."));
    }
    if (errno != EACCES && errno != EPERM) {
        return std::unexpected(QString::fromLocal8Bit(std::strerror(errno)));
    }
#endif
    return {};
}

SandboxAccess::~SandboxAccess()
{
#ifdef Q_OS_MACOS
    for (const void *url : m_urls) {
        CFURLStopAccessingSecurityScopedResource(static_cast<CFURLRef>(url));
        CFRelease(url);
    }
#endif
}

std::expected<SandboxAccess, QString> resolveBookmarks(const QStringList &bookmarks)
{
    SandboxAccess access;
    if (!usesMacosSandbox()) {
        return access;
    }
#ifdef Q_OS_MACOS
    constexpr CFURLBookmarkResolutionOptions options = kCFURLBookmarkResolutionWithoutUIMask | kCFURLBookmarkResolutionWithoutMountingMask;

    for (const QString &bookmark : bookmarks) {
        const QByteArray bytes = QByteArray::fromHex(bookmark.toLatin1());
        const CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(bytes.constData()), bytes.size());
        if (data == nullptr) {
            return std::unexpected(translate("Could not read a file access bookmark."));
        }

        Boolean stale = false;
        const CFURLRef url = CFURLCreateByResolvingBookmarkData(nullptr, data, options, nullptr, nullptr, &stale, nullptr);
        CFRelease(data);
        if (url != nullptr) {
            access.m_urls.push_back(url);
        }
        if (url == nullptr || stale) {
            return std::unexpected(translate("File access expired. Reselect the images and output folder."));
        }
    }
#else
    Q_UNUSED(bookmarks)
#endif
    return access;
}
}
