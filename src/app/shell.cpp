#include "shell.hpp"

#include <QFileInfo>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QLoggingCategory>
#include <QQuickStyle>

#ifdef UPSKALE_KDE_STYLE
#include <QApplication>
#endif

#include <algorithm>
#include <array>

using namespace Qt::StringLiterals;

namespace Upskale
{
namespace
{
Q_LOGGING_CATEGORY(lcShell, "upskale.shell")

// Overrides detection, for trying a shell outside the environment it targets
constexpr auto shellVariable = "UPSKALE_SHELL";

struct ShellInfo {
    Shell shell;
    QLatin1StringView name;
    QLatin1StringView fileName;
};

constexpr std::array shells{
    ShellInfo{.shell = Shell::Kirigami, .name = "kirigami"_L1, .fileName = "KirigamiShell.qml"_L1},
    ShellInfo{.shell = Shell::Fusion, .name = "fusion"_L1, .fileName = "Fusion.qml"_L1},
    ShellInfo{.shell = Shell::Windows, .name = "windows"_L1, .fileName = "Windows.qml"_L1},
    ShellInfo{.shell = Shell::MacOS, .name = "macos"_L1, .fileName = "MacOS.qml"_L1},
};

// Each platform names its style, so packaged apps fail startup checks instead of
// quietly falling back to the Basic style
QString platformStyle()
{
    if (kirigamiAvailable()) {
        return u"org.kde.desktop"_s;
    }
#ifdef Q_OS_WIN
    return u"FluentWinUI3"_s;
#elifdef Q_OS_MACOS
    return u"macOS"_s;
#else
    return u"Fusion"_s;
#endif
}
}

QString shellFileName(Shell shell)
{
    const auto *info = std::ranges::find(shells, shell, &ShellInfo::shell);
    Q_ASSERT(info != shells.end());
    return info->fileName;
}

bool kirigamiAvailable()
{
    // Only the running Qt's own QML folder counts, a Kirigami built for another Qt crashes it
    const QString imports = QLibraryInfo::path(QLibraryInfo::QmlImportsPath);
    return QFileInfo::exists(imports + u"/org/kde/kirigami/qmldir"_s);
}

Shell chooseShell()
{
    if (const QString requested = qEnvironmentVariable(shellVariable); !requested.isEmpty()) {
        const auto *info = std::ranges::find_if(shells, [&requested](const ShellInfo &candidate) {
            return candidate.name == requested;
        });
        if (info != shells.end()) {
            return info->shell;
        }
        qCWarning(lcShell) << "Ignoring unknown" << shellVariable << "value" << requested;
    }

    if (kirigamiAvailable()) {
        return Shell::Kirigami;
    }
#ifdef Q_OS_WIN
    return Shell::Windows;
#elifdef Q_OS_MACOS
    return Shell::MacOS;
#else
    return Shell::Fusion;
#endif
}

void configureStyle()
{
    // A style given through the environment wins
    if (!qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        return;
    }
    QQuickStyle::setStyle(platformStyle());
}

bool usesKdeStyle()
{
    return QQuickStyle::name() == "org.kde.desktop"_L1;
}

bool usesFusionStyle()
{
    return QQuickStyle::name() == "Fusion"_L1;
}

std::unique_ptr<QGuiApplication> createApplication(int &argc, char **argv)
{
#ifdef UPSKALE_KDE_STYLE
    // KDE's desktop style draws its controls with a widget style such as Breeze,
    // which only a QApplication provides; without one it falls back to Fusion
    if (usesKdeStyle()) {
        return std::make_unique<QApplication>(argc, argv);
    }
#endif
    return std::make_unique<QGuiApplication>(argc, argv);
}
}
