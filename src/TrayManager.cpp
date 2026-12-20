#include "TrayManager.h"

#include <QApplication>
#include <QIcon>

namespace VoidRay {

TrayManager::TrayManager(VoidRayController* controller, QWindow* mainWindow, QObject* parent)
    : QObject(parent)
    , m_controller(controller)
    , m_mainWindow(mainWindow) {
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    m_trayIcon = new QSystemTrayIcon(QIcon(QStringLiteral(":/voidray/icons/voidray.png")), this);
    m_menu = new QMenu();

    m_statusAction = m_menu->addAction(QStringLiteral("VoidRay — Disconnected"));
    m_statusAction->setEnabled(false);
    m_menu->addSeparator();

    m_toggleAction = m_menu->addAction(QStringLiteral("Connect"));
    connect(m_toggleAction, &QAction::triggered, m_controller, &VoidRayController::toggleConnection);

    QAction* showAction = m_menu->addAction(QStringLiteral("Show VoidRay"));
    connect(showAction, &QAction::triggered, this, &TrayManager::showMainWindow);

    m_menu->addSeparator();
    QAction* quitAction = m_menu->addAction(QStringLiteral("Quit"));
    connect(quitAction, &QAction::triggered, qApp, [this]() {
        m_controller->disconnectVpn();
        qApp->quit();
    });

    m_trayIcon->setContextMenu(m_menu);
    connect(m_trayIcon, &QSystemTrayIcon::activated, this, &TrayManager::onTrayActivated);
    connect(m_controller, &VoidRayController::connectionStateChanged, this, &TrayManager::updateTrayState);
    connect(m_controller, &VoidRayController::profilesChanged, this, &TrayManager::updateTrayState);

    updateTrayState();
    m_trayIcon->show();
}

bool TrayManager::isAvailable() const {
    return m_trayIcon != nullptr;
}

void TrayManager::updateTrayState() {
    if (!m_trayIcon) return;
    const bool connected = m_controller->isConnected();
    const bool busy = m_controller->isTransitioning();
    const QString profileName = m_controller->selectedProfile().value(QStringLiteral("name")).toString();

    QString status = QStringLiteral("Disconnected");
    if (connected) status = profileName.isEmpty() ? QStringLiteral("Connected") : QStringLiteral("Connected — %1").arg(profileName);
    else if (busy) status = QStringLiteral("Connecting...");

    m_statusAction->setText(QStringLiteral("VoidRay — %1").arg(status));
    m_toggleAction->setText((connected || busy) ? QStringLiteral("Disconnect") : QStringLiteral("Connect"));
    m_trayIcon->setToolTip(QStringLiteral("VoidRay (%1)").arg(status));
}

void TrayManager::onTrayActivated(QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
        showMainWindow();
    }
}

void TrayManager::showMainWindow() {
    if (!m_mainWindow) return;
    m_mainWindow->show();
    m_mainWindow->raise();
    m_mainWindow->requestActivate();
}

} // namespace VoidRay
