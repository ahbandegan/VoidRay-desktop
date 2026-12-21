#include "MaterialIconProvider.h"
#include "TrayManager.h"
#include "controller/VoidRayController.h"
#include "core/Constants.h"

#include <QApplication>
#include <QCryptographicHash>
#include <QEvent>
#include <QFileOpenEvent>
#include <QFontDatabase>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QNetworkProxyFactory>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTimer>
#include <QWindow>
#include <functional>
#include <memory>

namespace {

QString ipcServerName() {
    const QString user = qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME", QStringLiteral("default")));
    const QByteArray hash = QCryptographicHash::hash(user.toUtf8(), QCryptographicHash::Sha256).toHex().left(12);
    return QStringLiteral("voidray-desktop-%1").arg(QString::fromLatin1(hash));
}

QString extractDeepLinkArg(const QStringList& args) {
    for (int i = 1; i < args.size(); ++i) {
        const QString trimmed = args.at(i).trimmed();
        if (trimmed.startsWith(QStringLiteral("voidray://"), Qt::CaseInsensitive)) {
            return trimmed;
        }
    }
    return QString();
}

void activateWindow(QWindow* window) {
    if (!window) return;
    if (window->windowStates().testFlag(Qt::WindowMinimized)) {
        window->setWindowStates(window->windowStates() & ~Qt::WindowMinimized);
    }
    window->show();
    window->raise();
    window->requestActivate();
}

class DeepLinkEventFilter final : public QObject {
public:
    explicit DeepLinkEventFilter(std::function<void(const QString&)> onUrl, QObject* parent = nullptr)
        : QObject(parent)
        , m_onUrl(std::move(onUrl)) {}

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::FileOpen) {
            auto* openEvent = static_cast<QFileOpenEvent*>(event);
            const QString url = openEvent->url().toString();
            if (url.startsWith(QStringLiteral("voidray://"), Qt::CaseInsensitive)) {
                m_onUrl(url);
                return true;
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    std::function<void(const QString&)> m_onUrl;
};

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    app.setApplicationName(QString::fromLatin1(VoidRay::Constants::AppName));
    app.setOrganizationName(QString::fromLatin1(VoidRay::Constants::OrganizationName));
    app.setApplicationVersion(QStringLiteral(VOIDRAY_APP_VERSION));
    app.setWindowIcon(QIcon(QStringLiteral(":/voidray/icons/voidray.png")));

    const QString serverName = ipcServerName();
    const QString initialDeepLink = extractDeepLinkArg(app.arguments());

    // Forward deep link or activation request to an already running instance
    {
        QLocalSocket probe;
        probe.connectToServer(serverName, QIODevice::WriteOnly);
        if (probe.waitForConnected(250)) {
            const QByteArray payload = (initialDeepLink.isEmpty()
                ? QStringLiteral("__ACTIVATE__")
                : initialDeepLink).toUtf8() + '\n';
            probe.write(payload);
            probe.flush();
            probe.waitForBytesWritten(500);
            probe.disconnectFromServer();
            return 0;
        }
    }

    QLocalServer::removeServer(serverName);
    QLocalServer ipcServer;
    ipcServer.listen(serverName);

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

    auto dispatchExternalMessage = [&controller, mainWindow](const QString& rawMsg) {
        activateWindow(mainWindow);
        const QString trimmed = rawMsg.trimmed();
        if (trimmed.startsWith(QStringLiteral("voidray://"), Qt::CaseInsensitive)) {
            controller.handleDeepLink(trimmed);
        }
    };

    QObject::connect(&ipcServer, &QLocalServer::newConnection, &app, [&ipcServer, dispatchExternalMessage]() {
        while (QLocalSocket* client = ipcServer.nextPendingConnection()) {
            auto buffer = std::make_shared<QByteArray>();
            auto handled = std::make_shared<bool>(false);

            auto flushBuffer = [client, buffer, handled, dispatchExternalMessage]() {
                if (*handled) return;
                buffer->append(client->readAll());
                const qsizetype newlineIdx = buffer->indexOf('\n');
                if (newlineIdx >= 0 || client->state() != QLocalSocket::ConnectedState) {
                    *handled = true;
                    const QByteArray line = newlineIdx >= 0 ? buffer->left(newlineIdx) : *buffer;
                    dispatchExternalMessage(QString::fromUtf8(line));
                    client->disconnectFromServer();
                }
            };

            QObject::connect(client, &QLocalSocket::readyRead, client, flushBuffer);
            QObject::connect(client, &QLocalSocket::disconnected, client, [client, flushBuffer]() {
                flushBuffer();
                client->deleteLater();
            });
        }
    });

    DeepLinkEventFilter fileOpenFilter(dispatchExternalMessage, &app);
    app.installEventFilter(&fileOpenFilter);

    if (!initialDeepLink.isEmpty()) {
        QTimer::singleShot(0, &controller, [&controller, initialDeepLink]() {
            controller.handleDeepLink(initialDeepLink);
        });
    }

    VoidRay::TrayManager tray(&controller, mainWindow);
    if (tray.isAvailable()) {
        app.setQuitOnLastWindowClosed(false);
    }

    return app.exec();
}
