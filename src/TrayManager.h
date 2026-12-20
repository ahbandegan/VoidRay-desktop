#pragma once

#include "controller/VoidRayController.h"

#include <QAction>
#include <QMenu>
#include <QObject>
#include <QSystemTrayIcon>
#include <QWindow>

namespace VoidRay {

class TrayManager : public QObject {
    Q_OBJECT
public:
    explicit TrayManager(VoidRayController* controller, QWindow* mainWindow, QObject* parent = nullptr);
    ~TrayManager() override = default;

    bool isAvailable() const;

private slots:
    void updateTrayState();
    void onTrayActivated(QSystemTrayIcon::ActivationReason reason);
    void showMainWindow();

private:
    VoidRayController* m_controller = nullptr;
    QWindow* m_mainWindow = nullptr;
    QSystemTrayIcon* m_trayIcon = nullptr;
    QMenu* m_menu = nullptr;
    QAction* m_statusAction = nullptr;
    QAction* m_toggleAction = nullptr;
};

} // namespace VoidRay
