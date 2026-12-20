#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariantMap>
#include <optional>

namespace VoidRay {

enum class VpnEngineType {
    SingBox,
    Xray
};

enum class ProxyProtocol {
    Vless,
    Vmess,
    Trojan,
    Shadowsocks,
    Hysteria2,
    Tuic,
    WireGuard,
    Socks,
    Http,
    RawSingBox,
    RawXray,
    Unknown
};

enum class ConnectionStateKind {
    Disconnected,
    Preparing,
    Connecting,
    Connected,
    Reconnecting,
    Disconnecting,
    Error
};

enum class RoutingMode {
    Global,
    BypassLan,
    BypassLanAndLocalDomains
};

enum class LogLevelPreference {
    Error,
    Warn,
    Info,
    Debug
};

enum class ProxyMode {
    SystemProxy,
    Tun,
    LocalOnly
};

enum class TransportType {
    Tcp,
    Ws,
    Grpc,
    HttpUpgrade,
    Xhttp,
    H2,
    Quic,
    Kcp
};

enum class SecurityType {
    None,
    Tls,
    Reality
};

struct ProxyOutbound {
    QString name;
    ProxyProtocol protocol = ProxyProtocol::Unknown;
    QString server;
    int port = 0;

    // Credentials
    QString uuid;
    QString password;
    QString username;
    QString encryption;
    int alterId = 0;
    QString flow;

    // Transport
    TransportType transport = TransportType::Tcp;
    QString host;
    QString path;
    QString serviceName;
    QString headerType;
    QString xhttpMode;

    // Security
    SecurityType security = SecurityType::None;
    QString sni;
    QString fingerprint;
    QStringList alpn;
    bool allowInsecure = false;
    QString realityPublicKey;
    QString realityShortId;
    QString realitySpiderX;

    // Hysteria2 / TUIC / WireGuard / SS plugin extras
    QString obfsType;
    QString obfsPassword;
    QString congestionControl;
    QString udpRelayMode;
    QString plugin;
    QString pluginOpts;
    QString wireguardPrivateKey;
    QString wireguardPublicKey;
    QString wireguardPresharedKey;
    QStringList wireguardLocalAddress;
    QList<int> wireguardReserved;
    QString originalUri;
};

struct ServerProfile {
    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString name;
    ProxyProtocol protocol = ProxyProtocol::Unknown;
    QString serverAddress;
    int serverPort = 0;
    VpnEngineType engineType = VpnEngineType::SingBox;
    QString rawUri;
    QString rawConfig;
    QString subscriptionId;
    std::optional<qint64> latencyMs;
    bool isSelected = false;
    bool isFavorite = false;
    qint64 createdAt = QDateTime::currentMSecsSinceEpoch();
    qint64 updatedAt = QDateTime::currentMSecsSinceEpoch();

    QVariantMap toVariantMap(bool isPinging = false) const;
};

struct Subscription {
    QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    QString name;
    QString url;
    bool autoUpdate = true;
    int updateIntervalHours = 24;
    std::optional<qint64> lastUpdatedAt;
    int profileCount = 0;
    std::optional<qint64> uploadUsedBytes;
    std::optional<qint64> downloadUsedBytes;
    std::optional<qint64> totalBytes;
    std::optional<qint64> expireTimestamp;
    qint64 createdAt = QDateTime::currentMSecsSinceEpoch();

    std::optional<qint64> usedBytes() const;
    std::optional<qint64> remainingBytes() const;
    QVariantMap toVariantMap(bool isRefreshing = false, bool isSelectedFilter = false) const;
};

struct TrafficRecord {
    qint64 id = 0;
    QString profileId;
    QString profileName;
    VpnEngineType engineType = VpnEngineType::SingBox;
    qint64 downloadBytes = 0;
    qint64 uploadBytes = 0;
    qint64 durationMs = 0;
    qint64 startedAtMs = 0;
    qint64 endedAtMs = 0;

    qint64 totalBytes() const { return downloadBytes + uploadBytes; }
    QVariantMap toVariantMap() const;
};

struct VpnStatistics {
    qint64 downloadBytes = 0;
    qint64 uploadBytes = 0;
    qint64 downloadSpeedBytesPerSec = 0;
    qint64 uploadSpeedBytesPerSec = 0;
    qint64 connectedDurationMs = 0;
};

struct AppSettings {
    VpnEngineType selectedEngine = VpnEngineType::SingBox;
    ProxyMode proxyMode = ProxyMode::SystemProxy;
    int localSocksPort = 2080;
    int localHttpPort = 2081;
    bool autoConnectOnLaunch = false;
    bool reconnectOnNetworkChange = true;
    bool ipv6Enabled = false;
    bool bypassLan = true;
    QString dnsPrimary = QStringLiteral("1.1.1.1");
    QString dnsSecondary = QStringLiteral("8.8.8.8");
    int mtu = 1500;
    RoutingMode routingMode = RoutingMode::BypassLan;
    bool enableSniffing = true;
    bool enableFakeDns = false;
    LogLevelPreference logLevel = LogLevelPreference::Info;
    QString pingTestUrl = QStringLiteral("https://www.gstatic.com/generate_204");
    QString singBoxBinaryPath;
    QString xrayBinaryPath;
    bool closeToTray = true;

    int validatedMtu() const;
};

// Enum string conversions
QString engineToKey(VpnEngineType type);
VpnEngineType engineFromKey(const QString& key);

QString protocolToKey(ProxyProtocol p);
ProxyProtocol protocolFromKey(const QString& key);
QString protocolDisplayName(ProxyProtocol p);

QString routingModeToKey(RoutingMode mode);
RoutingMode routingModeFromKey(const QString& key);

QString logLevelToKey(LogLevelPreference level);
LogLevelPreference logLevelFromKey(const QString& key);

QString proxyModeToKey(ProxyMode mode);
ProxyMode proxyModeFromKey(const QString& key);

TransportType transportFromString(const QString& raw);
SecurityType securityFromString(const QString& raw);

} // namespace VoidRay
