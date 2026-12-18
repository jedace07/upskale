#include "icons.hpp"

#include <QGuiApplication>
#include <QIcon>
#include <QStyleHints>

using namespace Qt::StringLiterals;

namespace Upskale
{
void configureIcons()
{
    // Breeze colors its icons per theme, so pick the dark or light copy once
    const bool dark = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
    const QString theme = dark ? u"breeze-dark"_s : u"breeze"_s;

    QIcon::setThemeSearchPaths(QIcon::themeSearchPaths() << u":/icons"_s);

    // Linux desktops keep their own icon theme and fall back to the bundled one, while
    // Windows and macOS use it outright so icons never mix with Qt's partial native sets
#if defined(Q_OS_WIN) || defined(Q_OS_MACOS)
    QIcon::setThemeName(theme);
#else
    QIcon::setFallbackThemeName(theme);
#endif
}
}
