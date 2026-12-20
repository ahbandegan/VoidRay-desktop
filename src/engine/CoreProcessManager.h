#pragma once

#include "core/Models.h"
#include "engine/SystemProxyManager.h"

#include <QNetworkAccessManager>
#include <QObject>
#include <QProcess>
#include <QTimer>

namespace VoidRay {

class CoreProcessManager : public QObject {
    Q_OBJECT
public:
    explicit CoreProcessManager(QObject* parent = nullptr);
    ~CoreProcessManager() override;

    static QString resolveCoreBinary(VpnEngineType engine, const AppSettings& settings);
    static QString queryCoreVersion(VpnEngineType engine, const AppSettings& settings);

    void connectProfile(const ServerProfile& profile, const AppSettings& settings);
    void disconnectVpn();

    ConnectionStateKind state() const { return m_state; }
    QString errorMessage() const { return m_errorMessage; }
    qint64 connectedSinceMs() const { return m_connectedSinceMs; }
    VpnStatistics statistics() const { return m_stats; }

signals:
    void stateChanged(ConnectionStateKind state, const QString& errorMessage);
    void statsUpdated(const VpnStatistics& stats);
    void sessionRecorded(const TrafficRecord& record);

private slots:
    void onProcessStarted();
    void onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus);
    void onProcessError(QProcess::ProcessError error);
    void onReadyReadStdout();
    void onReadyReadStderr();
    void pollStats();

private:
    void setState(ConnectionStateKind state, const QString& errorMessage = QString());
    void cleanupRuntimeConfig();
    void finalizeSessionRecord();
    void pollSingBoxStats();
    void pollXrayStats();

    QProcess* m_process = nullptr;
    QTimer m_statsTimer;
    QNetworkAccessManager m_nam;
    SystemProxyManager m_systemProxy;

    ConnectionStateKind m_state = ConnectionStateKind::Disconnected;
    QString m_errorMessage;
    ServerProfile m_activeProfile;
    AppSettings m_activeSettings;
    QString m_activeBinary;
    QString m_runtimeConfigPath;
    int m_clashApiPort = 0;
    int m_xrayApiPort = 0;
    qint64 m_connectedSinceMs = 0;
    VpnStatistics m_stats;
    qint64 m_prevDownBytes = 0;
    qint64 m_prevUpBytes = 0;
    bool m_stoppingIntentionally = false;
    bool m_statsRequestInFlight = false;
};

} // namespace VoidRay
