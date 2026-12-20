#include "core/Models.h"
#include "core/Constants.h"
#include "core/Formatters.h"

#include <algorithm>

namespace VoidRay {

QString engineToKey(VpnEngineType type) {
    return type == VpnEngineType::Xray ? QStringLiteral("xray") : QStringLiteral("sing-box");
}

VpnEngineType engineFromKey(const QString& key) {
    return key.trimmed().compare(QStringLiteral("xray"), Qt::CaseInsensitive) == 0
        ? VpnEngineType::Xray
        : VpnEngineType::SingBox;
}

QString protocolToKey(ProxyProtocol p) {
    switch (p) {
    case ProxyProtocol::Vless: return QStringLiteral("VLESS");
    case ProxyProtocol::Vmess: return QStringLiteral("VMESS");
    case ProxyProtocol::Trojan: return QStringLiteral("TROJAN");
    case ProxyProtocol::Shadowsocks: return QStringLiteral("SHADOWSOCKS");
    case ProxyProtocol::Hysteria2: return QStringLiteral("HYSTERIA2");
    case ProxyProtocol::Tuic: return QStringLiteral("TUIC");
    case ProxyProtocol::WireGuard: return QStringLiteral("WIREGUARD");
    case ProxyProtocol::Socks: return QStringLiteral("SOCKS");
    case ProxyProtocol::Http: return QStringLiteral("HTTP");
    case ProxyProtocol::RawSingBox: return QStringLiteral("RAW_SINGBOX");
    case ProxyProtocol::RawXray: return QStringLiteral("RAW_XRAY");
    case ProxyProtocol::Unknown: return QStringLiteral("UNKNOWN");
    }
    return QStringLiteral("UNKNOWN");
}

ProxyProtocol protocolFromKey(const QString& key) {
    const QString k = key.trimmed().toUpper();
    if (k == QStringLiteral("VLESS")) return ProxyProtocol::Vless;
    if (k == QStringLiteral("VMESS")) return ProxyProtocol::Vmess;
    if (k == QStringLiteral("TROJAN")) return ProxyProtocol::Trojan;
    if (k == QStringLiteral("SHADOWSOCKS") || k == QStringLiteral("SS")) return ProxyProtocol::Shadowsocks;
    if (k == QStringLiteral("HYSTERIA2") || k == QStringLiteral("HY2")) return ProxyProtocol::Hysteria2;
    if (k == QStringLiteral("TUIC")) return ProxyProtocol::Tuic;
    if (k == QStringLiteral("WIREGUARD") || k == QStringLiteral("WG")) return ProxyProtocol::WireGuard;
    if (k == QStringLiteral("SOCKS") || k == QStringLiteral("SOCKS5")) return ProxyProtocol::Socks;
    if (k == QStringLiteral("HTTP") || k == QStringLiteral("HTTPS")) return ProxyProtocol::Http;
    if (k == QStringLiteral("RAW_SINGBOX")) return ProxyProtocol::RawSingBox;
    if (k == QStringLiteral("RAW_XRAY")) return ProxyProtocol::RawXray;
    return ProxyProtocol::Unknown;
}

QString protocolDisplayName(ProxyProtocol p) {
    switch (p) {
    case ProxyProtocol::Vless: return QStringLiteral("VLESS");
    case ProxyProtocol::Vmess: return QStringLiteral("VMess");
    case ProxyProtocol::Trojan: return QStringLiteral("Trojan");
    case ProxyProtocol::Shadowsocks: return QStringLiteral("Shadowsocks");
    case ProxyProtocol::Hysteria2: return QStringLiteral("Hysteria2");
    case ProxyProtocol::Tuic: return QStringLiteral("TUIC");
    case ProxyProtocol::WireGuard: return QStringLiteral("WireGuard");
    case ProxyProtocol::Socks: return QStringLiteral("SOCKS5");
    case ProxyProtocol::Http: return QStringLiteral("HTTP");
    case ProxyProtocol::RawSingBox: return QStringLiteral("sing-box");
    case ProxyProtocol::RawXray: return QStringLiteral("Xray");
    case ProxyProtocol::Unknown: return QStringLiteral("Custom");
    }
    return QStringLiteral("Custom");
}

QString routingModeToKey(RoutingMode mode) {
    switch (mode) {
    case RoutingMode::Global: return QStringLiteral("GLOBAL");
    case RoutingMode::BypassLan: return QStringLiteral("BYPASS_LAN");
    case RoutingMode::BypassLanAndLocalDomains: return QStringLiteral("BYPASS_LAN_AND_LOCAL_DOMAINS");
    }
    return QStringLiteral("BYPASS_LAN");
}

RoutingMode routingModeFromKey(const QString& key) {
    const QString k = key.trimmed().toUpper();
    if (k == QStringLiteral("GLOBAL")) return RoutingMode::Global;
    if (k == QStringLiteral("BYPASS_LAN_AND_LOCAL_DOMAINS")) return RoutingMode::BypassLanAndLocalDomains;
    return RoutingMode::BypassLan;
}

QString logLevelToKey(LogLevelPreference level) {
    switch (level) {
    case LogLevelPreference::Error: return QStringLiteral("ERROR");
    case LogLevelPreference::Warn: return QStringLiteral("WARN");
    case LogLevelPreference::Info: return QStringLiteral("INFO");
    case LogLevelPreference::Debug: return QStringLiteral("DEBUG");
    }
    return QStringLiteral("INFO");
}

LogLevelPreference logLevelFromKey(const QString& key) {
    const QString k = key.trimmed().toUpper();
    if (k == QStringLiteral("ERROR")) return LogLevelPreference::Error;
    if (k == QStringLiteral("WARN")) return LogLevelPreference::Warn;
    if (k == QStringLiteral("DEBUG")) return LogLevelPreference::Debug;
    return LogLevelPreference::Info;
}

QString proxyModeToKey(ProxyMode mode) {
    switch (mode) {
    case ProxyMode::SystemProxy: return QStringLiteral("SYSTEM_PROXY");
    case ProxyMode::Tun: return QStringLiteral("TUN");
    case ProxyMode::LocalOnly: return QStringLiteral("LOCAL_ONLY");
    }
    return QStringLiteral("SYSTEM_PROXY");
}

ProxyMode proxyModeFromKey(const QString& key) {
    const QString k = key.trimmed().toUpper();
    if (k == QStringLiteral("TUN")) return ProxyMode::Tun;
    if (k == QStringLiteral("LOCAL_ONLY")) return ProxyMode::LocalOnly;
    return ProxyMode::SystemProxy;
}

TransportType transportFromString(const QString& raw) {
    const QString v = raw.trimmed().toLower();
    if (v == QStringLiteral("ws") || v == QStringLiteral("websocket")) return TransportType::Ws;
    if (v == QStringLiteral("grpc")) return TransportType::Grpc;
    if (v == QStringLiteral("httpupgrade")) return TransportType::HttpUpgrade;
    if (v == QStringLiteral("xhttp") || v == QStringLiteral("splithttp")) return TransportType::Xhttp;
    if (v == QStringLiteral("h2") || v == QStringLiteral("http")) return TransportType::H2;
    if (v == QStringLiteral("quic")) return TransportType::Quic;
    if (v == QStringLiteral("kcp") || v == QStringLiteral("mkcp")) return TransportType::Kcp;
    return TransportType::Tcp;
}

SecurityType securityFromString(const QString& raw) {
    const QString v = raw.trimmed().toLower();
    if (v == QStringLiteral("tls") || v == QStringLiteral("xtls")) return SecurityType::Tls;
    if (v == QStringLiteral("reality")) return SecurityType::Reality;
    return SecurityType::None;
}

int AppSettings::validatedMtu() const {
    return std::clamp(mtu, Constants::MinMtu, Constants::MaxMtu);
}

std::optional<qint64> Subscription::usedBytes() const {
    if (!uploadUsedBytes.has_value() && !downloadUsedBytes.has_value()) {
        return std::nullopt;
    }
    return uploadUsedBytes.value_or(0) + downloadUsedBytes.value_or(0);
}

std::optional<qint64> Subscription::remainingBytes() const {
    const auto used = usedBytes();
    if (!used.has_value() || !totalBytes.has_value()) {
        return std::nullopt;
    }
    return std::max<qint64>(0, *totalBytes - *used);
}

QVariantMap ServerProfile::toVariantMap(bool isPinging) const {
    QVariantMap m;
    m[QStringLiteral("id")] = id;
    m[QStringLiteral("name")] = name;
    m[QStringLiteral("protocol")] = protocolToKey(protocol);
    m[QStringLiteral("protocolDisplay")] = protocolDisplayName(protocol);
    m[QStringLiteral("serverAddress")] = serverAddress;
    m[QStringLiteral("serverPort")] = serverPort;
    m[QStringLiteral("engineType")] = engineToKey(engineType);
    m[QStringLiteral("subscriptionId")] = subscriptionId;
    m[QStringLiteral("hasLatency")] = latencyMs.has_value();
    m[QStringLiteral("latencyMs")] = latencyMs.value_or(-9999);
    m[QStringLiteral("latencyText")] = Formatters::formatLatency(latencyMs);
    m[QStringLiteral("isSelected")] = isSelected;
    m[QStringLiteral("isFavorite")] = isFavorite;
    m[QStringLiteral("isPinging")] = isPinging;
    m[QStringLiteral("countryCode")] = Formatters::detectCountryCode(name, serverAddress);
    m[QStringLiteral("transportSummary")] = Formatters::extractTransportSummary(*this);
    m[QStringLiteral("isNotice")] = Formatters::isInfoNoticeProfile(*this);
    return m;
}

QVariantMap Subscription::toVariantMap(bool isRefreshing, bool isSelectedFilter) const {
    QVariantMap m;
    m[QStringLiteral("id")] = id;
    m[QStringLiteral("name")] = name;
    m[QStringLiteral("url")] = url;
    m[QStringLiteral("autoUpdate")] = autoUpdate;
    m[QStringLiteral("profileCount")] = profileCount;
    m[QStringLiteral("countLabel")] = profileCount == 1
        ? QStringLiteral("1 config")
        : QStringLiteral("%1 configs").arg(profileCount);
    m[QStringLiteral("relativeTime")] = Formatters::formatRelativeTime(lastUpdatedAt);
    m[QStringLiteral("isRefreshing")] = isRefreshing;
    m[QStringLiteral("isSelectedFilter")] = isSelectedFilter;

    const auto used = usedBytes();
    const auto rem = remainingBytes();
    const bool hasQuota = used.has_value() && totalBytes.has_value() && *totalBytes > 0;
    m[QStringLiteral("hasQuota")] = hasQuota;
    if (hasQuota) {
        const double frac = std::clamp(static_cast<double>(*used) / static_cast<double>(*totalBytes), 0.0, 1.0);
        m[QStringLiteral("quotaFraction")] = frac;
        m[QStringLiteral("quotaUsedText")] = QStringLiteral("%1 / %2")
            .arg(Formatters::formatBytes(*used), Formatters::formatBytes(*totalBytes));
        QString rightMeta;
        if (rem.has_value()) {
            rightMeta = QStringLiteral("%1 left").arg(Formatters::formatBytes(*rem));
        }
        const QString exp = Formatters::formatExpiryDate(expireTimestamp);
        if (!exp.isEmpty()) {
            if (!rightMeta.isEmpty()) rightMeta += QStringLiteral(" • ");
            rightMeta += QStringLiteral("Exp ") + exp;
        }
        m[QStringLiteral("quotaMetaText")] = rightMeta;
    } else {
        m[QStringLiteral("quotaFraction")] = 0.0;
        m[QStringLiteral("quotaUsedText")] = QString();
        m[QStringLiteral("quotaMetaText")] = QString();
    }
    return m;
}

QVariantMap TrafficRecord::toVariantMap() const {
    QVariantMap m;
    m[QStringLiteral("id")] = id;
    m[QStringLiteral("profileName")] = profileName;
    m[QStringLiteral("engineKey")] = engineToKey(engineType);
    m[QStringLiteral("durationText")] = Formatters::formatCompactDuration(durationMs);
    m[QStringLiteral("totalBytesText")] = Formatters::formatBytes(totalBytes());
    m[QStringLiteral("downloadBytes")] = downloadBytes;
    m[QStringLiteral("uploadBytes")] = uploadBytes;
    m[QStringLiteral("durationMs")] = durationMs;
    m[QStringLiteral("endedAtMs")] = endedAtMs;
    return m;
}

} // namespace VoidRay
