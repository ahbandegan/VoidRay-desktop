#include "data/SubscriptionDecoder.h"
#include "core/Formatters.h"
#include "data/ShareLinkParser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QSet>

namespace VoidRay {

DecodedProfilesBatch SubscriptionDecoder::decode(
    const QString& rawText,
    VpnEngineType targetEngine,
    const QString& subscriptionId,
    const QString& fallbackName) {
    DecodedProfilesBatch batch;
    QString stripped = rawText;
    while (stripped.startsWith(QChar(0xFEFF))) {
        stripped.remove(0, 1);
    }
    const QString trimmed = stripped.trimmed();
    if (trimmed.isEmpty()) {
        batch.error = QStringLiteral("Import content is empty");
        return batch;
    }

    if (trimmed.startsWith(QLatin1Char('{'))) {
        return decodeRawJsonConfig(trimmed, targetEngine, subscriptionId, fallbackName);
    }

    QString effectiveText = trimmed;
    if (!containsShareLink(trimmed)) {
        const auto decoded = Formatters::decodeBase64Tolerant(trimmed);
        if (decoded.has_value()) {
            QString decStr = *decoded;
            while (decStr.startsWith(QChar(0xFEFF))) {
                decStr.remove(0, 1);
            }
            const QString decTrimmed = decStr.trimmed();
            if (decTrimmed.startsWith(QLatin1Char('{'))) {
                return decodeRawJsonConfig(decTrimmed, targetEngine, subscriptionId, fallbackName);
            }
            if (containsShareLink(decTrimmed)) {
                effectiveText = decTrimmed;
            }
        }
    }

    const QStringList rawLines = effectiveText.split(QLatin1Char('\n'));
    QStringList lines;
    for (const QString& l : rawLines) {
        const QString t = l.trimmed();
        if (!t.isEmpty() && !t.startsWith(QLatin1Char('#')) && !t.startsWith(QStringLiteral("//"))) {
            lines.append(t);
        }
    }

    if (lines.isEmpty()) {
        batch.error = QStringLiteral("No valid proxy links or JSON configuration found");
        return batch;
    }

    for (int i = 0; i < lines.size(); ++i) {
        const QString& line = lines[i];
        if (!ShareLinkParser::isShareLink(line)) {
            batch.skippedCount++;
            continue;
        }
        const ParseResult parsed = ShareLinkParser::parse(line);
        if (parsed.ok) {
            ServerProfile p;
            p.name = !parsed.outbound.name.trimmed().isEmpty()
                ? parsed.outbound.name
                : (!fallbackName.isEmpty() ? fallbackName : QStringLiteral("Server %1").arg(i + 1));
            p.protocol = parsed.outbound.protocol;
            p.serverAddress = parsed.outbound.server;
            p.serverPort = parsed.outbound.port;
            p.engineType = targetEngine;
            p.rawUri = line;
            p.rawConfig = line;
            p.subscriptionId = subscriptionId;
            batch.profiles.append(std::move(p));
        } else {
            batch.skippedCount++;
            batch.warnings.append(QStringLiteral("Line %1: %2").arg(i + 1).arg(parsed.error));
        }
    }

    if (batch.profiles.isEmpty()) {
        batch.error = !batch.warnings.isEmpty()
            ? batch.warnings.first()
            : QStringLiteral("Unrecognized proxy configuration format");
        return batch;
    }

    batch.ok = true;
    return batch;
}

DecodedProfilesBatch SubscriptionDecoder::decodeRawJsonConfig(
    const QString& jsonText,
    VpnEngineType defaultEngine,
    const QString& subscriptionId,
    const QString& fallbackName) {
    DecodedProfilesBatch batch;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(jsonText.toUtf8(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        batch.error = QStringLiteral("Invalid JSON configuration: %1").arg(err.errorString());
        return batch;
    }

    const QJsonObject root = doc.object();
    const VpnEngineType detectedEngine = detectJsonEngineType(root).value_or(defaultEngine);
    if (detectedEngine == VpnEngineType::SingBox) {
        const auto split = splitMultiOutboundSingBoxJson(root, subscriptionId);
        if (split.size() > 1) {
            batch.ok = true;
            batch.profiles = split;
            return batch;
        }
    }

    const ProxyProtocol proto = detectedEngine == VpnEngineType::SingBox
        ? ProxyProtocol::RawSingBox
        : ProxyProtocol::RawXray;

    const auto hp = extractPrimaryServerHostPort(root);
    QString name = fallbackName.trimmed();
    if (name.isEmpty()) {
        name = root.value(QStringLiteral("remarks")).toString().trimmed();
    }
    if (name.isEmpty()) {
        name = (!hp.first.isEmpty() && hp.second > 0)
            ? QStringLiteral("%1:%2").arg(hp.first).arg(hp.second)
            : QStringLiteral("%1 Profile").arg(protocolDisplayName(proto));
    }

    ServerProfile p;
    p.name = name;
    p.protocol = proto;
    p.serverAddress = hp.first;
    p.serverPort = hp.second;
    p.engineType = detectedEngine;
    p.rawConfig = jsonText;
    p.subscriptionId = subscriptionId;
    batch.profiles.append(std::move(p));
    batch.ok = true;
    return batch;
}

QList<ServerProfile> SubscriptionDecoder::splitMultiOutboundSingBoxJson(
    const QJsonObject& root,
    const QString& subscriptionId) {
    const QJsonArray outbounds = root.value(QStringLiteral("outbounds")).toArray();
    static const QSet<QString> kNonProxyTypes = {
        QStringLiteral("direct"), QStringLiteral("block"), QStringLiteral("freedom"),
        QStringLiteral("blackhole"), QStringLiteral("dns"), QStringLiteral("selector"),
        QStringLiteral("urltest")
    };
    static const QSet<QString> kUtilityTypes = {
        QStringLiteral("direct"), QStringLiteral("block"), QStringLiteral("dns")
    };

    QList<QJsonObject> proxyOutbounds;
    QList<QJsonObject> utilityOutbounds;
    for (const QJsonValue& v : outbounds) {
        if (!v.isObject()) continue;
        const QJsonObject obj = v.toObject();
        const QString type = obj.value(QStringLiteral("type")).toString().toLower();
        if (kUtilityTypes.contains(type)) {
            utilityOutbounds.append(obj);
        }
        if (!type.isEmpty() && !kNonProxyTypes.contains(type) && !obj.value(QStringLiteral("server")).toString().isEmpty()) {
            proxyOutbounds.append(obj);
        }
    }
    if (proxyOutbounds.size() <= 1) return {};

    QList<ServerProfile> result;
    for (int i = 0; i < proxyOutbounds.size(); ++i) {
        QJsonObject outbound = proxyOutbounds[i];
        const QString type = outbound.value(QStringLiteral("type")).toString().toLower();
        const QString tag = outbound.value(QStringLiteral("tag")).toString().trimmed();
        const QString server = outbound.value(QStringLiteral("server")).toString();
        const int port = outbound.value(QStringLiteral("server_port")).toInt();

        outbound.insert(QStringLiteral("tag"), QStringLiteral("proxy"));
        QJsonArray perNodeOutbounds;
        perNodeOutbounds.append(outbound);
        for (const auto& u : utilityOutbounds) perNodeOutbounds.append(u);

        QJsonObject perNodeRoot = root;
        perNodeRoot.insert(QStringLiteral("outbounds"), perNodeOutbounds);
        if (perNodeRoot.value(QStringLiteral("route")).isObject()) {
            QJsonObject route = perNodeRoot.value(QStringLiteral("route")).toObject();
            route.insert(QStringLiteral("final"), QStringLiteral("proxy"));
            perNodeRoot.insert(QStringLiteral("route"), route);
        }

        ServerProfile p;
        p.name = !tag.isEmpty() ? tag : (!server.isEmpty() ? QStringLiteral("%1:%2").arg(server).arg(port) : QStringLiteral("Server %1").arg(i + 1));
        p.protocol = mapSingBoxOutboundProtocol(type);
        p.serverAddress = server;
        p.serverPort = port;
        p.engineType = VpnEngineType::SingBox;
        p.rawConfig = QString::fromUtf8(QJsonDocument(perNodeRoot).toJson(QJsonDocument::Compact));
        p.subscriptionId = subscriptionId;
        result.append(std::move(p));
    }
    return result;
}

ProxyProtocol SubscriptionDecoder::mapSingBoxOutboundProtocol(const QString& type) {
    if (type == QStringLiteral("vless")) return ProxyProtocol::Vless;
    if (type == QStringLiteral("vmess")) return ProxyProtocol::Vmess;
    if (type == QStringLiteral("trojan")) return ProxyProtocol::Trojan;
    if (type == QStringLiteral("shadowsocks")) return ProxyProtocol::Shadowsocks;
    if (type == QStringLiteral("hysteria2")) return ProxyProtocol::Hysteria2;
    if (type == QStringLiteral("tuic")) return ProxyProtocol::Tuic;
    if (type == QStringLiteral("wireguard")) return ProxyProtocol::WireGuard;
    if (type == QStringLiteral("socks")) return ProxyProtocol::Socks;
    if (type == QStringLiteral("http")) return ProxyProtocol::Http;
    return ProxyProtocol::RawSingBox;
}

std::optional<VpnEngineType> SubscriptionDecoder::detectJsonEngineType(const QJsonObject& root) {
    if (root.contains(QStringLiteral("route")) || root.contains(QStringLiteral("experimental"))) {
        return VpnEngineType::SingBox;
    }
    if (root.contains(QStringLiteral("routing")) || root.contains(QStringLiteral("policy"))) {
        return VpnEngineType::Xray;
    }
    const QJsonArray outbounds = root.value(QStringLiteral("outbounds")).toArray();
    if (!outbounds.isEmpty() && outbounds.first().isObject()) {
        const QJsonObject first = outbounds.first().toObject();
        if (first.contains(QStringLiteral("type"))) return VpnEngineType::SingBox;
        if (first.contains(QStringLiteral("protocol"))) return VpnEngineType::Xray;
    }
    return std::nullopt;
}

QPair<QString, int> SubscriptionDecoder::extractPrimaryServerHostPort(const QJsonObject& root) {
    static const QSet<QString> kIgnore = {
        QStringLiteral("direct"), QStringLiteral("block"), QStringLiteral("freedom"),
        QStringLiteral("blackhole"), QStringLiteral("dns"), QStringLiteral("selector"),
        QStringLiteral("urltest")
    };
    const QJsonArray outbounds = root.value(QStringLiteral("outbounds")).toArray();
    for (const QJsonValue& item : outbounds) {
        if (!item.isObject()) continue;
        const QJsonObject obj = item.toObject();
        QString type = obj.value(QStringLiteral("type")).toString().toLower();
        if (type.isEmpty()) type = obj.value(QStringLiteral("protocol")).toString().toLower();
        if (kIgnore.contains(type)) continue;

        const QString sbServer = obj.value(QStringLiteral("server")).toString();
        if (!sbServer.isEmpty()) {
            return {sbServer, obj.value(QStringLiteral("server_port")).toInt()};
        }
        const QJsonObject settings = obj.value(QStringLiteral("settings")).toObject();
        const QJsonArray vnext = settings.value(QStringLiteral("vnext")).toArray();
        if (!vnext.isEmpty() && vnext.first().isObject()) {
            const QJsonObject v = vnext.first().toObject();
            const QString addr = v.value(QStringLiteral("address")).toString();
            if (!addr.isEmpty()) return {addr, v.value(QStringLiteral("port")).toInt()};
        }
        const QJsonArray servers = settings.value(QStringLiteral("servers")).toArray();
        if (!servers.isEmpty() && servers.first().isObject()) {
            const QJsonObject s = servers.first().toObject();
            const QString addr = s.value(QStringLiteral("address")).toString();
            if (!addr.isEmpty()) return {addr, s.value(QStringLiteral("port")).toInt()};
        }
    }
    return {{}, 0};
}

bool SubscriptionDecoder::containsShareLink(const QString& text) {
    for (const QString& line : text.split(QLatin1Char('\n'))) {
        if (ShareLinkParser::isShareLink(line)) return true;
    }
    return false;
}

} // namespace VoidRay
