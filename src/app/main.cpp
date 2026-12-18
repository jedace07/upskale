#include "common/paths.hpp"
#include "controller.hpp"
#include "dialogs.hpp"
#include "icons.hpp"
#include "shell.hpp"
#include "version.hpp"

#include <QFont>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QUrl>
#include <QWindow>

#include <algorithm>

using namespace Qt::StringLiterals;

Q_IMPORT_QML_PLUGIN(UpskaleViewsPlugin)

namespace
{
// Some desktops default to fonts too small for the dense queue layout
constexpr double minFontSize = 12.0;
}

int main(int argc, char *argv[])
{
    // Like the Python build, the sandboxed app runs QML without the JIT
    if (Upskale::usesMacosSandbox()) {
        qputenv("QV4_FORCE_INTERPRETER", "1");
    }

    // The portal theme and the style must be configured before the application exists
    Upskale::configureFilePortal();
    Upskale::configureStyle();
    const Upskale::Shell shell = Upskale::chooseShell();

    const auto app = Upskale::createApplication(argc, argv);
    QGuiApplication::setOrganizationName(u"Upskale"_s);
    QGuiApplication::setApplicationName(u"Upskale"_s);
    QGuiApplication::setApplicationDisplayName(u"Upskale"_s);
    QGuiApplication::setApplicationVersion(Upskale::applicationVersion);

    // Native styles keep their platform typography; Fusion gets a readable floor on Linux
    if (Upskale::usesFusionStyle()) {
        QFont font = QGuiApplication::font();
        font.setPointSizeF(std::max(minFontSize, font.pointSizeF()));
        QGuiApplication::setFont(font);
    }
    Upskale::configureIcons();

    // Declared before the engine, so QML never outlives its view model
    Upskale::AppController controller;
    QQmlEngine::setObjectOwnership(&controller, QQmlEngine::CppOwnership);

    QQmlApplicationEngine engine;
    engine.setInitialProperties({{u"controller"_s, QVariant::fromValue(&controller)}});
    engine.load(QUrl(u"qrc:/qt/qml/Upskale/shells/"_s + Upskale::shellFileName(shell)));

    // No root object means the QML failed to load, and the errors are already logged
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }

    // Packaging checks that QML loads without starting model setup
    if (qEnvironmentVariable("UPSKALE_STARTUP_CHECK") == "1"_L1) {
        for (QObject *root : engine.rootObjects()) {
            if (auto *window = qobject_cast<QWindow *>(root)) {
                window->close();
            }
        }
        return 0;
    }

    QObject::connect(app.get(), &QCoreApplication::aboutToQuit, &controller, &Upskale::AppController::shutdown);
    return QGuiApplication::exec();
}
