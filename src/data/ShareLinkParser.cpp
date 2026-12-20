#include "data/ShareLinkParser.h"
#include "core/Formatters.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QUrl>

namespace VoidRay {

static const QStringList kSupportedSchemes = {
    QStringLiteral("vless"),
    QStringLiteral("vmess"),
    QStringLiteral("trojan"),
    QStringLiteral("ss"),
    QStringLiteral("hy2"),
    QStringLiteral("hysteria2"),
    QStringLiteral("tuic"),
    QStringLiteral("wg"),
    QStringLiteral("wireguard"),
    QStringLiteral("socks"),
    QStringLiteral("socks5"),
    QStringLiteral("http"),
    QStringLiteral("https"),
};

bool ShareLinkParser::isShareLink(const QString& line) {
    const QString trimmed = line.trimmed().toLower();
    for (const auto& s : kSupportedSchemes) {
        if (trimmed.startsWith(s + QStringLiteral("://"))) {
            return true;
        }
    }
    return false;
}

ParseResult ShareLinkParser::parse(const QString& rawLink) {
    const QString trimmed = rawLink.trimmed();
    if (trimmed.isEmpty()) {
        return ParseResult::failure(QStringLiteral("Empty proxy URI"));
    }
    const qsizetype schemeIdx = trimmed.indexOf(QStringLiteral("://"));
    if (schemeIdx <= 0) {
        return ParseResult::failure(QStringLiteral("Invalid proxy URI format"));
    }

    const QString scheme = trimmed.left(schemeIdx).toLower();
    if (scheme == QStringLiteral("vless")) return parseVless(trimmed);
    if (scheme == QStringLiteral("vmess")) return parseVmess(trimmed);
    if (scheme == QStringLiteral("trojan")) return parseTrojan(trimmed);
    if (scheme == QStringLiteral("ss")) return parseShadowsocks(trimmed);
    if (scheme == QStringLiteral("hy2") || scheme == QStringLiteral("hysteria2")) return parseHysteria2(trimmed);
    if (scheme == QStringLiteral("tuic")) return parseTuic(trimmed);
    if (scheme == QStringLiteral("wg") || scheme == QStringLiteral("wireguard")) return parseWireGuard(trimmed);
    if (scheme == QStringLiteral("socks") || scheme == QStringLiteral("socks5")) return parseSocksOrHttp(trimmed, ProxyProtocol::Socks);
    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")) return parseSocksOrHttp(trimmed, ProxyProtocol::Http);

    return ParseResult::failure(QStringLiteral("Unsupported proxy scheme: %1").arg(scheme));
}

ParseResult ShareLinkParser::parseVless(const QString& rawUri) {
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed VLESS URI"));
    }
    const auto& parts = *partsOpt;
    const QString uuid = urlDecode(parts.userInfo);
    if (uuid.trimmed().isEmpty()) {
        return ParseResult::failure(QStringLiteral("VLESS URI missing UUID"));
    }

    const auto& p = parts.queryParams;
    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty()
        ? parts.fragment
        : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = ProxyProtocol::Vless;
    o.server = parts.host;
    o.port = parts.port;
    o.uuid = uuid;
    o.encryption = p.value(QStringLiteral("encryption")).trimmed().isEmpty()
        ? QStringLiteral("none")
        : p.value(QStringLiteral("encryption"));
    o.flow = p.value(QStringLiteral("flow")).trimmed();
    o.transport = transportFromString(p.value(QStringLiteral("type")));
    o.host = p.value(QStringLiteral("host")).trimmed();
    o.path = p.value(QStringLiteral("path")).trimmed();
    o.serviceName = !p.value(QStringLiteral("serviceName")).isEmpty()
        ? p.value(QStringLiteral("serviceName"))
        : p.value(QStringLiteral("service_name"));
    o.headerType = p.value(QStringLiteral("headerType")).trimmed();
    o.xhttpMode = p.value(QStringLiteral("mode")).trimmed();
    o.security = securityFromString(p.value(QStringLiteral("security")));
    o.sni = !p.value(QStringLiteral("sni")).isEmpty()
        ? p.value(QStringLiteral("sni"))
        : p.value(QStringLiteral("peer"));
    o.fingerprint = p.value(QStringLiteral("fp")).trimmed();
    o.alpn = splitCommaList(p.value(QStringLiteral("alpn")));
    o.allowInsecure = isTruthy(!p.value(QStringLiteral("allowInsecure")).isEmpty()
        ? p.value(QStringLiteral("allowInsecure"))
        : p.value(QStringLiteral("insecure")));
    o.realityPublicKey = p.value(QStringLiteral("pbk")).trimmed();
    o.realityShortId = p.value(QStringLiteral("sid")).trimmed();
    o.realitySpiderX = p.value(QStringLiteral("spx")).trimmed();
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

static QString jsonStringField(const QJsonObject& obj, const QString& key) {
    const QJsonValue v = obj.value(key);
    if (v.isString()) return v.toString();
    if (v.isDouble()) return QString::number(static_cast<qint64>(v.toDouble()));
    if (v.isBool()) return v.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    return QString();
}

static std::optional<int> jsonIntField(const QJsonObject& obj, const QString& key) {
    const QJsonValue v = obj.value(key);
    if (v.isDouble()) return v.toInt();
    if (v.isString()) {
        bool ok = false;
        const int parsed = v.toString().trimmed().toInt(&ok);
        if (ok) return parsed;
    }
    return std::nullopt;
}

ParseResult ShareLinkParser::parseVmess(const QString& rawUri) {
    const QString body = rawUri.mid(8).trimmed();
    const auto decoded = Formatters::decodeBase64Tolerant(body);
    if (decoded.has_value() && decoded->trimmed().startsWith(QLatin1Char('{'))) {
        QJsonParseError err{};
        const QJsonDocument doc = QJsonDocument::fromJson(decoded->toUtf8(), &err);
        if (err.error != QJsonParseError::NoError || !doc.isObject()) {
            return ParseResult::failure(QStringLiteral("Malformed VMess Base64 JSON"));
        }
        const QJsonObject obj = doc.object();
        const QString server = jsonStringField(obj, QStringLiteral("add")).trimmed();
        const auto portOpt = jsonIntField(obj, QStringLiteral("port"));
        const QString uuid = jsonStringField(obj, QStringLiteral("id")).trimmed();
        if (server.isEmpty()) return ParseResult::failure(QStringLiteral("VMess JSON missing 'add' host"));
        if (!portOpt.has_value() || *portOpt < 1 || *portOpt > 65535) return ParseResult::failure(QStringLiteral("VMess JSON missing valid 'port'"));
        if (uuid.isEmpty()) return ParseResult::failure(QStringLiteral("VMess JSON missing 'id'"));

        const QString ps = jsonStringField(obj, QStringLiteral("ps")).trimmed();
        const TransportType net = transportFromString(jsonStringField(obj, QStringLiteral("net")));
        const QString tlsRaw = jsonStringField(obj, QStringLiteral("tls")).trimmed();
        const SecurityType sec = (tlsRaw.compare(QStringLiteral("tls"), Qt::CaseInsensitive) == 0 || tlsRaw == QStringLiteral("1"))
            ? SecurityType::Tls
            : SecurityType::None;

        ProxyOutbound o;
        o.name = !ps.isEmpty() ? ps : QStringLiteral("%1:%2").arg(server).arg(*portOpt);
        o.protocol = ProxyProtocol::Vmess;
        o.server = server;
        o.port = *portOpt;
        o.uuid = uuid;
        const QString scy = jsonStringField(obj, QStringLiteral("scy")).trimmed();
        o.encryption = !scy.isEmpty() ? scy : QStringLiteral("auto");
        o.alterId = jsonIntField(obj, QStringLiteral("aid")).value_or(0);
        o.transport = net;
        o.host = jsonStringField(obj, QStringLiteral("host")).trimmed();
        o.path = jsonStringField(obj, QStringLiteral("path")).trimmed();
        if (net == TransportType::Grpc) o.serviceName = o.path;
        o.headerType = jsonStringField(obj, QStringLiteral("type")).trimmed();
        o.security = sec;
        const QString sni = jsonStringField(obj, QStringLiteral("sni")).trimmed();
        o.sni = !sni.isEmpty() ? sni : o.host;
        o.fingerprint = jsonStringField(obj, QStringLiteral("fp")).trimmed();
        o.alpn = splitCommaList(jsonStringField(obj, QStringLiteral("alpn")));
        o.allowInsecure = isTruthy(jsonStringField(obj, QStringLiteral("allowInsecure")))
            || isTruthy(jsonStringField(obj, QStringLiteral("skip-cert-verify")));
        o.originalUri = rawUri;
        return ParseResult::success(std::move(o));
    }

    // URI-style fallback
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed VMess URI"));
    }
    const auto& parts = *partsOpt;
    const QString uuid = urlDecode(parts.userInfo);
    if (uuid.trimmed().isEmpty()) {
        return ParseResult::failure(QStringLiteral("VMess URI missing UUID"));
    }
    const auto& p = parts.queryParams;
    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty() ? parts.fragment : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = ProxyProtocol::Vmess;
    o.server = parts.host;
    o.port = parts.port;
    o.uuid = uuid;
    o.encryption = !p.value(QStringLiteral("encryption")).isEmpty()
        ? p.value(QStringLiteral("encryption"))
        : (!p.value(QStringLiteral("scy")).isEmpty() ? p.value(QStringLiteral("scy")) : QStringLiteral("auto"));
    o.alterId = p.value(QStringLiteral("aid")).toInt();
    o.transport = transportFromString(!p.value(QStringLiteral("type")).isEmpty() ? p.value(QStringLiteral("type")) : p.value(QStringLiteral("net")));
    o.host = p.value(QStringLiteral("host"));
    o.path = p.value(QStringLiteral("path"));
    o.serviceName = p.value(QStringLiteral("serviceName"));
    o.security = securityFromString(!p.value(QStringLiteral("security")).isEmpty() ? p.value(QStringLiteral("security")) : p.value(QStringLiteral("tls")));
    o.sni = p.value(QStringLiteral("sni"));
    o.fingerprint = p.value(QStringLiteral("fp"));
    o.alpn = splitCommaList(p.value(QStringLiteral("alpn")));
    o.allowInsecure = isTruthy(p.value(QStringLiteral("allowInsecure"))) || isTruthy(p.value(QStringLiteral("insecure")));
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

ParseResult ShareLinkParser::parseTrojan(const QString& rawUri) {
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed Trojan URI"));
    }
    const auto& parts = *partsOpt;
    const QString password = urlDecode(parts.userInfo);
    if (password.trimmed().isEmpty()) {
        return ParseResult::failure(QStringLiteral("Trojan URI missing password"));
    }
    const auto& p = parts.queryParams;
    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty() ? parts.fragment : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = ProxyProtocol::Trojan;
    o.server = parts.host;
    o.port = parts.port;
    o.password = password;
    o.transport = transportFromString(p.value(QStringLiteral("type")));
    o.host = p.value(QStringLiteral("host")).trimmed();
    o.path = p.value(QStringLiteral("path")).trimmed();
    o.serviceName = !p.value(QStringLiteral("serviceName")).isEmpty()
        ? p.value(QStringLiteral("serviceName"))
        : p.value(QStringLiteral("service_name"));
    o.security = p.contains(QStringLiteral("security"))
        ? securityFromString(p.value(QStringLiteral("security")))
        : SecurityType::Tls;
    o.sni = !p.value(QStringLiteral("sni")).isEmpty()
        ? p.value(QStringLiteral("sni"))
        : (!p.value(QStringLiteral("peer")).isEmpty() ? p.value(QStringLiteral("peer")) : parts.host);
    o.fingerprint = p.value(QStringLiteral("fp")).trimmed();
    o.alpn = splitCommaList(p.value(QStringLiteral("alpn")));
    o.allowInsecure = isTruthy(p.value(QStringLiteral("allowInsecure"))) || isTruthy(p.value(QStringLiteral("insecure")));
    o.realityPublicKey = p.value(QStringLiteral("pbk")).trimmed();
    o.realityShortId = p.value(QStringLiteral("sid")).trimmed();
    o.realitySpiderX = p.value(QStringLiteral("spx")).trimmed();
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

ParseResult ShareLinkParser::parseShadowsocks(const QString& rawUri) {
    const QString withoutScheme = rawUri.mid(5);
    const qsizetype hashIdx = withoutScheme.indexOf(QLatin1Char('#'));
    const QString beforeFrag = hashIdx >= 0 ? withoutScheme.left(hashIdx) : withoutScheme;
    const QString fragment = hashIdx >= 0 ? urlDecode(withoutScheme.mid(hashIdx + 1)) : QString();

    const qsizetype qIdx = beforeFrag.indexOf(QLatin1Char('?'));
    QString mainPart = (qIdx >= 0 ? beforeFrag.left(qIdx) : beforeFrag);
    while (mainPart.endsWith(QLatin1Char('/'))) mainPart.chop(1);
    const QMap<QString, QString> queryParams = qIdx >= 0 ? parseQuery(beforeFrag.mid(qIdx + 1)) : QMap<QString, QString>{};

    QString method;
    QString password;
    QString host;
    int port = 0;

    if (mainPart.contains(QLatin1Char('@'))) {
        const qsizetype atIdx = mainPart.lastIndexOf(QLatin1Char('@'));
        const QString userPart = mainPart.left(atIdx);
        const QString hostPortPart = mainPart.mid(atIdx + 1);

        QString decodedUser;
        if (userPart.contains(QLatin1Char(':'))) {
            decodedUser = urlDecode(userPart);
        } else {
            const auto dec = Formatters::decodeBase64Tolerant(urlDecode(userPart));
            if (!dec.has_value()) {
                return ParseResult::failure(QStringLiteral("Invalid Shadowsocks credentials encoding"));
            }
            decodedUser = *dec;
        }
        const qsizetype colonIdx = decodedUser.indexOf(QLatin1Char(':'));
        if (colonIdx <= 0) {
            return ParseResult::failure(QStringLiteral("Shadowsocks credentials missing method:password"));
        }
        method = decodedUser.left(colonIdx);
        password = decodedUser.mid(colonIdx + 1);
        const auto hp = splitHostPort(hostPortPart);
        if (!hp.has_value()) {
            return ParseResult::failure(QStringLiteral("Invalid Shadowsocks host:port"));
        }
        host = hp->first;
        port = hp->second;
    } else {
        const auto dec = Formatters::decodeBase64Tolerant(mainPart);
        if (!dec.has_value()) {
            return ParseResult::failure(QStringLiteral("Invalid legacy Shadowsocks Base64 payload"));
        }
        const qsizetype atIdx = dec->lastIndexOf(QLatin1Char('@'));
        if (atIdx <= 0) {
            return ParseResult::failure(QStringLiteral("Malformed legacy Shadowsocks payload"));
        }
        const QString creds = dec->left(atIdx);
        const QString hostPortPart = dec->mid(atIdx + 1);
        const qsizetype colonIdx = creds.indexOf(QLatin1Char(':'));
        if (colonIdx <= 0) {
            return ParseResult::failure(QStringLiteral("Legacy Shadowsocks missing method:password"));
        }
        method = creds.left(colonIdx);
        password = creds.mid(colonIdx + 1);
        const auto hp = splitHostPort(hostPortPart);
        if (!hp.has_value()) {
            return ParseResult::failure(QStringLiteral("Invalid legacy Shadowsocks host:port"));
        }
        host = hp->first;
        port = hp->second;
    }

    const QString pluginRaw = queryParams.value(QStringLiteral("plugin"));
    QString pluginName;
    QString pluginOpts;
    if (!pluginRaw.isEmpty()) {
        const qsizetype semi = pluginRaw.indexOf(QLatin1Char(';'));
        if (semi >= 0) {
            pluginName = pluginRaw.left(semi).trimmed();
            pluginOpts = pluginRaw.mid(semi + 1).trimmed();
        } else {
            pluginName = pluginRaw.trimmed();
        }
    }

    ProxyOutbound o;
    o.name = !fragment.trimmed().isEmpty() ? fragment : QStringLiteral("%1:%2").arg(host).arg(port);
    o.protocol = ProxyProtocol::Shadowsocks;
    o.server = host;
    o.port = port;
    o.encryption = method;
    o.password = password;
    o.plugin = pluginName;
    o.pluginOpts = pluginOpts;
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

ParseResult ShareLinkParser::parseHysteria2(const QString& rawUri) {
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed Hysteria2 URI"));
    }
    const auto& parts = *partsOpt;
    const QString password = urlDecode(parts.userInfo);
    if (password.trimmed().isEmpty()) {
        return ParseResult::failure(QStringLiteral("Hysteria2 URI missing auth password"));
    }
    const auto& p = parts.queryParams;
    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty() ? parts.fragment : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = ProxyProtocol::Hysteria2;
    o.server = parts.host;
    o.port = parts.port;
    o.password = password;
    o.security = SecurityType::Tls;
    o.sni = !p.value(QStringLiteral("sni")).isEmpty() ? p.value(QStringLiteral("sni")) : parts.host;
    o.alpn = splitCommaList(p.value(QStringLiteral("alpn")));
    o.allowInsecure = isTruthy(p.value(QStringLiteral("insecure"))) || isTruthy(p.value(QStringLiteral("allowInsecure")));
    o.obfsType = p.value(QStringLiteral("obfs")).trimmed();
    o.obfsPassword = p.value(QStringLiteral("obfs-password")).trimmed();
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

ParseResult ShareLinkParser::parseTuic(const QString& rawUri) {
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed TUIC URI"));
    }
    const auto& parts = *partsOpt;
    const QString userInfo = urlDecode(parts.userInfo);
    const qsizetype colon = userInfo.indexOf(QLatin1Char(':'));
    const QString uuid = colon >= 0 ? userInfo.left(colon) : userInfo;
    const QString password = colon >= 0 ? userInfo.mid(colon + 1) : QString();
    if (uuid.trimmed().isEmpty()) {
        return ParseResult::failure(QStringLiteral("TUIC URI missing UUID"));
    }
    const auto& p = parts.queryParams;
    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty() ? parts.fragment : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = ProxyProtocol::Tuic;
    o.server = parts.host;
    o.port = parts.port;
    o.uuid = uuid;
    o.password = password;
    o.security = SecurityType::Tls;
    o.sni = !p.value(QStringLiteral("sni")).isEmpty() ? p.value(QStringLiteral("sni")) : parts.host;
    o.alpn = splitCommaList(p.value(QStringLiteral("alpn")));
    o.allowInsecure = isTruthy(p.value(QStringLiteral("allow_insecure")))
        || isTruthy(p.value(QStringLiteral("insecure")))
        || isTruthy(p.value(QStringLiteral("allowInsecure")));
    o.congestionControl = !p.value(QStringLiteral("congestion_control")).isEmpty()
        ? p.value(QStringLiteral("congestion_control"))
        : QStringLiteral("bbr");
    o.udpRelayMode = !p.value(QStringLiteral("udp_relay_mode")).isEmpty()
        ? p.value(QStringLiteral("udp_relay_mode"))
        : QStringLiteral("native");
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

ParseResult ShareLinkParser::parseWireGuard(const QString& rawUri) {
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed WireGuard URI"));
    }
    const auto& parts = *partsOpt;
    const QString privateKey = urlDecode(parts.userInfo);
    const auto& p = parts.queryParams;
    QString publicKey = p.value(QStringLiteral("publickey"));
    if (publicKey.isEmpty()) publicKey = p.value(QStringLiteral("public_key"));
    if (publicKey.isEmpty()) publicKey = p.value(QStringLiteral("peerPublicKey"));

    QString psk = p.value(QStringLiteral("presharedkey"));
    if (psk.isEmpty()) psk = p.value(QStringLiteral("pre_shared_key"));
    if (psk.isEmpty()) psk = p.value(QStringLiteral("psk"));

    if (privateKey.trimmed().isEmpty() || publicKey.trimmed().isEmpty()) {
        return ParseResult::failure(QStringLiteral("WireGuard URI missing private/public key"));
    }

    QStringList addresses = splitCommaList(p.value(QStringLiteral("address")));
    if (addresses.isEmpty()) addresses << QStringLiteral("172.16.0.2/32");

    QList<int> reserved;
    for (const auto& s : splitCommaList(p.value(QStringLiteral("reserved")))) {
        bool ok = false;
        const int v = s.toInt(&ok);
        if (ok) reserved.append(v);
    }

    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty() ? parts.fragment : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = ProxyProtocol::WireGuard;
    o.server = parts.host;
    o.port = parts.port;
    o.wireguardPrivateKey = privateKey;
    o.wireguardPublicKey = publicKey;
    o.wireguardPresharedKey = psk.trimmed();
    o.wireguardLocalAddress = addresses;
    o.wireguardReserved = reserved;
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

ParseResult ShareLinkParser::parseSocksOrHttp(const QString& rawUri, ProxyProtocol protocol) {
    const auto partsOpt = parseStandardUri(rawUri);
    if (!partsOpt.has_value()) {
        return ParseResult::failure(QStringLiteral("Malformed %1 URI").arg(protocolDisplayName(protocol)));
    }
    const auto& parts = *partsOpt;
    QString username;
    QString password;
    if (parts.hasUserInfo && !parts.userInfo.isEmpty()) {
        QString rawAuth = parts.userInfo.contains(QLatin1Char(':'))
            ? urlDecode(parts.userInfo)
            : Formatters::decodeBase64Tolerant(parts.userInfo).value_or(urlDecode(parts.userInfo));
        const qsizetype colon = rawAuth.indexOf(QLatin1Char(':'));
        if (colon >= 0) {
            username = rawAuth.left(colon);
            password = rawAuth.mid(colon + 1);
        } else {
            username = rawAuth;
        }
    }

    ProxyOutbound o;
    o.name = !parts.fragment.trimmed().isEmpty() ? parts.fragment : QStringLiteral("%1:%2").arg(parts.host).arg(parts.port);
    o.protocol = protocol;
    o.server = parts.host;
    o.port = parts.port;
    o.username = username;
    o.password = password;
    o.security = rawUri.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive) ? SecurityType::Tls : SecurityType::None;
    o.originalUri = rawUri;
    return ParseResult::success(std::move(o));
}

std::optional<ShareLinkParser::ParsedUri> ShareLinkParser::parseStandardUri(const QString& rawUri) {
    const qsizetype schemeEnd = rawUri.indexOf(QStringLiteral("://"));
    if (schemeEnd < 0) return std::nullopt;
    const QString withoutScheme = rawUri.mid(schemeEnd + 3);

    const qsizetype hashIdx = withoutScheme.indexOf(QLatin1Char('#'));
    const QString beforeFrag = hashIdx >= 0 ? withoutScheme.left(hashIdx) : withoutScheme;
    const QString fragment = hashIdx >= 0 ? urlDecode(withoutScheme.mid(hashIdx + 1)) : QString();

    const qsizetype qIdx = beforeFrag.indexOf(QLatin1Char('?'));
    const QString authorityAndPath = qIdx >= 0 ? beforeFrag.left(qIdx) : beforeFrag;
    const QString queryStr = qIdx >= 0 ? beforeFrag.mid(qIdx + 1) : QString();

    const qsizetype slashIdx = authorityAndPath.indexOf(QLatin1Char('/'));
    const QString authority = slashIdx >= 0 ? authorityAndPath.left(slashIdx) : authorityAndPath;

    const qsizetype atIdx = authority.lastIndexOf(QLatin1Char('@'));
    const bool hasUserInfo = atIdx >= 0;
    const QString userInfo = hasUserInfo ? authority.left(atIdx) : QString();
    const QString hostPort = hasUserInfo ? authority.mid(atIdx + 1) : authority;

    const auto hp = splitHostPort(hostPort);
    if (!hp.has_value()) return std::nullopt;

    ParsedUri u;
    u.userInfo = userInfo;
    u.hasUserInfo = hasUserInfo;
    u.host = hp->first;
    u.port = hp->second;
    u.queryParams = parseQuery(queryStr);
    u.fragment = fragment;
    return u;
}

std::optional<QPair<QString, int>> ShareLinkParser::splitHostPort(const QString& hostPort) {
    const QString trimmed = hostPort.trimmed();
    if (trimmed.isEmpty()) return std::nullopt;
    if (trimmed.startsWith(QLatin1Char('['))) {
        const qsizetype closeIdx = trimmed.indexOf(QLatin1Char(']'));
        if (closeIdx <= 1) return std::nullopt;
        const QString host = trimmed.mid(1, closeIdx - 1);
        const QString rest = trimmed.mid(closeIdx + 1);
        if (!rest.startsWith(QLatin1Char(':'))) return std::nullopt;
        bool ok = false;
        const int port = rest.mid(1).toInt(&ok);
        if (!ok || port < 1 || port > 65535) return std::nullopt;
        return QPair<QString, int>{host, port};
    } else {
        const qsizetype colonIdx = trimmed.lastIndexOf(QLatin1Char(':'));
        if (colonIdx <= 0) return std::nullopt;
        const QString host = trimmed.left(colonIdx).trimmed();
        bool ok = false;
        const int port = trimmed.mid(colonIdx + 1).toInt(&ok);
        if (host.isEmpty() || !ok || port < 1 || port > 65535) return std::nullopt;
        return QPair<QString, int>{host, port};
    }
}

QMap<QString, QString> ShareLinkParser::parseQuery(const QString& query) {
    QMap<QString, QString> result;
    if (query.trimmed().isEmpty()) return result;
    for (const QString& pair : query.split(QLatin1Char('&'), Qt::SkipEmptyParts)) {
        const qsizetype eqIdx = pair.indexOf(QLatin1Char('='));
        if (eqIdx > 0) {
            const QString key = urlDecode(pair.left(eqIdx));
            const QString val = urlDecode(pair.mid(eqIdx + 1));
            result.insert(key, val);
        }
    }
    return result;
}

QString ShareLinkParser::urlDecode(const QString& value) {
    return QUrl::fromPercentEncoding(value.toUtf8());
}

QStringList ShareLinkParser::splitCommaList(const QString& value) {
    QStringList out;
    if (value.trimmed().isEmpty()) return out;
    for (const QString& item : value.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
        const QString t = item.trimmed();
        if (!t.isEmpty()) out.append(t);
    }
    return out;
}

bool ShareLinkParser::isTruthy(const QString& value) {
    const QString v = value.trimmed().toLower();
    return v == QStringLiteral("1") || v == QStringLiteral("true") || v == QStringLiteral("yes");
}

} // namespace VoidRay
