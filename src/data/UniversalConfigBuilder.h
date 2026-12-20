#pragma once

#include "core/Models.h"

#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QString>

namespace VoidRay {

struct ConfigBuildResult {
    bool ok = false;
    QString json;
    QString error;
    int clashApiPort = 0;
    int xrayApiPort = 0;

    static ConfigBuildResult success(QString j, int clashPort = 0, int xrayPort = 0) {
        return {true, std::move(j), {}, clashPort, xrayPort};
    }
    static ConfigBuildResult failure(QString err) {
        return {false, {}, std::move(err), 0, 0};
    }
};

class UniversalConfigBuilder {
public:
    static ConfigBuildResult buildSingBoxJson(
        const ServerProfile& profile,
        const AppSettings& settings,
        int clashApiPort = 9090);

    static ConfigBuildResult buildXrayJson(
        const ServerProfile& profile,
        const AppSettings& settings,
        int xrayApiPort = 10085);

    static QPair<QString, QMap<QString, int>> buildSingBoxPingJson(
        const QList<QPair<ServerProfile, int>>& targets,
        const AppSettings& settings);

    static ConfigBuildResult buildXrayPingJson(
        const ServerProfile& profile,
        const AppSettings& settings,
        int listenPort);

private:
    static ConfigBuildResult patchRawSingBoxJson(
        const QString& rawJson,
        const AppSettings& settings,
        int clashApiPort);

    static ConfigBuildResult patchRawXrayJson(
        const QString& rawJson,
        const AppSettings& settings,
        int xrayApiPort);

    static QJsonObject buildSingBoxMixedInbound(const AppSettings& settings);
    static QJsonObject buildSingBoxTunInbound(const AppSettings& settings);
    static QJsonObject buildSingBoxDns(const AppSettings& settings);
    static QJsonObject buildSingBoxRoute(const AppSettings& settings);
    static std::optional<QJsonObject> buildSingBoxOutbound(const ProxyOutbound& o, const QString& tag = QStringLiteral("proxy"));
    static QJsonObject buildSingBoxWireGuardEndpoint(const ProxyOutbound& o, const QString& tag);
    static std::optional<QJsonObject> buildSingBoxTls(const ProxyOutbound& o);
    static std::optional<QJsonObject> buildSingBoxTransport(const ProxyOutbound& o);

    static QJsonObject buildXraySocksInbound(const AppSettings& settings);
    static QJsonObject buildXrayHttpInbound(const AppSettings& settings);
    static QJsonObject buildXrayTunInbound(const AppSettings& settings);
    static QJsonObject buildXrayDns(const AppSettings& settings, const QString& proxyServerHost = {}, const QString& bootstrapDnsIp = {});
    static QJsonObject buildXrayRouting(const AppSettings& settings, bool hasApi, const QString& bootstrapDnsIp = {});
    static std::optional<QJsonObject> buildXrayOutbound(const ProxyOutbound& o);
    static QJsonObject buildXrayStreamSettings(const ProxyOutbound& o);

    static QString detectBootstrapDnsIp(const AppSettings& settings);
    static bool isIpLiteral(const QString& host);

    static QString toSingBoxLogLevel(LogLevelPreference level);
    static QString toXrayLogLevel(LogLevelPreference level);
};

} // namespace VoidRay
