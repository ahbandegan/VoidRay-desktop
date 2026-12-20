#pragma once

#include "core/Models.h"

#include <QJsonObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <optional>

namespace VoidRay {

struct DecodedProfilesBatch {
    bool ok = false;
    QList<ServerProfile> profiles;
    int skippedCount = 0;
    QStringList warnings;
    QString error;
};

class SubscriptionDecoder {
public:
    static DecodedProfilesBatch decode(
        const QString& rawText,
        VpnEngineType targetEngine,
        const QString& subscriptionId = QString(),
        const QString& fallbackName = QString());

    static std::optional<VpnEngineType> detectJsonEngineType(const QJsonObject& root);

private:
    static DecodedProfilesBatch decodeRawJsonConfig(
        const QString& jsonText,
        VpnEngineType defaultEngine,
        const QString& subscriptionId,
        const QString& fallbackName);

    static QList<ServerProfile> splitMultiOutboundSingBoxJson(
        const QJsonObject& root,
        const QString& subscriptionId);

    static ProxyProtocol mapSingBoxOutboundProtocol(const QString& type);
    static QPair<QString, int> extractPrimaryServerHostPort(const QJsonObject& root);
    static bool containsShareLink(const QString& text);
};

} // namespace VoidRay
