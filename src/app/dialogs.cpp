#include "dialogs.hpp"

#ifdef Q_OS_LINUX
#include <QFileInfo>
#include <QLibraryInfo>
#include <QLoggingCategory>
#include <QString>

using namespace Qt::StringLiterals;

namespace
{
Q_LOGGING_CATEGORY(lcDialogs, "upskale.dialogs")
}
#endif

namespace Upskale
{
void configureFilePortal()
{
    // Qt owns the D-Bus request and sets the right transient parent on Wayland, and
    // without the plugin Qt can still use its built-in QML picker
#ifdef Q_OS_LINUX
    // Asking for a theme Qt cannot load would break every dialog, not just the portal
    const QString plugins = QLibraryInfo::path(QLibraryInfo::PluginsPath);
    if (!QFileInfo::exists(plugins + u"/platformthemes/libqxdgdesktopportal.so"_s)) {
        qCWarning(lcDialogs) << "Qt's xdg-desktop-portal plugin is missing; native portal dialogs unavailable";
        return;
    }
    qputenv("QT_QPA_PLATFORMTHEME", "xdgdesktopportal");
#endif
}
}
