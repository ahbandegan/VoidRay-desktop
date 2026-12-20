#pragma once

#include <QMap>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <functional>
#include <optional>

namespace VoidRay {

struct SubscriptionFetchResponse {
    bool ok = false;
    QString error;
    QString body;
    QString profileTitle;
    std::optional<int> updateIntervalHours;
    std::optional<qint64> uploadUsedBytes;
    std::optional<qint64> downloadUsedBytes;
    std::optional<qint64> totalBytes;
    std::optional<qint64> expireTimestamp;
};

class SubscriptionFetcher : public QObject {
    Q_OBJECT
public:
    explicit SubscriptionFetcher(QObject* parent = nullptr);

    void fetch(const QString& subscriptionUrl, std::function<void(SubscriptionFetchResponse)> callback);

    static QMap<QString, qint64> parseUserInfoHeader(const QString& header);
    static QString decodeProfileTitle(const QString& header);

private:
    QNetworkAccessManager m_nam;
};

} // namespace VoidRay
