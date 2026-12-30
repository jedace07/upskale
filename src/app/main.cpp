#include "app_controller.hpp"
#include "preview.hpp"
#include "version.hpp"

#include <QApplication>
#include <QIcon>
#include <QImageReader>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStyleHints>
#include <QTimer>
#include <QUrl>
#include <QWindow>

using namespace Qt::StringLiterals;

namespace
{
// Previews decode whole images, so allow as much as the worker does, in MiB
constexpr int allocationLimitMiB = 1024;

// Fall back to the Breeze icon theme from the KDE runtime on non-KDE desktops
void updateFallbackIconTheme(Qt::ColorScheme scheme)
{
    QIcon::setFallbackThemeName(scheme == Qt::ColorScheme::Dark ? u"breeze-dark"_s : u"breeze"_s);
}
}

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(u"org.kde.desktop"_s);
    }

    // KDE's desktop style renders through QStyle, which requires a QApplication
    QApplication app(argc, argv);
    QApplication::setOrganizationName(u"Upskale"_s);
    QApplication::setApplicationName(u"Upskale"_s);
    QApplication::setApplicationDisplayName(u"Upskale"_s);
    QApplication::setApplicationVersion(Upskale::applicationVersion);
    QGuiApplication::setDesktopFileName(Upskale::applicationId);

    const QStyleHints *hints = QGuiApplication::styleHints();
    updateFallbackIconTheme(hints->colorScheme());
    QApplication::setWindowIcon(QIcon::fromTheme(Upskale::applicationId));
    QObject::connect(hints, &QStyleHints::colorSchemeChanged, &app, &updateFallbackIconTheme);

    QImageReader::setAllocationLimit(allocationLimitMiB);

    // Declared before the engine, so QML never outlives its view model
    Upskale::AppController controller;
    QQmlEngine::setObjectOwnership(&controller, QQmlEngine::CppOwnership);

    QQmlApplicationEngine engine;
    engine.addImageProvider(Upskale::previewProvider, new Upskale::PreviewProvider);
    engine.setInitialProperties({{u"controller"_s, QVariant::fromValue(&controller)}});
    engine.load(QUrl(u"qrc:/qt/qml/Upskale/Main.qml"_s));

    // No root object means the QML failed to load, and the errors are already logged
    if (engine.rootObjects().isEmpty()) {
        controller.shutdown();
        return 1;
    }

    // Smoke tests verify that QML loads without starting model setup
    if (qEnvironmentVariable("UPSKALE_STARTUP_CHECK") == "1"_L1) {
        QGuiApplication::setQuitOnLastWindowClosed(false);
        for (QObject *root : engine.rootObjects()) {
            if (auto *window = qobject_cast<QWindow *>(root)) {
                window->close();
            }
        }
        return 0;
    }

    // Start setup once the event loop runs, so the window appears first
    QTimer::singleShot(0, &controller, &Upskale::AppController::prepare);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &controller, &Upskale::AppController::shutdown);
    return QApplication::exec();
}
