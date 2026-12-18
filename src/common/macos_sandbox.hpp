#pragma once

#include <QString>
#include <QStringList>

#include <expected>
#include <vector>

// App Sandbox file access for the packaged macOS app and its worker. Outside the
// sandbox there is nothing to share, so these functions do nothing
namespace Upskale
{
// Whether this process runs inside the macOS App Sandbox, as the packaged app does
[[nodiscard]] bool usesMacosSandbox();

// Fail the packaging smoke check if the private fixture it names can be opened for writing
[[nodiscard]] std::expected<void, QString> checkSandboxWriteDenied();

// Keeps the worker's sandbox extended to a job's files until it is destroyed
class SandboxAccess
{
public:
    SandboxAccess() = default;
    SandboxAccess(const SandboxAccess &) = delete;
    SandboxAccess &operator=(const SandboxAccess &) = delete;
    SandboxAccess(SandboxAccess &&other) noexcept = default;
    SandboxAccess &operator=(SandboxAccess &&) = delete;
    ~SandboxAccess();

private:
    friend std::expected<SandboxAccess, QString> resolveBookmarks(const QStringList &bookmarks);

    // CFURLRef values, kept opaque so this header stays free of CoreFoundation
    std::vector<const void *> m_urls;
};

// Bookmark a job's images and its output folder, creating the folder, for the worker;
// unsandboxed, the worker reaches them directly and this returns no bookmarks
[[nodiscard]] std::expected<QStringList, QString> shareJobPaths(const QStringList &images, const QString &outputDir);

// Resolve the bookmarks the app made for a job's images and output folder; unsandboxed,
// the bookmarks are ignored
[[nodiscard]] std::expected<SandboxAccess, QString> resolveBookmarks(const QStringList &bookmarks);
}
