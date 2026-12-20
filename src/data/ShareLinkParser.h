#pragma once

#include "core/Models.h"

#include <QMap>
#include <QString>
#include <optional>

namespace VoidRay {

struct ParseResult {
    bool ok = false;
    ProxyOutbound outbound;
    QString error;

    static ParseResult success(ProxyOutbound o) { return {true, std::move(o), {}}; }
    static ParseResult failure(QString err) { return {false, {}, std::move(err)}; }
};

class ShareLinkParser {
public:
    static bool isShareLink(const QString& line);
    static ParseResult parse(const QString& rawLink);

private:
    struct ParsedUri {
        QString userInfo;
        bool hasUserInfo = false;
        QString host;
        int port = 0;
        QMap<QString, QString> queryParams;
        QString fragment;
    };

    static ParseResult parseVless(const QString& rawUri);
    static ParseResult parseVmess(const QString& rawUri);
    static ParseResult parseTrojan(const QString& rawUri);
    static ParseResult parseShadowsocks(const QString& rawUri);
    static ParseResult parseHysteria2(const QString& rawUri);
    static ParseResult parseTuic(const QString& rawUri);
    static ParseResult parseWireGuard(const QString& rawUri);
    static ParseResult parseSocksOrHttp(const QString& rawUri, ProxyProtocol protocol);

    static std::optional<ParsedUri> parseStandardUri(const QString& rawUri);
    static std::optional<QPair<QString, int>> splitHostPort(const QString& hostPort);
    static QMap<QString, QString> parseQuery(const QString& query);
    static QString urlDecode(const QString& value);
    static QStringList splitCommaList(const QString& value);
    static bool isTruthy(const QString& value);
};

} // namespace VoidRay
