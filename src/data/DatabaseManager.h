#pragma once

#include "core/Models.h"

#include <QList>
#include <QSqlDatabase>
#include <QString>
#include <optional>

namespace VoidRay {

class DatabaseManager {
public:
    explicit DatabaseManager(QString dbPath = QString());
    ~DatabaseManager();

    bool initialize();

    // Profiles
    QList<ServerProfile> getAllProfiles() const;
    std::optional<ServerProfile> getProfileById(const QString& id) const;
    bool upsertProfile(const ServerProfile& profile);
    bool upsertProfiles(const QList<ServerProfile>& profiles);
    bool selectProfile(const QString& id);
    bool setFavorite(const QString& id, bool favorite);
    bool updateLatency(const QString& id, std::optional<qint64> latencyMs);
    bool deleteProfile(const QString& id);
    bool deleteProfilesBySubscription(const QString& subscriptionId);

    // Subscriptions
    QList<Subscription> getAllSubscriptions() const;
    std::optional<Subscription> getSubscriptionById(const QString& id) const;
    bool upsertSubscription(const Subscription& sub);
    bool deleteSubscription(const QString& id);

    // Traffic History
    QList<TrafficRecord> getTrafficRecords(int limit = 200) const;
    bool insertTrafficRecord(const TrafficRecord& record);
    bool clearTrafficHistory();

private:
    QString m_dbPath;
    QString m_connectionName;
    QSqlDatabase m_db;
};

} // namespace VoidRay
