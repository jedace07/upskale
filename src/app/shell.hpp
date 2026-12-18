#pragma once

#include <QString>

#include <memory>

class QGuiApplication;

namespace Upskale
{
// A top-level window tailored to one platform's Qt Quick Controls style
enum class Shell {
    Kirigami,
    Fusion,
    Windows,
    MacOS,
};

// The shell's QML file, relative to the Upskale module's shells folder
[[nodiscard]] QString shellFileName(Shell shell);

// Whether Kirigami was built for the Qt this process runs on
[[nodiscard]] bool kirigamiAvailable();

// Pick the shell from UPSKALE_SHELL or from the running platform
[[nodiscard]] Shell chooseShell();

// Select the platform's native Qt Quick Controls style, before any QML loads
void configureStyle();

// Whether controls are drawn by KDE's desktop style, which follows the desktop's fonts
[[nodiscard]] bool usesKdeStyle();

// Whether controls are drawn by Qt's Fusion style on non-KDE Linux desktops
[[nodiscard]] bool usesFusionStyle();

// Create the application object the selected style needs
[[nodiscard]] std::unique_ptr<QGuiApplication> createApplication(int &argc, char **argv);
}
