#include "app_controller.hpp"
#include "common/macos_sandbox.hpp"
#include "dialogs.hpp"
#include "icons.hpp"
#include "preview.hpp"
#include "shell.hpp"
#include "version.hpp"
#include "worker_host.hpp"

#include <QFont>
#include <QGuiApplication>
#include <QImageReader>
#include <QLoggingCategory>
#include <QQmlApplicationEngine>
#include <QQmlExtensionPlugin>
#include <QTimer>
#include <QUrl>
#include <QWindow>

#include <algorithm>
#include <chrono>

using namespace Qt::StringLiterals;

Q_IMPORT_QML_PLUGIN(UpskaleViewsPlugin)

using namespace std::chrono_literals;

namespace
{
Q_LOGGING_CATEGORY(lcApp, "upskale.app")

// Some desktops default to fonts too small for the dense queue layout
constexpr double minFontSize = 12.0;

// Previews decode whole images, so allow as much as the worker does, in MiB
constexpr int allocationLimitMiB = 1024;

// How long the packaged worker may take to start and verify its model
constexpr auto bundleCheckTimeout = 30s;

// Start the signed worker and check its bundled model without probing a GPU
int checkPackagedWorker()
{
    Upskale::WorkerHost worker;
    if (const auto denied = Upskale::checkSandboxWriteDenied(); !denied) {
        qCCritical(lcApp).noquote() << denied.error();
        return 1;
    }

    bool ready = false;
    QObject::connect(&worker, &Upskale::WorkerHost::received, &worker, [&ready](const Upskale::WorkerEvent &event) {
        if (std::holds_alternative<Upskale::Events::ModelReady>(event)) {
            ready = true;
        } else if (const auto *error = std::get_if<Upskale::Events::Error>(&event)) {
            qCCritical(lcApp).noquote() << error->message;
        }
    });
    QObject::connect(&worker, &Upskale::WorkerHost::diagnostic, &worker, [](const QString &text) {
        qCCritical(lcApp).noquote() << text;
    });
    QObject::connect(&worker, &Upskale::WorkerHost::finished, &worker, [&ready](const Upskale::WorkerExit &exit) {
        if (const auto *failed = std::get_if<Upskale::WorkerExits::FailedToStart>(&exit)) {
            qCCritical(lcApp).noquote() << failed->error;
        } else if (std::holds_alternative<Upskale::WorkerExits::Crashed>(exit)) {
            qCCritical(lcApp) << "The worker crashed";
        }
        const auto *exited = std::get_if<Upskale::WorkerExits::Exited>(&exit);
        QCoreApplication::exit(ready && exited != nullptr && exited->code == 0 ? 0 : 1);
    });

    QTimer::singleShot(0, &worker, [&worker] {
        worker.start(Upskale::WorkerMode::CheckBundle);
    });
    QTimer::singleShot(bundleCheckTimeout, &worker, [] {
        QCoreApplication::exit(1);
    });
    const int result = QCoreApplication::exec();
    worker.shutdown();
    return result;
}
}

int main(int argc, char *argv[])
{
    // The sandboxed app runs QML without the JIT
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
    QImageReader::setAllocationLimit(allocationLimitMiB);

    // Declared before the engine, so QML never outlives its view model
    Upskale::AppController controller;
    QQmlEngine::setObjectOwnership(&controller, QQmlEngine::CppOwnership);

    QQmlApplicationEngine engine;
    engine.addImageProvider(Upskale::previewProvider, new Upskale::PreviewProvider);
    engine.setInitialProperties({{u"controller"_s, QVariant::fromValue(&controller)}});
    engine.load(QUrl(u"qrc:/qt/qml/Upskale/shells/"_s + Upskale::shellFileName(shell)));

    // No root object means the QML failed to load, and the errors are already logged
    if (engine.rootObjects().isEmpty()) {
        controller.shutdown();
        return 1;
    }

    // Packaging checks that QML loads without starting model setup
    if (qEnvironmentVariable("UPSKALE_STARTUP_CHECK") == "1"_L1) {
        QGuiApplication::setQuitOnLastWindowClosed(false);
        for (QObject *root : engine.rootObjects()) {
            if (auto *window = qobject_cast<QWindow *>(root)) {
                window->close();
            }
        }
        return Upskale::usesMacosSandbox() ? checkPackagedWorker() : 0;
    }

    // Start setup once the event loop runs, so the window appears first
    QTimer::singleShot(0, &controller, &Upskale::AppController::prepare);
    QObject::connect(app.get(), &QCoreApplication::aboutToQuit, &controller, &Upskale::AppController::shutdown);
    return QGuiApplication::exec();
}
