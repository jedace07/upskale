#include "common/macos_sandbox.hpp"

#include <QCoreApplication>
#include <QtEnvironmentVariables>

#ifdef Q_OS_MACOS
#include <QByteArray>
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
QString text(const char *source)
{
    return QCoreApplication::translate("Upskale", source);
}
}
#endif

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
        return std::unexpected(text("App Sandbox allowed opening an unselected file for writing."));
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
#ifdef Q_OS_MACOS
    constexpr CFURLBookmarkResolutionOptions options = kCFURLBookmarkResolutionWithoutUIMask | kCFURLBookmarkResolutionWithoutMountingMask;

    for (const QString &bookmark : bookmarks) {
        const QByteArray bytes = QByteArray::fromHex(bookmark.toLatin1());
        const CFDataRef data = CFDataCreate(nullptr, reinterpret_cast<const UInt8 *>(bytes.constData()), bytes.size());
        if (data == nullptr) {
            return std::unexpected(text("Could not read a file access bookmark."));
        }

        Boolean stale = false;
        const CFURLRef url = CFURLCreateByResolvingBookmarkData(nullptr, data, options, nullptr, nullptr, &stale, nullptr);
        CFRelease(data);
        if (url != nullptr) {
            access.m_urls.push_back(url);
        }
        if (url == nullptr || stale) {
            return std::unexpected(text("File access expired. Reselect the images and output folder."));
        }
    }
#else
    Q_UNUSED(bookmarks)
#endif
    return access;
}
}
