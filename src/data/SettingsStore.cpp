#include "data/SettingsStore.h"
#include "core/Constants.h"

#include <QSettings>

namespace VoidRay {

AppSettings SettingsStore::load() const {
    QSettings s(QString::fromLatin1(Constants::OrganizationName), QString::fromLatin1(Constants::AppName));
    AppSettings cfg;
    cfg.selectedEngine = engineFromKey(s.value(QStringLiteral("engine"), QStringLiteral("sing-box")).toString());
    cfg.proxyMode = proxyModeFromKey(s.value(QStringLiteral("proxyMode"), QStringLiteral("SYSTEM_PROXY")).toString());
    cfg.localSocksPort = s.value(QStringLiteral("localSocksPort"), Constants::DefaultSocksPort).toInt();
    cfg.localHttpPort = s.value(QStringLiteral("localHttpPort"), Constants::DefaultHttpPort).toInt();
    cfg.autoConnectOnLaunch = s.value(QStringLiteral("autoConnectOnLaunch"), false).toBool();
    cfg.reconnectOnNetworkChange = s.value(QStringLiteral("reconnectOnNetworkChange"), true).toBool();
    cfg.ipv6Enabled = s.value(QStringLiteral("ipv6Enabled"), false).toBool();
    cfg.bypassLan = s.value(QStringLiteral("bypassLan"), true).toBool();
    cfg.dnsPrimary = s.value(QStringLiteral("dnsPrimary"), QString::fromLatin1(Constants::DefaultDnsPrimary)).toString();
    cfg.dnsSecondary = s.value(QStringLiteral("dnsSecondary"), QString::fromLatin1(Constants::DefaultDnsSecondary)).toString();
    cfg.mtu = s.value(QStringLiteral("mtu"), Constants::DefaultMtu).toInt();
    cfg.routingMode = routingModeFromKey(s.value(QStringLiteral("routingMode"), QStringLiteral("BYPASS_LAN")).toString());
    cfg.enableSniffing = s.value(QStringLiteral("enableSniffing"), true).toBool();
    cfg.enableFakeDns = s.value(QStringLiteral("enableFakeDns"), false).toBool();
    cfg.logLevel = logLevelFromKey(s.value(QStringLiteral("logLevel"), QStringLiteral("INFO")).toString());
    cfg.pingTestUrl = s.value(QStringLiteral("pingTestUrl"), QString::fromLatin1(Constants::DefaultPingUrl)).toString();
    cfg.singBoxBinaryPath = s.value(QStringLiteral("singBoxBinaryPath"), QString()).toString();
    cfg.xrayBinaryPath = s.value(QStringLiteral("xrayBinaryPath"), QString()).toString();
    cfg.closeToTray = s.value(QStringLiteral("closeToTray"), true).toBool();
    return cfg;
}

void SettingsStore::save(const AppSettings& cfg) const {
    QSettings s(QString::fromLatin1(Constants::OrganizationName), QString::fromLatin1(Constants::AppName));
    s.setValue(QStringLiteral("engine"), engineToKey(cfg.selectedEngine));
    s.setValue(QStringLiteral("proxyMode"), proxyModeToKey(cfg.proxyMode));
    s.setValue(QStringLiteral("localSocksPort"), cfg.localSocksPort);
    s.setValue(QStringLiteral("localHttpPort"), cfg.localHttpPort);
    s.setValue(QStringLiteral("autoConnectOnLaunch"), cfg.autoConnectOnLaunch);
    s.setValue(QStringLiteral("reconnectOnNetworkChange"), cfg.reconnectOnNetworkChange);
    s.setValue(QStringLiteral("ipv6Enabled"), cfg.ipv6Enabled);
    s.setValue(QStringLiteral("bypassLan"), cfg.bypassLan);
    s.setValue(QStringLiteral("dnsPrimary"), cfg.dnsPrimary);
    s.setValue(QStringLiteral("dnsSecondary"), cfg.dnsSecondary);
    s.setValue(QStringLiteral("mtu"), cfg.validatedMtu());
    s.setValue(QStringLiteral("routingMode"), routingModeToKey(cfg.routingMode));
    s.setValue(QStringLiteral("enableSniffing"), cfg.enableSniffing);
    s.setValue(QStringLiteral("enableFakeDns"), cfg.enableFakeDns);
    s.setValue(QStringLiteral("logLevel"), logLevelToKey(cfg.logLevel));
    s.setValue(QStringLiteral("pingTestUrl"), cfg.pingTestUrl);
    s.setValue(QStringLiteral("singBoxBinaryPath"), cfg.singBoxBinaryPath);
    s.setValue(QStringLiteral("xrayBinaryPath"), cfg.xrayBinaryPath);
    s.setValue(QStringLiteral("closeToTray"), cfg.closeToTray);
    s.sync();
}

AppSettings SettingsStore::resetDefaults() const {
    AppSettings defaults;
    save(defaults);
    return defaults;
}

} // namespace VoidRay
