#pragma once

#include <QString>
#include <QStringList>

namespace VoidRay::Constants {

inline constexpr const char* AppName = "VoidRay";
inline constexpr const char* OrganizationName = "VoidRay";
inline constexpr const char* DatabaseFileName = "voidray.db";

inline constexpr int DefaultMtu = 1500;
inline constexpr int MinMtu = 1280;
inline constexpr int MaxMtu = 9000;

inline constexpr int DefaultSocksPort = 2080;
inline constexpr int DefaultHttpPort = 2081;
inline constexpr int DefaultSingBoxMixedPort = 2080;
inline constexpr int DefaultClashApiPort = 9090;
inline constexpr int DefaultXrayApiPort = 10085;

inline constexpr const char* SingBoxTunInterfaceName = "voidray0";
inline constexpr const char* SingBoxTunIpv4 = "172.19.0.1/30";
inline constexpr const char* SingBoxTunIpv6 = "fdfe:dcba:9876::1/126";

inline constexpr const char* XrayTunInterfaceName = "xray0";
inline constexpr int XrayTunFwMark = 255;
// Dedicated iproute2 table for Xray TUN policy routing (never use 255/254/253: local/main/default)
inline constexpr int XrayTunRouteTable = 205;

inline constexpr const char* DefaultDnsPrimary = "1.1.1.1";
inline constexpr const char* DefaultDnsSecondary = "8.8.8.8";
inline constexpr const char* DefaultPingUrl = "https://www.gstatic.com/generate_204";
inline constexpr int DefaultPingTimeoutMs = 5000;
inline constexpr int DefaultSubscriptionTimeoutMs = 15000;
inline constexpr int DefaultSubscriptionUpdateIntervalHours = 24;

inline constexpr int MaxLogEntries = 300;
inline constexpr int StatsPollIntervalMs = 1000;

inline QStringList privateIpv4Cidrs() {
    return {
        QStringLiteral("10.0.0.0/8"),
        QStringLiteral("100.64.0.0/10"),
        QStringLiteral("127.0.0.0/8"),
        QStringLiteral("169.254.0.0/16"),
        QStringLiteral("172.16.0.0/12"),
        QStringLiteral("192.168.0.0/16"),
        QStringLiteral("224.0.0.0/4"),
        QStringLiteral("255.255.255.255/32"),
    };
}

inline QStringList privateIpv6Cidrs() {
    return {
        QStringLiteral("::1/128"),
        QStringLiteral("fc00::/7"),
        QStringLiteral("fe80::/10"),
        QStringLiteral("ff00::/8"),
    };
}

} // namespace VoidRay::Constants
