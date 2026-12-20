#include "MaterialIconProvider.h"
#include "TrayManager.h"
#include "controller/VoidRayController.h"
#include "core/Constants.h"

#include <QApplication>
#include <QFontDatabase>
#include <QIcon>
#include <QNetworkProxyFactory>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QWindow>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QString::fromLatin1(VoidRay::Constants::AppName));
    app.setOrganizationName(QString::fromLatin1(VoidRay::Constants::OrganizationName));
    app.setApplicationVersion(QStringLiteral(VOIDRAY_APP_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/voidray/icons/voidray.png")));

    // Respect OS system proxy for outbound HTTPS (subscriptions, GitHub core downloads)
    QNetworkProxyFactory::setUseSystemConfiguration(true);

    // Load StarRay Dark System bundled fonts (matching Android)
    const QStringList fontResources = {
        QStringLiteral(":/voidray/fonts/afacad_flux_semibold.ttf"),
        QStringLiteral(":/voidray/fonts/afacad_flux_bold.ttf"),
        QStringLiteral(":/voidray/fonts/instrument_sans_regular.ttf"),
        QStringLiteral(":/voidray/fonts/instrument_sans_medium.ttf"),
        QStringLiteral(":/voidray/fonts/instrument_sans_semibold.ttf"),
        QStringLiteral(":/voidray/fonts/instrument_sans_bold.ttf"),
        QStringLiteral(":/voidray/fonts/spline_sans_mono_medium.ttf"),
        QStringLiteral(":/voidray/fonts/spline_sans_mono_semibold.ttf"),
    };
    for (const QString& path : fontResources) {
        QFontDatabase::addApplicationFont(path);
    }

    QQuickStyle::setStyle(QStringLiteral("Basic"));

    VoidRay::VoidRayController controller;
    controller.initialize();

    QQmlApplicationEngine engine;
    engine.addImageProvider(QStringLiteral("voidray-icon"), new VoidRay::MaterialIconProvider());
    engine.rootContext()->setContextProperty(QStringLiteral("voidRay"), &controller);

    QObject::connect(
        &engine,
        &QQmlApplicationEngine::objectCreationFailed,
        &app,
        []() { QCoreApplication::exit(-1); },
        Qt::QueuedConnection);

    engine.loadFromModule(QStringLiteral("VoidRay"), QStringLiteral("Main"));

    QWindow* mainWindow = nullptr;
    if (!engine.rootObjects().isEmpty()) {
        mainWindow = qobject_cast<QWindow*>(engine.rootObjects().first());
    }

    VoidRay::TrayManager tray(&controller, mainWindow);
    if (tray.isAvailable()) {
        app.setQuitOnLastWindowClosed(false);
    }

    return app.exec();
}
