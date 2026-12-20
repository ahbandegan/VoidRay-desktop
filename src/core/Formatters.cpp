#include "core/Formatters.h"

#include <QByteArray>
#include <QDateTime>
#include <QLocale>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace VoidRay::Formatters {

QString normalizeForMatch(const QString& input) {
    return input.normalized(QString::NormalizationForm_KD).toLower();
}

bool isInfoNoticeProfile(const ServerProfile& profile) {
    const QString host = profile.serverAddress.trimmed();
    static const QSet<QString> kNoticeHosts = {
        QStringLiteral("1.1.1.1"),
        QStringLiteral("127.0.0.1"),
        QStringLiteral("0.0.0.0"),
        QStringLiteral("localhost")
    };
    return kNoticeHosts.contains(host) || profile.serverPort <= 0;
}

QString detectCountryCode(const QString& name, const QString& host) {
    const QString haystack = normalizeForMatch(name + QLatin1Char(' ') + host);
    struct CountryRule {
        const char* iso2;
        QStringList keywords;
    };
    static const QList<CountryRule> kRules = {
        {"DE", {QStringLiteral("🇩🇪"), QStringLiteral("germany"), QStringLiteral("frankfurt"), QStringLiteral("berlin"), QStringLiteral("munich"), QStringLiteral("nuremberg"), QStringLiteral("falkenstein"), QStringLiteral("de-"), QStringLiteral(".de")}},
        {"NL", {QStringLiteral("🇳🇱"), QStringLiteral("netherlands"), QStringLiteral("amsterdam"), QStringLiteral("rotterdam"), QStringLiteral("holland"), QStringLiteral("nl-"), QStringLiteral(".nl")}},
        {"GB", {QStringLiteral("🇬🇧"), QStringLiteral("united kingdom"), QStringLiteral("london"), QStringLiteral("manchester"), QStringLiteral("britain"), QStringLiteral("uk-"), QStringLiteral(".uk"), QStringLiteral("gb-")}},
        {"US", {QStringLiteral("🇺🇸"), QStringLiteral("united states"), QStringLiteral("new york"), QStringLiteral("los angeles"), QStringLiteral("dallas"), QStringLiteral("miami"), QStringLiteral("seattle"), QStringLiteral("chicago"), QStringLiteral("ashburn"), QStringLiteral("silicon"), QStringLiteral("usa"), QStringLiteral("us-")}},
        {"SG", {QStringLiteral("🇸🇬"), QStringLiteral("singapore"), QStringLiteral("sg-"), QStringLiteral(".sg")}},
        {"JP", {QStringLiteral("🇯🇵"), QStringLiteral("japan"), QStringLiteral("tokyo"), QStringLiteral("osaka"), QStringLiteral("jp-"), QStringLiteral(".jp")}},
        {"FR", {QStringLiteral("🇫🇷"), QStringLiteral("france"), QStringLiteral("paris"), QStringLiteral("marseille"), QStringLiteral("fr-"), QStringLiteral(".fr")}},
        {"CA", {QStringLiteral("🇨🇦"), QStringLiteral("canada"), QStringLiteral("toronto"), QStringLiteral("montreal"), QStringLiteral("vancouver"), QStringLiteral("ca-")}},
        {"TR", {QStringLiteral("🇹🇷"), QStringLiteral("turkey"), QStringLiteral("istanbul"), QStringLiteral("ankara"), QStringLiteral("tr-"), QStringLiteral(".tr")}},
        {"FI", {QStringLiteral("🇫🇮"), QStringLiteral("finland"), QStringLiteral("helsinki"), QStringLiteral("fi-"), QStringLiteral(".fi")}},
        {"SE", {QStringLiteral("🇸🇪"), QStringLiteral("sweden"), QStringLiteral("stockholm"), QStringLiteral("se-"), QStringLiteral(".se")}},
        {"CH", {QStringLiteral("🇨🇭"), QStringLiteral("switzerland"), QStringLiteral("zurich"), QStringLiteral("geneva"), QStringLiteral("ch-"), QStringLiteral(".ch")}},
        {"AE", {QStringLiteral("🇦🇪"), QStringLiteral("dubai"), QStringLiteral("uae"), QStringLiteral("emirates"), QStringLiteral("ae-")}},
        {"AU", {QStringLiteral("🇦🇺"), QStringLiteral("australia"), QStringLiteral("sydney"), QStringLiteral("melbourne"), QStringLiteral("au-")}},
        {"HK", {QStringLiteral("🇭🇰"), QStringLiteral("hong kong"), QStringLiteral("hongkong"), QStringLiteral("hk-")}},
        {"KR", {QStringLiteral("🇰🇷"), QStringLiteral("korea"), QStringLiteral("seoul"), QStringLiteral("kr-")}},
        {"IR", {QStringLiteral("🇮🇷"), QStringLiteral("iran"), QStringLiteral("tehran"), QStringLiteral("ir-")}},
    };

    for (const auto& rule : kRules) {
        for (const auto& kw : rule.keywords) {
            if (haystack.contains(kw)) {
                return QString::fromLatin1(rule.iso2);
            }
        }
    }
    return QString();
}

QString formatExpiryDate(std::optional<qint64> expireTimestampSeconds) {
    if (!expireTimestampSeconds.has_value() || *expireTimestampSeconds <= 0) {
        return QString();
    }
    const qint64 raw = *expireTimestampSeconds;
    const qint64 millis = raw < 10000000000LL ? raw * 1000LL : raw;
    return QLocale(QLocale::English, QLocale::UnitedStates)
        .toString(QDateTime::fromMSecsSinceEpoch(millis), QStringLiteral("MMM d, yyyy"));
}

QString formatTimerHms(qint64 durationMs) {
    const qint64 totalSeconds = std::max<qint64>(0, durationMs / 1000);
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;
    return QStringLiteral("%1:%2:%3")
        .arg(hours, 2, 10, QLatin1Char('0'))
        .arg(minutes, 2, 10, QLatin1Char('0'))
        .arg(seconds, 2, 10, QLatin1Char('0'));
}

QString formatCompactDuration(qint64 durationMs) {
    const qint64 totalSeconds = std::max<qint64>(0, durationMs / 1000);
    const qint64 hours = totalSeconds / 3600;
    const qint64 minutes = (totalSeconds % 3600) / 60;
    const qint64 seconds = totalSeconds % 60;
    if (hours > 0) return QStringLiteral("%1h %2m").arg(hours).arg(minutes);
    if (minutes > 0) return QStringLiteral("%1m %2s").arg(minutes).arg(seconds);
    return QStringLiteral("%1s").arg(seconds);
}

QString formatLiveSpeed(qint64 bytesPerSecond) {
    const qint64 safe = std::max<qint64>(0, bytesPerSecond);
    if (safe == 0) return QStringLiteral("0.0 Mbps");
    const double bitsPerSec = static_cast<double>(safe) * 8.0;
    if (bitsPerSec >= 1000000.0) {
        return QStringLiteral("%1 Mbps").arg(bitsPerSec / 1000000.0, 0, 'f', 1);
    }
    if (bitsPerSec >= 1000.0) {
        return QStringLiteral("%1 Kbps").arg(std::round(bitsPerSec / 1000.0), 0, 'f', 0);
    }
    return QStringLiteral("%1 B/s").arg(safe);
}

QString formatBytes(qint64 bytes) {
    const qint64 safe = std::max<qint64>(0, bytes);
    constexpr double KB = 1024.0;
    constexpr double MB = KB * 1024.0;
    constexpr double GB = MB * 1024.0;
    constexpr double TB = GB * 1024.0;

    if (safe < 1024) return QStringLiteral("%1 B").arg(safe);
    if (safe < static_cast<qint64>(MB)) return QStringLiteral("%1 KB").arg(safe / KB, 0, 'f', 1);
    if (safe < static_cast<qint64>(GB)) return QStringLiteral("%1 MB").arg(safe / MB, 0, 'f', 1);
    if (safe < static_cast<qint64>(TB)) return QStringLiteral("%1 GB").arg(safe / GB, 0, 'f', 2);
    return QStringLiteral("%1 TB").arg(safe / TB, 0, 'f', 2);
}

QString formatLatency(std::optional<qint64> latencyMs) {
    if (!latencyMs.has_value()) return QStringLiteral("-- ms");
    if (*latencyMs < 0) return QStringLiteral("Timeout");
    return QStringLiteral("%1 ms").arg(*latencyMs);
}

QString formatRelativeTime(std::optional<qint64> timestampMs, qint64 nowMs) {
    if (!timestampMs.has_value() || *timestampMs <= 0) {
        return QStringLiteral("Not synced yet");
    }
    if (nowMs <= 0) {
        nowMs = QDateTime::currentMSecsSinceEpoch();
    }
    const qint64 diffMs = std::abs(nowMs - *timestampMs);
    const qint64 minutes = diffMs / 60000;
    const qint64 hours = minutes / 60;
    const qint64 days = hours / 24;
    if (minutes < 1) return QStringLiteral("Updated just now");
    if (minutes < 60) return QStringLiteral("Updated %1 min ago").arg(minutes);
    if (hours == 1) return QStringLiteral("Updated 1 hour ago");
    if (hours < 24) return QStringLiteral("Updated %1 hours ago").arg(hours);
    if (days == 1) return QStringLiteral("Updated 1 day ago");
    return QStringLiteral("Updated %1 days ago").arg(days);
}

QString extractTransportSummary(const ServerProfile& profile) {
    const QString source = (profile.rawUri + QLatin1Char(' ') + profile.rawConfig).toLower();
    QStringList parts;

    if (source.contains(QStringLiteral("reality"))) parts << QStringLiteral("Reality");
    else if (source.contains(QStringLiteral("xtls"))) parts << QStringLiteral("XTLS");
    else if (source.contains(QStringLiteral("\"tls\"")) || source.contains(QStringLiteral("security=tls")) || source.contains(QStringLiteral("tls=1"))) parts << QStringLiteral("TLS");
    else if (profile.protocol == ProxyProtocol::Shadowsocks && source.contains(QStringLiteral("2022"))) parts << QStringLiteral("AEAD-2022");
    else if (profile.protocol == ProxyProtocol::WireGuard) parts << QStringLiteral("Noise");
    else if (profile.protocol == ProxyProtocol::Hysteria2 || profile.protocol == ProxyProtocol::Tuic) parts << QStringLiteral("QUIC");

    if (source.contains(QStringLiteral("type=ws")) || source.contains(QStringLiteral("\"ws\"")) || source.contains(QStringLiteral("websocket"))) parts << QStringLiteral("WebSocket");
    else if (source.contains(QStringLiteral("type=grpc")) || source.contains(QStringLiteral("\"grpc\""))) parts << QStringLiteral("gRPC");
    else if (source.contains(QStringLiteral("type=xhttp")) || source.contains(QStringLiteral("splithttp"))) parts << QStringLiteral("XHTTP");
    else if (source.contains(QStringLiteral("type=httpupgrade")) || source.contains(QStringLiteral("httpupgrade"))) parts << QStringLiteral("HTTPUpgrade");
    else if (source.contains(QStringLiteral("type=h2")) || source.contains(QStringLiteral("\"http\""))) parts << QStringLiteral("HTTP/2");
    else if (source.contains(QStringLiteral("type=kcp")) || source.contains(QStringLiteral("\"mkcp\""))) parts << QStringLiteral("mKCP");
    else if (profile.protocol == ProxyProtocol::WireGuard || profile.protocol == ProxyProtocol::Hysteria2 || profile.protocol == ProxyProtocol::Tuic) parts << QStringLiteral("UDP");
    else if (source.contains(QStringLiteral("type=tcp")) || source.contains(QStringLiteral("\"tcp\""))) parts << QStringLiteral("TCP");

    parts.removeDuplicates();
    if (parts.isEmpty()) {
        switch (profile.protocol) {
        case ProxyProtocol::Vless: return QStringLiteral("TCP");
        case ProxyProtocol::Vmess: return QStringLiteral("Auto");
        case ProxyProtocol::Trojan: return QStringLiteral("TLS • TCP");
        case ProxyProtocol::Shadowsocks: return QStringLiteral("Encrypted");
        case ProxyProtocol::Hysteria2: return QStringLiteral("QUIC • UDP");
        case ProxyProtocol::Tuic: return QStringLiteral("QUIC • UDP");
        case ProxyProtocol::WireGuard: return QStringLiteral("UDP");
        case ProxyProtocol::Socks: return QStringLiteral("SOCKS5");
        case ProxyProtocol::Http: return QStringLiteral("HTTP");
        case ProxyProtocol::RawSingBox: return QStringLiteral("Custom sing-box");
        case ProxyProtocol::RawXray: return QStringLiteral("Custom Xray");
        case ProxyProtocol::Unknown: return QStringLiteral("Custom");
        }
    }
    if (parts.size() > 2) {
        parts = parts.mid(0, 2);
    }
    return parts.join(QStringLiteral(" • "));
}

QString formatDnsSubtitle(const QString& dnsPrimary) {
    const QString d = dnsPrimary.trimmed();
    if (d == QStringLiteral("1.1.1.1")) return QStringLiteral("Cloudflare (1.1.1.1)");
    if (d == QStringLiteral("8.8.8.8")) return QStringLiteral("Google (8.8.8.8)");
    if (d == QStringLiteral("9.9.9.9")) return QStringLiteral("Quad9 (9.9.9.9)");
    if (d == QStringLiteral("94.140.14.14")) return QStringLiteral("AdGuard (94.140.14.14)");
    return d.isEmpty() ? QStringLiteral("1.1.1.1") : d;
}

std::optional<QString> decodeBase64Tolerant(const QString& input) {
    QString cleaned = input;
    cleaned.remove(QLatin1Char('\r'));
    cleaned.remove(QLatin1Char('\n'));
    cleaned.remove(QLatin1Char(' '));
    cleaned.remove(QLatin1Char('\t'));
    if (cleaned.isEmpty()) return std::nullopt;

    // Support URL-safe base64
    cleaned.replace(QLatin1Char('-'), QLatin1Char('+'));
    cleaned.replace(QLatin1Char('_'), QLatin1Char('/'));
    while (cleaned.size() % 4 != 0) {
        cleaned.append(QLatin1Char('='));
    }

    const QByteArray raw = cleaned.toUtf8();
    const auto result = QByteArray::fromBase64Encoding(raw, QByteArray::Base64Encoding);
    if (result.decodingStatus != QByteArray::Base64DecodingStatus::Ok || result.decoded.isEmpty()) {
        return std::nullopt;
    }
    return QString::fromUtf8(result.decoded);
}

} // namespace VoidRay::Formatters
