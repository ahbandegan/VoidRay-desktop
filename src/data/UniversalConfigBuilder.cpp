#include "data/UniversalConfigBuilder.h"
#include "core/Constants.h"
#include "data/ShareLinkParser.h"

#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>
#include <QTextStream>

namespace VoidRay {

static QJsonArray toJsonArray(const QStringList& list) {
    QJsonArray arr;
    for (const auto& s : list) arr.append(s);
    return arr;
}

static QJsonArray toIntJsonArray(const QList<int>& list) {
    QJsonArray arr;
    for (int v : list) arr.append(v);
    return arr;
}

QString UniversalConfigBuilder::toSingBoxLogLevel(LogLevelPreference level) {
    switch (level) {
    case LogLevelPreference::Error: return QStringLiteral("error");
    case LogLevelPreference::Warn: return QStringLiteral("warn");
    case LogLevelPreference::Info: return QStringLiteral("info");
    case LogLevelPreference::Debug: return QStringLiteral("debug");
    }
    return QStringLiteral("info");
}

QString UniversalConfigBuilder::toXrayLogLevel(LogLevelPreference level) {
    switch (level) {
    case LogLevelPreference::Error: return QStringLiteral("error");
    case LogLevelPreference::Warn: return QStringLiteral("warning");
    case LogLevelPreference::Info: return QStringLiteral("info");
    case LogLevelPreference::Debug: return QStringLiteral("debug");
    }
    return QStringLiteral("info");
}

// =============================================================================
// sing-box Builder
// =============================================================================

ConfigBuildResult UniversalConfigBuilder::buildSingBoxJson(
    const ServerProfile& profile,
    const AppSettings& settings,
    int clashApiPort) {
    const QString raw = profile.rawConfig.trimmed();
    if (raw.startsWith(QLatin1Char('{'))) {
        return patchRawSingBoxJson(raw, settings, clashApiPort);
    }

    const QString uriSource = !profile.rawUri.trimmed().isEmpty() ? profile.rawUri : raw;
    const ParseResult parsed = ShareLinkParser::parse(uriSource);
    if (!parsed.ok) {
        return ConfigBuildResult::failure(parsed.error.isEmpty()
            ? QStringLiteral("Cannot build sing-box config from profile")
            : parsed.error);
    }

    const ProxyOutbound& o = parsed.outbound;
    const bool isWireGuard = o.protocol == ProxyProtocol::WireGuard;
    QJsonObject proxyNode;
    if (isWireGuard) {
        proxyNode = buildSingBoxWireGuardEndpoint(o, QStringLiteral("proxy"));
    } else {
        const auto built = buildSingBoxOutbound(o, QStringLiteral("proxy"));
        if (!built.has_value()) {
            return ConfigBuildResult::failure(
                QStringLiteral("Protocol %1 is not supported by sing-box builder").arg(protocolDisplayName(o.protocol)));
        }
        proxyNode = *built;
    }

    QJsonObject root;
    root.insert(QStringLiteral("log"), QJsonObject{
        {QStringLiteral("disabled"), false},
        {QStringLiteral("level"), toSingBoxLogLevel(settings.logLevel)},
        {QStringLiteral("timestamp"), true},
    });
    root.insert(QStringLiteral("dns"), buildSingBoxDns(settings));

    QJsonArray inbounds;
    inbounds.append(buildSingBoxMixedInbound(settings));
    if (settings.proxyMode == ProxyMode::Tun) {
        inbounds.append(buildSingBoxTunInbound(settings));
    }
    root.insert(QStringLiteral("inbounds"), inbounds);

    if (isWireGuard) {
        root.insert(QStringLiteral("endpoints"), QJsonArray{proxyNode});
    }

    QJsonArray outbounds;
    if (!isWireGuard) {
        outbounds.append(proxyNode);
    }
    outbounds.append(QJsonObject{
        {QStringLiteral("type"), QStringLiteral("direct")},
        {QStringLiteral("tag"), QStringLiteral("direct")},
    });
    root.insert(QStringLiteral("outbounds"), outbounds);
    root.insert(QStringLiteral("route"), buildSingBoxRoute(settings));

    if (clashApiPort > 0) {
        root.insert(QStringLiteral("experimental"), QJsonObject{
            {QStringLiteral("clash_api"), QJsonObject{
                {QStringLiteral("external_controller"), QStringLiteral("127.0.0.1:%1").arg(clashApiPort)},
            }},
        });
    }

    return ConfigBuildResult::success(
        QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)),
        clashApiPort,
        0);
}

ConfigBuildResult UniversalConfigBuilder::patchRawSingBoxJson(
    const QString& rawJson,
    const AppSettings& settings,
    int clashApiPort) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return ConfigBuildResult::failure(QStringLiteral("Invalid sing-box JSON: %1").arg(err.errorString()));
    }
    QJsonObject root = doc.object();

    QJsonArray existingInbounds = root.value(QStringLiteral("inbounds")).toArray();
    QJsonArray filteredInbounds;
    bool hasMixedOrSocks = false;
    bool hasTun = false;
    for (const auto& v : existingInbounds) {
        const QString t = v.toObject().value(QStringLiteral("type")).toString();
        if (t == QStringLiteral("tun")) {
            if (settings.proxyMode != ProxyMode::Tun) {
                continue;
            }
            hasTun = true;
        }
        if (t == QStringLiteral("mixed") || t == QStringLiteral("socks") || t == QStringLiteral("http")) {
            hasMixedOrSocks = true;
        }
        filteredInbounds.append(v);
    }
    if (!hasMixedOrSocks) {
        filteredInbounds.prepend(buildSingBoxMixedInbound(settings));
    }
    if (settings.proxyMode == ProxyMode::Tun && !hasTun) {
        filteredInbounds.append(buildSingBoxTunInbound(settings));
    }
    root.insert(QStringLiteral("inbounds"), filteredInbounds);

    QJsonObject route = root.value(QStringLiteral("route")).toObject();
    if (!route.contains(QStringLiteral("auto_detect_interface"))) {
        route.insert(QStringLiteral("auto_detect_interface"), true);
    }
    root.insert(QStringLiteral("route"), route);

    if (clashApiPort > 0) {
        QJsonObject experimental = root.value(QStringLiteral("experimental")).toObject();
        if (!experimental.contains(QStringLiteral("clash_api"))) {
            experimental.insert(QStringLiteral("clash_api"), QJsonObject{
                {QStringLiteral("external_controller"), QStringLiteral("127.0.0.1:%1").arg(clashApiPort)},
            });
            root.insert(QStringLiteral("experimental"), experimental);
        }
    }

    return ConfigBuildResult::success(
        QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)),
        clashApiPort,
        0);
}

QJsonObject UniversalConfigBuilder::buildSingBoxMixedInbound(const AppSettings& settings) {
    return QJsonObject{
        {QStringLiteral("type"), QStringLiteral("mixed")},
        {QStringLiteral("tag"), QStringLiteral("mixed-in")},
        {QStringLiteral("listen"), QStringLiteral("127.0.0.1")},
        {QStringLiteral("listen_port"), settings.localSocksPort},
    };
}

bool UniversalConfigBuilder::isIpLiteral(const QString& host) {
    QString h = host.trimmed();
    if (h.startsWith(QLatin1Char('[')) && h.endsWith(QLatin1Char(']'))) {
        h = h.mid(1, h.size() - 2);
    }
    return !QHostAddress(h).isNull();
}

QString UniversalConfigBuilder::detectBootstrapDnsIp(const AppSettings& settings) {
    const QString primaryDns = !settings.dnsPrimary.trimmed().isEmpty()
        ? settings.dnsPrimary.trimmed()
        : QString::fromLatin1(Constants::DefaultDnsPrimary);

#ifdef Q_OS_LINUX
    QFile resolv(QStringLiteral("/etc/resolv.conf"));
    if (resolv.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&resolv);
        while (!in.atEnd()) {
            const QString line = in.readLine().section(QLatin1Char('#'), 0, 0).trimmed();
            if (!line.startsWith(QStringLiteral("nameserver"))) continue;
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() < 2) continue;
            const QString candidate = parts.at(1).trimmed();
            const QHostAddress addr(candidate);
            if (addr.protocol() == QAbstractSocket::IPv4Protocol &&
                !addr.isNull() &&
                !addr.isLoopback() &&
                !candidate.startsWith(QStringLiteral("172.19.0."))) {
                return candidate;
            }
        }
    }
#endif

    const QString secondaryDns = !settings.dnsSecondary.trimmed().isEmpty()
        ? settings.dnsSecondary.trimmed()
        : QString::fromLatin1(Constants::DefaultDnsSecondary);
    if (QHostAddress(secondaryDns).protocol() == QAbstractSocket::IPv4Protocol && secondaryDns != primaryDns) {
        return secondaryDns;
    }
    return primaryDns == QStringLiteral("8.8.8.8")
        ? QStringLiteral("1.1.1.1")
        : QStringLiteral("8.8.8.8");
}

QJsonObject UniversalConfigBuilder::buildSingBoxTunInbound(const AppSettings& settings) {
    QJsonArray addresses;
    addresses.append(QString::fromLatin1(Constants::SingBoxTunIpv4));
    if (settings.ipv6Enabled) {
        addresses.append(QString::fromLatin1(Constants::SingBoxTunIpv6));
    }
    QJsonArray excluded{
        QStringLiteral("127.0.0.0/8"),
        QStringLiteral("169.254.0.0/16"),
        QStringLiteral("224.0.0.0/4"),
        QStringLiteral("255.255.255.255/32"),
    };
    if (settings.ipv6Enabled) {
        excluded.append(QStringLiteral("::1/128"));
        excluded.append(QStringLiteral("fe80::/10"));
        excluded.append(QStringLiteral("ff00::/8"));
    }
    QJsonObject tun{
        {QStringLiteral("type"), QStringLiteral("tun")},
        {QStringLiteral("tag"), QStringLiteral("tun-in")},
        {QStringLiteral("mtu"), settings.validatedMtu()},
        {QStringLiteral("stack"), QStringLiteral("gvisor")},
        {QStringLiteral("auto_route"), true},
        {QStringLiteral("strict_route"), false},
        {QStringLiteral("address"), addresses},
        {QStringLiteral("route_exclude_address"), excluded},
    };
#if !defined(Q_OS_MACOS)
    tun.insert(QStringLiteral("interface_name"), QString::fromLatin1(Constants::SingBoxTunInterfaceName));
#endif
    return tun;
}

QJsonObject UniversalConfigBuilder::buildSingBoxDns(const AppSettings& settings) {
    const QString primaryDns = !settings.dnsPrimary.trimmed().isEmpty()
        ? settings.dnsPrimary.trimmed()
        : QString::fromLatin1(Constants::DefaultDnsPrimary);

    QJsonArray servers;
    servers.append(QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("remote-dns")},
        {QStringLiteral("type"), QStringLiteral("tcp")},
        {QStringLiteral("server"), primaryDns},
        {QStringLiteral("detour"), QStringLiteral("proxy")},
    });
    if (settings.proxyMode == ProxyMode::Tun) {
        // Use direct UDP transport so sing-box binds via auto_detect_interface (prevents TUN DNS deadlock)
        servers.append(QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("local-dns")},
            {QStringLiteral("type"), QStringLiteral("udp")},
            {QStringLiteral("server"), detectBootstrapDnsIp(settings)},
        });
    } else {
        servers.append(QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("local-dns")},
            {QStringLiteral("type"), QStringLiteral("local")},
        });
    }
    QJsonArray rules;
    if (settings.routingMode == RoutingMode::BypassLanAndLocalDomains) {
        rules.append(QJsonObject{
            {QStringLiteral("domain_suffix"), QJsonArray{QStringLiteral(".local"), QStringLiteral(".lan"), QStringLiteral(".home.arpa")}},
            {QStringLiteral("server"), QStringLiteral("local-dns")},
        });
    }
    if (settings.enableFakeDns) {
        QJsonObject fakeip{
            {QStringLiteral("tag"), QStringLiteral("fakeip-dns")},
            {QStringLiteral("type"), QStringLiteral("fakeip")},
            {QStringLiteral("inet4_range"), QStringLiteral("198.18.0.0/15")},
        };
        if (settings.ipv6Enabled) {
            fakeip.insert(QStringLiteral("inet6_range"), QStringLiteral("fc00::/18"));
        }
        servers.append(fakeip);

        QJsonArray qtypes{QStringLiteral("A")};
        if (settings.ipv6Enabled) qtypes.append(QStringLiteral("AAAA"));
        rules.append(QJsonObject{
            {QStringLiteral("query_type"), qtypes},
            {QStringLiteral("server"), QStringLiteral("fakeip-dns")},
        });
    }

    return QJsonObject{
        {QStringLiteral("servers"), servers},
        {QStringLiteral("rules"), rules},
        {QStringLiteral("final"), QStringLiteral("remote-dns")},
        {QStringLiteral("strategy"), settings.ipv6Enabled ? QStringLiteral("prefer_ipv4") : QStringLiteral("ipv4_only")},
    };
}

QJsonObject UniversalConfigBuilder::buildSingBoxRoute(const AppSettings& settings) {
    QJsonArray rules;
    if (settings.enableSniffing) {
        rules.append(QJsonObject{{QStringLiteral("action"), QStringLiteral("sniff")}});
    }
    rules.append(QJsonObject{
        {QStringLiteral("protocol"), QStringLiteral("dns")},
        {QStringLiteral("action"), QStringLiteral("hijack-dns")},
    });
    if (settings.proxyMode == ProxyMode::Tun) {
        rules.append(QJsonObject{
            {QStringLiteral("port"), 53},
            {QStringLiteral("action"), QStringLiteral("hijack-dns")},
        });
    }
    if (settings.bypassLan || settings.routingMode != RoutingMode::Global) {
        rules.append(QJsonObject{
            {QStringLiteral("ip_is_private"), true},
            {QStringLiteral("outbound"), QStringLiteral("direct")},
        });
    }
    if (settings.routingMode == RoutingMode::BypassLanAndLocalDomains) {
        rules.append(QJsonObject{
            {QStringLiteral("domain_suffix"), QJsonArray{QStringLiteral(".local"), QStringLiteral(".lan"), QStringLiteral(".home.arpa")}},
            {QStringLiteral("outbound"), QStringLiteral("direct")},
        });
    }

    return QJsonObject{
        {QStringLiteral("default_domain_resolver"), QStringLiteral("local-dns")},
        {QStringLiteral("auto_detect_interface"), true},
        {QStringLiteral("final"), QStringLiteral("proxy")},
        {QStringLiteral("rules"), rules},
    };
}

std::optional<QJsonObject> UniversalConfigBuilder::buildSingBoxOutbound(const ProxyOutbound& o, const QString& tag) {
    switch (o.protocol) {
    case ProxyProtocol::Vless: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("vless")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("uuid"), o.uuid},
        };
        if (!o.flow.isEmpty()) obj.insert(QStringLiteral("flow"), o.flow);
        if (auto tls = buildSingBoxTls(o)) obj.insert(QStringLiteral("tls"), *tls);
        if (auto tr = buildSingBoxTransport(o)) obj.insert(QStringLiteral("transport"), *tr);
        return obj;
    }
    case ProxyProtocol::Vmess: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("vmess")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("uuid"), o.uuid},
            {QStringLiteral("security"), o.encryption.isEmpty() ? QStringLiteral("auto") : o.encryption},
            {QStringLiteral("alter_id"), o.alterId},
        };
        if (auto tls = buildSingBoxTls(o)) obj.insert(QStringLiteral("tls"), *tls);
        if (auto tr = buildSingBoxTransport(o)) obj.insert(QStringLiteral("transport"), *tr);
        return obj;
    }
    case ProxyProtocol::Trojan: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("trojan")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("password"), o.password},
        };
        if (auto tls = buildSingBoxTls(o)) obj.insert(QStringLiteral("tls"), *tls);
        if (auto tr = buildSingBoxTransport(o)) obj.insert(QStringLiteral("transport"), *tr);
        return obj;
    }
    case ProxyProtocol::Shadowsocks: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("shadowsocks")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("method"), o.encryption},
            {QStringLiteral("password"), o.password},
        };
        if (!o.plugin.isEmpty()) obj.insert(QStringLiteral("plugin"), o.plugin);
        if (!o.pluginOpts.isEmpty()) obj.insert(QStringLiteral("plugin_opts"), o.pluginOpts);
        return obj;
    }
    case ProxyProtocol::Hysteria2: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("hysteria2")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("password"), o.password},
        };
        if (!o.obfsType.isEmpty()) {
            QJsonObject obfs{{QStringLiteral("type"), o.obfsType}};
            if (!o.obfsPassword.isEmpty()) obfs.insert(QStringLiteral("password"), o.obfsPassword);
            obj.insert(QStringLiteral("obfs"), obfs);
        }
        QJsonObject tls{
            {QStringLiteral("enabled"), true},
            {QStringLiteral("server_name"), o.sni.isEmpty() ? o.server : o.sni},
        };
        if (o.allowInsecure) tls.insert(QStringLiteral("insecure"), true);
        if (!o.alpn.isEmpty()) tls.insert(QStringLiteral("alpn"), toJsonArray(o.alpn));
        obj.insert(QStringLiteral("tls"), tls);
        return obj;
    }
    case ProxyProtocol::Tuic: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("tuic")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("uuid"), o.uuid},
            {QStringLiteral("password"), o.password},
            {QStringLiteral("congestion_control"), o.congestionControl.isEmpty() ? QStringLiteral("bbr") : o.congestionControl},
            {QStringLiteral("udp_relay_mode"), o.udpRelayMode.isEmpty() ? QStringLiteral("native") : o.udpRelayMode},
        };
        QJsonObject tls{
            {QStringLiteral("enabled"), true},
            {QStringLiteral("server_name"), o.sni.isEmpty() ? o.server : o.sni},
        };
        if (o.allowInsecure) tls.insert(QStringLiteral("insecure"), true);
        if (!o.alpn.isEmpty()) tls.insert(QStringLiteral("alpn"), toJsonArray(o.alpn));
        obj.insert(QStringLiteral("tls"), tls);
        return obj;
    }
    case ProxyProtocol::Socks: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("socks")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
            {QStringLiteral("version"), QStringLiteral("5")},
        };
        if (!o.username.isEmpty()) obj.insert(QStringLiteral("username"), o.username);
        if (!o.password.isEmpty()) obj.insert(QStringLiteral("password"), o.password);
        return obj;
    }
    case ProxyProtocol::Http: {
        QJsonObject obj{
            {QStringLiteral("type"), QStringLiteral("http")},
            {QStringLiteral("tag"), tag},
            {QStringLiteral("server"), o.server},
            {QStringLiteral("server_port"), o.port},
        };
        if (!o.username.isEmpty()) obj.insert(QStringLiteral("username"), o.username);
        if (!o.password.isEmpty()) obj.insert(QStringLiteral("password"), o.password);
        if (auto tls = buildSingBoxTls(o)) obj.insert(QStringLiteral("tls"), *tls);
        return obj;
    }
    default:
        return std::nullopt;
    }
}

QJsonObject UniversalConfigBuilder::buildSingBoxWireGuardEndpoint(const ProxyOutbound& o, const QString& tag) {
    const QStringList addrs = o.wireguardLocalAddress.isEmpty()
        ? QStringList{QStringLiteral("172.16.0.2/32")}
        : o.wireguardLocalAddress;
    QJsonObject peer{
        {QStringLiteral("address"), o.server},
        {QStringLiteral("port"), o.port},
        {QStringLiteral("public_key"), o.wireguardPublicKey},
        {QStringLiteral("allowed_ips"), QJsonArray{QStringLiteral("0.0.0.0/0"), QStringLiteral("::/0")}},
    };
    if (!o.wireguardPresharedKey.isEmpty()) {
        peer.insert(QStringLiteral("pre_shared_key"), o.wireguardPresharedKey);
    }
    if (!o.wireguardReserved.isEmpty()) {
        peer.insert(QStringLiteral("reserved"), toIntJsonArray(o.wireguardReserved));
    }
    return QJsonObject{
        {QStringLiteral("type"), QStringLiteral("wireguard")},
        {QStringLiteral("tag"), tag},
        {QStringLiteral("address"), toJsonArray(addrs)},
        {QStringLiteral("private_key"), o.wireguardPrivateKey},
        {QStringLiteral("peers"), QJsonArray{peer}},
    };
}

std::optional<QJsonObject> UniversalConfigBuilder::buildSingBoxTls(const ProxyOutbound& o) {
    if (o.security == SecurityType::None) return std::nullopt;
    QJsonObject tls{
        {QStringLiteral("enabled"), true},
        {QStringLiteral("server_name"), !o.sni.isEmpty() ? o.sni : (!o.host.isEmpty() ? o.host : o.server)},
    };
    if (o.allowInsecure) tls.insert(QStringLiteral("insecure"), true);
    if (!o.alpn.isEmpty()) tls.insert(QStringLiteral("alpn"), toJsonArray(o.alpn));

    const QString fp = !o.fingerprint.isEmpty()
        ? o.fingerprint
        : (o.security == SecurityType::Reality ? QStringLiteral("chrome") : QString());
    if (!fp.isEmpty()) {
        tls.insert(QStringLiteral("utls"), QJsonObject{
            {QStringLiteral("enabled"), true},
            {QStringLiteral("fingerprint"), fp},
        });
    }
    if (o.security == SecurityType::Reality) {
        QJsonObject reality{
            {QStringLiteral("enabled"), true},
            {QStringLiteral("public_key"), o.realityPublicKey},
        };
        if (!o.realityShortId.isEmpty()) reality.insert(QStringLiteral("short_id"), o.realityShortId);
        tls.insert(QStringLiteral("reality"), reality);
    }
    return tls;
}

std::optional<QJsonObject> UniversalConfigBuilder::buildSingBoxTransport(const ProxyOutbound& o) {
    switch (o.transport) {
    case TransportType::Ws: {
        QJsonObject tr{
            {QStringLiteral("type"), QStringLiteral("ws")},
            {QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path},
        };
        if (!o.host.isEmpty()) {
            tr.insert(QStringLiteral("headers"), QJsonObject{{QStringLiteral("Host"), o.host}});
        }
        return tr;
    }
    case TransportType::Grpc: {
        QString svc = o.serviceName;
        if (svc.isEmpty()) {
            svc = o.path;
            while (svc.startsWith(QLatin1Char('/'))) svc.remove(0, 1);
        }
        return QJsonObject{
            {QStringLiteral("type"), QStringLiteral("grpc")},
            {QStringLiteral("service_name"), svc},
        };
    }
    case TransportType::HttpUpgrade: {
        QJsonObject tr{
            {QStringLiteral("type"), QStringLiteral("httpupgrade")},
            {QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path},
        };
        if (!o.host.isEmpty()) tr.insert(QStringLiteral("host"), o.host);
        return tr;
    }
    case TransportType::H2: {
        QJsonObject tr{
            {QStringLiteral("type"), QStringLiteral("http")},
            {QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path},
        };
        if (!o.host.isEmpty()) tr.insert(QStringLiteral("host"), QJsonArray{o.host});
        return tr;
    }
    case TransportType::Tcp: {
        if (o.headerType.compare(QStringLiteral("http"), Qt::CaseInsensitive) == 0) {
            QJsonObject tr{
                {QStringLiteral("type"), QStringLiteral("http")},
                {QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path},
            };
            if (!o.host.isEmpty()) {
                QJsonArray hosts;
                for (const auto& h : o.host.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                    hosts.append(h.trimmed());
                }
                tr.insert(QStringLiteral("host"), hosts);
            }
            return tr;
        }
        return std::nullopt;
    }
    case TransportType::Quic:
        return QJsonObject{{QStringLiteral("type"), QStringLiteral("quic")}};
    default:
        return std::nullopt;
    }
}

// =============================================================================
// Xray-core Builder
// =============================================================================

ConfigBuildResult UniversalConfigBuilder::buildXrayJson(
    const ServerProfile& profile,
    const AppSettings& settings,
    int xrayApiPort) {
    const QString raw = profile.rawConfig.trimmed();
    if (raw.startsWith(QLatin1Char('{'))) {
        return patchRawXrayJson(raw, settings, xrayApiPort);
    }

    const QString uriSource = !profile.rawUri.trimmed().isEmpty() ? profile.rawUri : raw;
    const ParseResult parsed = ShareLinkParser::parse(uriSource);
    if (!parsed.ok) {
        return ConfigBuildResult::failure(parsed.error.isEmpty()
            ? QStringLiteral("Cannot build Xray config from profile")
            : parsed.error);
    }

    const auto proxyOutbound = buildXrayOutbound(parsed.outbound);
    if (!proxyOutbound.has_value()) {
        return ConfigBuildResult::failure(
            QStringLiteral("Protocol %1 is not supported by Xray-core; switch engine to sing-box for Hysteria2/TUIC.")
                .arg(protocolDisplayName(parsed.outbound.protocol)));
    }

    QJsonObject root;
    root.insert(QStringLiteral("log"), QJsonObject{
        {QStringLiteral("loglevel"), toXrayLogLevel(settings.logLevel)},
    });
    root.insert(QStringLiteral("stats"), QJsonObject{});
    root.insert(QStringLiteral("policy"), QJsonObject{
        {QStringLiteral("levels"), QJsonObject{
            {QStringLiteral("0"), QJsonObject{
                {QStringLiteral("statsUserUplink"), true},
                {QStringLiteral("statsUserDownlink"), true},
            }},
        }},
        {QStringLiteral("system"), QJsonObject{
            {QStringLiteral("statsInboundUplink"), true},
            {QStringLiteral("statsInboundDownlink"), true},
            {QStringLiteral("statsOutboundUplink"), true},
            {QStringLiteral("statsOutboundDownlink"), true},
        }},
    });
    const QString proxyServerHost = parsed.outbound.server.trimmed();
    const QString bootstrapDnsIp = settings.proxyMode == ProxyMode::Tun
        ? detectBootstrapDnsIp(settings)
        : QString();
    root.insert(QStringLiteral("dns"), buildXrayDns(settings, proxyServerHost, bootstrapDnsIp));

    QJsonArray inbounds;
    inbounds.append(buildXraySocksInbound(settings));
    inbounds.append(buildXrayHttpInbound(settings));
    if (settings.proxyMode == ProxyMode::Tun) {
        inbounds.append(buildXrayTunInbound(settings));
    }

    const bool hasApi = xrayApiPort > 0;
    if (hasApi) {
        root.insert(QStringLiteral("api"), QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("api")},
            {QStringLiteral("services"), QJsonArray{QStringLiteral("StatsService")}},
        });
        inbounds.append(QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("api-in")},
            {QStringLiteral("listen"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("port"), xrayApiPort},
            {QStringLiteral("protocol"), QStringLiteral("dokodemo-door")},
            {QStringLiteral("settings"), QJsonObject{
                {QStringLiteral("address"), QStringLiteral("127.0.0.1")},
            }},
        });
    }
    root.insert(QStringLiteral("inbounds"), inbounds);

    auto attachTunMark = [&](QJsonObject outbound) -> QJsonObject {
        if (settings.proxyMode != ProxyMode::Tun) return outbound;
        const QString proto = outbound.value(QStringLiteral("protocol")).toString();
        if (proto == QStringLiteral("blackhole")) return outbound;
        QJsonObject stream = outbound.value(QStringLiteral("streamSettings")).toObject();
        QJsonObject sockopt = stream.value(QStringLiteral("sockopt")).toObject();
        sockopt.insert(QStringLiteral("mark"), Constants::XrayTunFwMark);
        stream.insert(QStringLiteral("sockopt"), sockopt);
        outbound.insert(QStringLiteral("streamSettings"), stream);
        return outbound;
    };

    QJsonArray outbounds;
    outbounds.append(attachTunMark(*proxyOutbound));
    outbounds.append(attachTunMark(QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("direct")},
        {QStringLiteral("protocol"), QStringLiteral("freedom")},
        {QStringLiteral("settings"), QJsonObject{}},
        {QStringLiteral("streamSettings"), QJsonObject{
            {QStringLiteral("sockopt"), QJsonObject{{QStringLiteral("domainStrategy"), QStringLiteral("UseIP")}}},
        }},
    }));
    if (settings.proxyMode == ProxyMode::Tun) {
        outbounds.append(QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("dns-out")},
            {QStringLiteral("protocol"), QStringLiteral("dns")},
        });
    }
    outbounds.append(QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("block")},
        {QStringLiteral("protocol"), QStringLiteral("blackhole")},
        {QStringLiteral("settings"), QJsonObject{
            {QStringLiteral("response"), QJsonObject{{QStringLiteral("type"), QStringLiteral("http")}}},
        }},
    });
    root.insert(QStringLiteral("outbounds"), outbounds);
    root.insert(QStringLiteral("routing"), buildXrayRouting(settings, hasApi, bootstrapDnsIp));

    return ConfigBuildResult::success(
        QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)),
        0,
        xrayApiPort);
}

ConfigBuildResult UniversalConfigBuilder::patchRawXrayJson(
    const QString& rawJson,
    const AppSettings& settings,
    int xrayApiPort) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(rawJson.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        return ConfigBuildResult::failure(QStringLiteral("Invalid Xray JSON: %1").arg(err.errorString()));
    }
    QJsonObject root = doc.object();
    QJsonArray inbounds = root.value(QStringLiteral("inbounds")).toArray();
    QJsonArray filteredInbounds;
    bool hasSocks = false;
    bool hasHttp = false;
    bool hasTun = false;
    for (const auto& v : inbounds) {
        const QString proto = v.toObject().value(QStringLiteral("protocol")).toString();
        if (proto == QStringLiteral("tun")) {
            if (settings.proxyMode != ProxyMode::Tun) continue;
            hasTun = true;
        }
        if (proto == QStringLiteral("socks")) hasSocks = true;
        if (proto == QStringLiteral("http")) hasHttp = true;
        filteredInbounds.append(v);
    }
    if (!hasSocks) filteredInbounds.prepend(buildXraySocksInbound(settings));
    if (!hasHttp) filteredInbounds.append(buildXrayHttpInbound(settings));
    if (settings.proxyMode == ProxyMode::Tun && !hasTun) {
        filteredInbounds.append(buildXrayTunInbound(settings));
    }
    root.insert(QStringLiteral("inbounds"), filteredInbounds);

    if (settings.proxyMode == ProxyMode::Tun && root.contains(QStringLiteral("outbounds"))) {
        QJsonArray patchedOutbounds;
        for (const auto& v : root.value(QStringLiteral("outbounds")).toArray()) {
            QJsonObject ob = v.toObject();
            if (ob.value(QStringLiteral("protocol")).toString() != QStringLiteral("blackhole")) {
                QJsonObject stream = ob.value(QStringLiteral("streamSettings")).toObject();
                QJsonObject sockopt = stream.value(QStringLiteral("sockopt")).toObject();
                sockopt.insert(QStringLiteral("mark"), Constants::XrayTunFwMark);
                stream.insert(QStringLiteral("sockopt"), sockopt);
                ob.insert(QStringLiteral("streamSettings"), stream);
            }
            patchedOutbounds.append(ob);
        }
        root.insert(QStringLiteral("outbounds"), patchedOutbounds);
    }

    if (!root.contains(QStringLiteral("stats"))) {
        root.insert(QStringLiteral("stats"), QJsonObject{});
    }

    return ConfigBuildResult::success(
        QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented)),
        0,
        xrayApiPort);
}

QJsonObject UniversalConfigBuilder::buildXraySocksInbound(const AppSettings& settings) {
    QJsonArray destOverride{QStringLiteral("http"), QStringLiteral("tls"), QStringLiteral("quic")};
    if (settings.enableFakeDns) destOverride.append(QStringLiteral("fakedns"));
    return QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("socks-in")},
        {QStringLiteral("listen"), QStringLiteral("127.0.0.1")},
        {QStringLiteral("port"), settings.localSocksPort},
        {QStringLiteral("protocol"), QStringLiteral("socks")},
        {QStringLiteral("settings"), QJsonObject{
            {QStringLiteral("auth"), QStringLiteral("noauth")},
            {QStringLiteral("udp"), true},
        }},
        {QStringLiteral("sniffing"), QJsonObject{
            {QStringLiteral("enabled"), settings.enableSniffing},
            {QStringLiteral("destOverride"), destOverride},
            {QStringLiteral("routeOnly"), false},
        }},
    };
}

QJsonObject UniversalConfigBuilder::buildXrayHttpInbound(const AppSettings& settings) {
    QJsonArray destOverride{QStringLiteral("http"), QStringLiteral("tls"), QStringLiteral("quic")};
    return QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("http-in")},
        {QStringLiteral("listen"), QStringLiteral("127.0.0.1")},
        {QStringLiteral("port"), settings.localHttpPort},
        {QStringLiteral("protocol"), QStringLiteral("http")},
        {QStringLiteral("settings"), QJsonObject{}},
        {QStringLiteral("sniffing"), QJsonObject{
            {QStringLiteral("enabled"), settings.enableSniffing},
            {QStringLiteral("destOverride"), destOverride},
            {QStringLiteral("routeOnly"), false},
        }},
    };
}

QJsonObject UniversalConfigBuilder::buildXrayTunInbound(const AppSettings& settings) {
    return QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("tun-in")},
        {QStringLiteral("port"), 0},
        {QStringLiteral("protocol"), QStringLiteral("tun")},
        {QStringLiteral("settings"), QJsonObject{
            {QStringLiteral("name"), QString::fromLatin1(Constants::XrayTunInterfaceName)},
            {QStringLiteral("mtu"), settings.validatedMtu()},
            {QStringLiteral("userLevel"), 0},
        }},
        {QStringLiteral("sniffing"), QJsonObject{
            {QStringLiteral("enabled"), settings.enableSniffing},
            {QStringLiteral("destOverride"), QJsonArray{QStringLiteral("http"), QStringLiteral("tls"), QStringLiteral("quic")}},
        }},
    };
}

QJsonObject UniversalConfigBuilder::buildXrayDns(
    const AppSettings& settings,
    const QString& proxyServerHost,
    const QString& bootstrapDnsIp) {
    const QString primary = !settings.dnsPrimary.trimmed().isEmpty()
        ? settings.dnsPrimary.trimmed()
        : QString::fromLatin1(Constants::DefaultDnsPrimary);
    const QString secondary = !settings.dnsSecondary.trimmed().isEmpty()
        ? settings.dnsSecondary.trimmed()
        : QString::fromLatin1(Constants::DefaultDnsSecondary);

    QJsonArray servers;
    if (settings.proxyMode == ProxyMode::Tun) {
        if (!proxyServerHost.isEmpty() && !isIpLiteral(proxyServerHost) && !bootstrapDnsIp.isEmpty()) {
            servers.append(QJsonObject{
                {QStringLiteral("address"), bootstrapDnsIp},
                {QStringLiteral("domains"), QJsonArray{QStringLiteral("full:%1").arg(proxyServerHost)}},
                {QStringLiteral("skipFallback"), true},
            });
        }
        auto toTcpDns = [](const QString& addr) -> QString {
            if (addr.contains(QStringLiteral("://"))) return addr;
            return QStringLiteral("tcp://%1").arg(addr);
        };
        servers.append(toTcpDns(primary));
        if (secondary != primary && secondary != bootstrapDnsIp) {
            servers.append(toTcpDns(secondary));
        }
    } else {
        servers.append(primary);
        if (secondary != primary) servers.append(secondary);
        servers.append(QStringLiteral("localhost"));
    }

    return QJsonObject{
        {QStringLiteral("tag"), QStringLiteral("dns-internal")},
        {QStringLiteral("servers"), servers},
        {QStringLiteral("queryStrategy"), settings.ipv6Enabled ? QStringLiteral("UseIP") : QStringLiteral("UseIPv4")},
    };
}

QJsonObject UniversalConfigBuilder::buildXrayRouting(
    const AppSettings& settings,
    bool hasApi,
    const QString& bootstrapDnsIp) {
    QJsonArray rules;
    if (hasApi) {
        rules.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("field")},
            {QStringLiteral("inboundTag"), QJsonArray{QStringLiteral("api-in")}},
            {QStringLiteral("outboundTag"), QStringLiteral("api")},
        });
    }
    if (settings.proxyMode == ProxyMode::Tun) {
        rules.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("field")},
            {QStringLiteral("inboundTag"), QJsonArray{QStringLiteral("tun-in")}},
            {QStringLiteral("port"), 53},
            {QStringLiteral("outboundTag"), QStringLiteral("dns-out")},
        });
        if (!bootstrapDnsIp.isEmpty()) {
            rules.append(QJsonObject{
                {QStringLiteral("type"), QStringLiteral("field")},
                {QStringLiteral("inboundTag"), QJsonArray{QStringLiteral("dns-internal")}},
                {QStringLiteral("ip"), QJsonArray{bootstrapDnsIp}},
                {QStringLiteral("outboundTag"), QStringLiteral("direct")},
            });
        }
        rules.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("field")},
            {QStringLiteral("inboundTag"), QJsonArray{QStringLiteral("dns-internal")}},
            {QStringLiteral("outboundTag"), QStringLiteral("proxy")},
        });
    }
    if (settings.bypassLan || settings.routingMode != RoutingMode::Global) {
        QJsonArray ips = toJsonArray(Constants::privateIpv4Cidrs());
        if (settings.ipv6Enabled) {
            for (const auto& ip6 : Constants::privateIpv6Cidrs()) ips.append(ip6);
        }
        rules.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("field")},
            {QStringLiteral("ip"), ips},
            {QStringLiteral("outboundTag"), QStringLiteral("direct")},
        });
    }
    if (settings.routingMode == RoutingMode::BypassLanAndLocalDomains) {
        rules.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("field")},
            {QStringLiteral("domain"), QJsonArray{QStringLiteral("domain:local"), QStringLiteral("domain:lan")}},
            {QStringLiteral("outboundTag"), QStringLiteral("direct")},
        });
    }
    rules.append(QJsonObject{
        {QStringLiteral("type"), QStringLiteral("field")},
        {QStringLiteral("network"), QStringLiteral("tcp,udp")},
        {QStringLiteral("outboundTag"), QStringLiteral("proxy")},
    });
    return QJsonObject{
        {QStringLiteral("domainStrategy"), QStringLiteral("IPIfNonMatch")},
        {QStringLiteral("rules"), rules},
    };
}

std::optional<QJsonObject> UniversalConfigBuilder::buildXrayOutbound(const ProxyOutbound& o) {
    switch (o.protocol) {
    case ProxyProtocol::Vless: {
        QJsonObject user{
            {QStringLiteral("id"), o.uuid},
            {QStringLiteral("encryption"), o.encryption.isEmpty() ? QStringLiteral("none") : o.encryption},
        };
        if (!o.flow.isEmpty()) user.insert(QStringLiteral("flow"), o.flow);
        return QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("protocol"), QStringLiteral("vless")},
            {QStringLiteral("settings"), QJsonObject{
                {QStringLiteral("vnext"), QJsonArray{QJsonObject{
                    {QStringLiteral("address"), o.server},
                    {QStringLiteral("port"), o.port},
                    {QStringLiteral("users"), QJsonArray{user}},
                }}},
            }},
            {QStringLiteral("streamSettings"), buildXrayStreamSettings(o)},
        };
    }
    case ProxyProtocol::Vmess: {
        return QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("protocol"), QStringLiteral("vmess")},
            {QStringLiteral("settings"), QJsonObject{
                {QStringLiteral("vnext"), QJsonArray{QJsonObject{
                    {QStringLiteral("address"), o.server},
                    {QStringLiteral("port"), o.port},
                    {QStringLiteral("users"), QJsonArray{QJsonObject{
                        {QStringLiteral("id"), o.uuid},
                        {QStringLiteral("alterId"), o.alterId},
                        {QStringLiteral("security"), o.encryption.isEmpty() ? QStringLiteral("auto") : o.encryption},
                    }}},
                }}},
            }},
            {QStringLiteral("streamSettings"), buildXrayStreamSettings(o)},
        };
    }
    case ProxyProtocol::Trojan: {
        return QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("protocol"), QStringLiteral("trojan")},
            {QStringLiteral("settings"), QJsonObject{
                {QStringLiteral("servers"), QJsonArray{QJsonObject{
                    {QStringLiteral("address"), o.server},
                    {QStringLiteral("port"), o.port},
                    {QStringLiteral("password"), o.password},
                }}},
            }},
            {QStringLiteral("streamSettings"), buildXrayStreamSettings(o)},
        };
    }
    case ProxyProtocol::Shadowsocks: {
        return QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("protocol"), QStringLiteral("shadowsocks")},
            {QStringLiteral("settings"), QJsonObject{
                {QStringLiteral("servers"), QJsonArray{QJsonObject{
                    {QStringLiteral("address"), o.server},
                    {QStringLiteral("port"), o.port},
                    {QStringLiteral("method"), o.encryption},
                    {QStringLiteral("password"), o.password},
                }}},
            }},
        };
    }
    case ProxyProtocol::Socks:
    case ProxyProtocol::Http: {
        QJsonObject srv{
            {QStringLiteral("address"), o.server},
            {QStringLiteral("port"), o.port},
        };
        if (!o.username.isEmpty()) {
            srv.insert(QStringLiteral("users"), QJsonArray{QJsonObject{
                {QStringLiteral("user"), o.username},
                {QStringLiteral("pass"), o.password},
            }});
        }
        return QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("protocol"), o.protocol == ProxyProtocol::Socks ? QStringLiteral("socks") : QStringLiteral("http")},
            {QStringLiteral("settings"), QJsonObject{
                {QStringLiteral("servers"), QJsonArray{srv}},
            }},
        };
    }
    case ProxyProtocol::WireGuard: {
        const QStringList addrs = o.wireguardLocalAddress.isEmpty()
            ? QStringList{QStringLiteral("172.16.0.2/32")}
            : o.wireguardLocalAddress;
        QJsonObject peer{
            {QStringLiteral("publicKey"), o.wireguardPublicKey},
            {QStringLiteral("endpoint"), QStringLiteral("%1:%2").arg(o.server).arg(o.port)},
            {QStringLiteral("allowedIPs"), QJsonArray{QStringLiteral("0.0.0.0/0"), QStringLiteral("::/0")}},
        };
        if (!o.wireguardPresharedKey.isEmpty()) {
            peer.insert(QStringLiteral("preSharedKey"), o.wireguardPresharedKey);
        }
        QJsonObject settings{
            {QStringLiteral("secretKey"), o.wireguardPrivateKey},
            {QStringLiteral("address"), toJsonArray(addrs)},
            {QStringLiteral("peers"), QJsonArray{peer}},
        };
        if (!o.wireguardReserved.isEmpty()) {
            settings.insert(QStringLiteral("reserved"), toIntJsonArray(o.wireguardReserved));
        }
        return QJsonObject{
            {QStringLiteral("tag"), QStringLiteral("proxy")},
            {QStringLiteral("protocol"), QStringLiteral("wireguard")},
            {QStringLiteral("settings"), settings},
        };
    }
    default:
        return std::nullopt;
    }
}

QJsonObject UniversalConfigBuilder::buildXrayStreamSettings(const ProxyOutbound& o) {
    QString network = QStringLiteral("raw");
    switch (o.transport) {
    case TransportType::Tcp: network = QStringLiteral("raw"); break;
    case TransportType::Ws: network = QStringLiteral("ws"); break;
    case TransportType::Grpc: network = QStringLiteral("grpc"); break;
    case TransportType::HttpUpgrade: network = QStringLiteral("httpupgrade"); break;
    case TransportType::Xhttp:
    case TransportType::H2: network = QStringLiteral("xhttp"); break;
    case TransportType::Quic: network = QStringLiteral("quic"); break;
    case TransportType::Kcp: network = QStringLiteral("kcp"); break;
    }

    QString secStr = QStringLiteral("none");
    if (o.security == SecurityType::Tls) secStr = QStringLiteral("tls");
    else if (o.security == SecurityType::Reality) secStr = QStringLiteral("reality");

    QJsonObject stream{
        {QStringLiteral("network"), network},
        {QStringLiteral("security"), secStr},
    };

    if (o.security == SecurityType::Tls) {
        QJsonObject tls{
            {QStringLiteral("serverName"), !o.sni.isEmpty() ? o.sni : (!o.host.isEmpty() ? o.host : o.server)},
            {QStringLiteral("allowInsecure"), o.allowInsecure},
        };
        if (!o.fingerprint.isEmpty()) tls.insert(QStringLiteral("fingerprint"), o.fingerprint);
        if (!o.alpn.isEmpty()) tls.insert(QStringLiteral("alpn"), toJsonArray(o.alpn));
        stream.insert(QStringLiteral("tlsSettings"), tls);
    } else if (o.security == SecurityType::Reality) {
        QJsonObject reality{
            {QStringLiteral("serverName"), !o.sni.isEmpty() ? o.sni : o.server},
            {QStringLiteral("fingerprint"), o.fingerprint.isEmpty() ? QStringLiteral("chrome") : o.fingerprint},
            {QStringLiteral("publicKey"), o.realityPublicKey},
            {QStringLiteral("shortId"), o.realityShortId},
        };
        if (!o.realitySpiderX.isEmpty()) reality.insert(QStringLiteral("spiderX"), o.realitySpiderX);
        stream.insert(QStringLiteral("realitySettings"), reality);
    }

    if (o.transport == TransportType::Tcp && o.headerType.compare(QStringLiteral("http"), Qt::CaseInsensitive) == 0) {
        QJsonObject req{
            {QStringLiteral("version"), QStringLiteral("1.1")},
            {QStringLiteral("method"), QStringLiteral("GET")},
            {QStringLiteral("path"), QJsonArray{o.path.isEmpty() ? QStringLiteral("/") : o.path}},
        };
        if (!o.host.isEmpty()) {
            QJsonArray hosts;
            for (const auto& h : o.host.split(QLatin1Char(','), Qt::SkipEmptyParts)) hosts.append(h.trimmed());
            req.insert(QStringLiteral("headers"), QJsonObject{{QStringLiteral("Host"), hosts}});
        }
        stream.insert(QStringLiteral("rawSettings"), QJsonObject{
            {QStringLiteral("header"), QJsonObject{
                {QStringLiteral("type"), QStringLiteral("http")},
                {QStringLiteral("request"), req},
            }},
        });
    } else if (o.transport == TransportType::Ws) {
        QJsonObject ws{{QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path}};
        if (!o.host.isEmpty()) {
            ws.insert(QStringLiteral("host"), o.host);
            ws.insert(QStringLiteral("headers"), QJsonObject{{QStringLiteral("Host"), o.host}});
        }
        stream.insert(QStringLiteral("wsSettings"), ws);
    } else if (o.transport == TransportType::Grpc) {
        QString svc = o.serviceName;
        if (svc.isEmpty()) {
            svc = o.path;
            while (svc.startsWith(QLatin1Char('/'))) svc.remove(0, 1);
        }
        stream.insert(QStringLiteral("grpcSettings"), QJsonObject{{QStringLiteral("serviceName"), svc}});
    } else if (o.transport == TransportType::HttpUpgrade) {
        QJsonObject hu{{QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path}};
        if (!o.host.isEmpty()) hu.insert(QStringLiteral("host"), o.host);
        stream.insert(QStringLiteral("httpupgradeSettings"), hu);
    } else if (o.transport == TransportType::Xhttp || o.transport == TransportType::H2) {
        QJsonObject xh{
            {QStringLiteral("path"), o.path.isEmpty() ? QStringLiteral("/") : o.path},
            {QStringLiteral("mode"), o.xhttpMode.isEmpty() ? QStringLiteral("auto") : o.xhttpMode},
        };
        if (!o.host.isEmpty()) xh.insert(QStringLiteral("host"), o.host);
        stream.insert(QStringLiteral("xhttpSettings"), xh);
    }

    return stream;
}

// =============================================================================
// Ping Configs
// =============================================================================

QPair<QString, QMap<QString, int>> UniversalConfigBuilder::buildSingBoxPingJson(
    const QList<QPair<ServerProfile, int>>& targets,
    const AppSettings& settings) {
    QJsonArray inbounds;
    QJsonArray outbounds;
    QJsonArray endpoints;
    QJsonArray rules;
    QMap<QString, int> activePorts;

    static const QSet<QString> kNonProxyTypes = {
        QStringLiteral("direct"), QStringLiteral("block"), QStringLiteral("freedom"),
        QStringLiteral("blackhole"), QStringLiteral("dns"), QStringLiteral("selector"),
        QStringLiteral("urltest")
    };

    for (int idx = 0; idx < targets.size(); ++idx) {
        const auto& [profile, listenPort] = targets[idx];
        const QString inboundTag = QStringLiteral("ping-in-%1").arg(idx);
        const QString outboundTag = QStringLiteral("ping-out-%1").arg(idx);

        bool added = false;
        const QString raw = profile.rawConfig.trimmed();
        if (raw.startsWith(QLatin1Char('{'))) {
            const QJsonObject root = QJsonDocument::fromJson(raw.toUtf8()).object();
            for (const auto& v : root.value(QStringLiteral("outbounds")).toArray()) {
                QJsonObject obj = v.toObject();
                const QString t = obj.value(QStringLiteral("type")).toString().toLower();
                if (!t.isEmpty() && !kNonProxyTypes.contains(t)) {
                    obj.insert(QStringLiteral("tag"), outboundTag);
                    outbounds.append(obj);
                    added = true;
                    break;
                }
            }
            if (!added) {
                const QJsonArray eps = root.value(QStringLiteral("endpoints")).toArray();
                if (!eps.isEmpty() && eps.first().isObject()) {
                    QJsonObject ep = eps.first().toObject();
                    ep.insert(QStringLiteral("tag"), outboundTag);
                    endpoints.append(ep);
                    added = true;
                }
            }
        } else {
            const QString uriSource = !profile.rawUri.trimmed().isEmpty() ? profile.rawUri : raw;
            const ParseResult parsed = ShareLinkParser::parse(uriSource);
            if (parsed.ok) {
                if (parsed.outbound.protocol == ProxyProtocol::WireGuard) {
                    endpoints.append(buildSingBoxWireGuardEndpoint(parsed.outbound, outboundTag));
                    added = true;
                } else if (auto built = buildSingBoxOutbound(parsed.outbound, outboundTag)) {
                    outbounds.append(*built);
                    added = true;
                }
            }
        }

        if (!added) continue;

        inbounds.append(QJsonObject{
            {QStringLiteral("type"), QStringLiteral("mixed")},
            {QStringLiteral("tag"), inboundTag},
            {QStringLiteral("listen"), QStringLiteral("127.0.0.1")},
            {QStringLiteral("listen_port"), listenPort},
        });
        rules.append(QJsonObject{
            {QStringLiteral("inbound"), QJsonArray{inboundTag}},
            {QStringLiteral("outbound"), outboundTag},
        });
        activePorts.insert(profile.id, listenPort);
    }

    outbounds.append(QJsonObject{
        {QStringLiteral("type"), QStringLiteral("direct")},
        {QStringLiteral("tag"), QStringLiteral("direct")},
    });

    QJsonObject cfg{
        {QStringLiteral("log"), QJsonObject{
            {QStringLiteral("disabled"), true},
            {QStringLiteral("level"), QStringLiteral("error")},
        }},
        {QStringLiteral("dns"), QJsonObject{
            {QStringLiteral("servers"), QJsonArray{QJsonObject{
                {QStringLiteral("tag"), QStringLiteral("local-dns")},
                {QStringLiteral("type"), QStringLiteral("local")},
            }}},
            {QStringLiteral("final"), QStringLiteral("local-dns")},
            {QStringLiteral("strategy"), settings.ipv6Enabled ? QStringLiteral("prefer_ipv4") : QStringLiteral("ipv4_only")},
        }},
        {QStringLiteral("inbounds"), inbounds},
        {QStringLiteral("outbounds"), outbounds},
        {QStringLiteral("route"), QJsonObject{
            {QStringLiteral("default_domain_resolver"), QStringLiteral("local-dns")},
            {QStringLiteral("auto_detect_interface"), true},
            {QStringLiteral("final"), QStringLiteral("direct")},
            {QStringLiteral("rules"), rules},
        }},
    };
    if (!endpoints.isEmpty()) {
        cfg.insert(QStringLiteral("endpoints"), endpoints);
    }

    return {QString::fromUtf8(QJsonDocument(cfg).toJson(QJsonDocument::Compact)), activePorts};
}

ConfigBuildResult UniversalConfigBuilder::buildXrayPingJson(
    const ServerProfile& profile,
    const AppSettings& settings,
    int listenPort) {
    AppSettings pingSettings = settings;
    pingSettings.localHttpPort = listenPort;
    pingSettings.localSocksPort = listenPort + 1;
    pingSettings.proxyMode = ProxyMode::LocalOnly;
    pingSettings.logLevel = LogLevelPreference::Error;
    return buildXrayJson(profile, pingSettings, 0);
}

} // namespace VoidRay
