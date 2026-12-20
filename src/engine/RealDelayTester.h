#pragma once

#include "core/Models.h"

#include <QList>
#include <QObject>
#include <functional>

namespace VoidRay {

class RealDelayTester : public QObject {
    Q_OBJECT
public:
    explicit RealDelayTester(QObject* parent = nullptr);

    void testProfile(
        const ServerProfile& profile,
        const AppSettings& settings,
        std::function<void(const QString& profileId, qint64 latencyMs)> onResult);

    void testBatch(
        const QList<ServerProfile>& profiles,
        const AppSettings& settings,
        std::function<void(const QString& profileId, qint64 latencyMs)> onEachResult,
        std::function<void()> onFinished);

private:
    static qint64 runTcpPing(const QString& host, int port, int timeoutMs);
    static qint64 runWarmHttpProxyPing(int localHttpProxyPort, const QString& testUrl, int timeoutMs);
    static QList<int> allocateFreePorts(int count);
};

} // namespace VoidRay
