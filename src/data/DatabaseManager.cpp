#include "data/DatabaseManager.h"
#include "core/Constants.h"
#include "core/VoidRayLogger.h"

#include <QDir>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>

namespace VoidRay {

DatabaseManager::DatabaseManager(QString dbPath)
    : m_dbPath(std::move(dbPath))
    , m_connectionName(QStringLiteral("voidray_db_%1").arg(QUuid::createUuid().toString(QUuid::Id128)))
{}

DatabaseManager::~DatabaseManager() {
    if (m_db.isOpen()) {
        m_db.close();
    }
    m_db = QSqlDatabase();
    if (QSqlDatabase::contains(m_connectionName)) {
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool DatabaseManager::initialize() {
    if (m_dbPath.isEmpty()) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
        QDir().mkpath(dataDir);
        m_dbPath = QDir(dataDir).filePath(QString::fromLatin1(Constants::DatabaseFileName));
    }

    m_db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_db.setDatabaseName(m_dbPath);
    if (!m_db.open()) {
        VoidRayLogger::instance().e(QStringLiteral("DB"), QStringLiteral("Failed to open SQLite DB: %1").arg(m_db.lastError().text()));
        return false;
    }

    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
    q.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));

    const bool ok1 = q.exec(QStringLiteral(R"(
        CREATE TABLE IF NOT EXISTS subscriptions (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            url TEXT NOT NULL,
            auto_update INTEGER NOT NULL DEFAULT 1,
            update_interval_hours INTEGER NOT NULL DEFAULT 24,
            last_updated_at INTEGER,
            profile_count INTEGER NOT NULL DEFAULT 0,
            upload_used_bytes INTEGER,
            download_used_bytes INTEGER,
            total_bytes INTEGER,
            expire_timestamp INTEGER,
            created_at INTEGER NOT NULL
        )
    )"));

    const bool ok2 = q.exec(QStringLiteral(R"(
        CREATE TABLE IF NOT EXISTS server_profiles (
            id TEXT PRIMARY KEY,
            name TEXT NOT NULL,
            protocol TEXT NOT NULL,
            server_address TEXT NOT NULL,
            server_port INTEGER NOT NULL,
            engine_type TEXT NOT NULL,
            raw_uri TEXT,
            raw_config TEXT NOT NULL,
            subscription_id TEXT,
            latency_ms INTEGER,
            is_selected INTEGER NOT NULL DEFAULT 0,
            is_favorite INTEGER NOT NULL DEFAULT 0,
            created_at INTEGER NOT NULL,
            updated_at INTEGER NOT NULL
        )
    )"));

    const bool ok3 = q.exec(QStringLiteral(R"(
        CREATE TABLE IF NOT EXISTS traffic_records (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            profile_id TEXT NOT NULL,
            profile_name TEXT NOT NULL,
            engine_type TEXT NOT NULL,
            download_bytes INTEGER NOT NULL,
            upload_bytes INTEGER NOT NULL,
            duration_ms INTEGER NOT NULL,
            started_at_ms INTEGER NOT NULL,
            ended_at_ms INTEGER NOT NULL
        )
    )"));

    return ok1 && ok2 && ok3;
}

static ServerProfile profileFromQuery(const QSqlQuery& q) {
    ServerProfile p;
    p.id = q.value(0).toString();
    p.name = q.value(1).toString();
    p.protocol = protocolFromKey(q.value(2).toString());
    p.serverAddress = q.value(3).toString();
    p.serverPort = q.value(4).toInt();
    p.engineType = engineFromKey(q.value(5).toString());
    p.rawUri = q.value(6).toString();
    p.rawConfig = q.value(7).toString();
    p.subscriptionId = q.value(8).toString();
    if (!q.value(9).isNull()) {
        p.latencyMs = q.value(9).toLongLong();
    }
    p.isSelected = q.value(10).toInt() != 0;
    p.isFavorite = q.value(11).toInt() != 0;
    p.createdAt = q.value(12).toLongLong();
    p.updatedAt = q.value(13).toLongLong();
    return p;
}

QList<ServerProfile> DatabaseManager::getAllProfiles() const {
    QList<ServerProfile> list;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral(
            "SELECT id, name, protocol, server_address, server_port, engine_type, raw_uri, raw_config, "
            "subscription_id, latency_ms, is_selected, is_favorite, created_at, updated_at "
            "FROM server_profiles ORDER BY created_at ASC"))) {
        return list;
    }
    while (q.next()) {
        list.append(profileFromQuery(q));
    }
    return list;
}

std::optional<ServerProfile> DatabaseManager::getProfileById(const QString& id) const {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT id, name, protocol, server_address, server_port, engine_type, raw_uri, raw_config, "
        "subscription_id, latency_ms, is_selected, is_favorite, created_at, updated_at "
        "FROM server_profiles WHERE id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return profileFromQuery(q);
    }
    return std::nullopt;
}

bool DatabaseManager::upsertProfile(const ServerProfile& p) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO server_profiles "
        "(id, name, protocol, server_address, server_port, engine_type, raw_uri, raw_config, "
        "subscription_id, latency_ms, is_selected, is_favorite, created_at, updated_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET "
        "name=excluded.name, protocol=excluded.protocol, server_address=excluded.server_address, "
        "server_port=excluded.server_port, engine_type=excluded.engine_type, raw_uri=excluded.raw_uri, "
        "raw_config=excluded.raw_config, subscription_id=excluded.subscription_id, "
        "latency_ms=excluded.latency_ms, is_selected=excluded.is_selected, is_favorite=excluded.is_favorite, "
        "updated_at=excluded.updated_at"));
    q.addBindValue(p.id);
    q.addBindValue(p.name);
    q.addBindValue(protocolToKey(p.protocol));
    q.addBindValue(p.serverAddress);
    q.addBindValue(p.serverPort);
    q.addBindValue(engineToKey(p.engineType));
    q.addBindValue(p.rawUri.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(p.rawUri));
    q.addBindValue(p.rawConfig);
    q.addBindValue(p.subscriptionId.isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : QVariant(p.subscriptionId));
    q.addBindValue(p.latencyMs.has_value() ? QVariant(*p.latencyMs) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(p.isSelected ? 1 : 0);
    q.addBindValue(p.isFavorite ? 1 : 0);
    q.addBindValue(p.createdAt);
    q.addBindValue(p.updatedAt);
    return q.exec();
}

bool DatabaseManager::upsertProfiles(const QList<ServerProfile>& profiles) {
    if (profiles.isEmpty()) return true;
    m_db.transaction();
    bool ok = true;
    for (const auto& p : profiles) {
        if (!upsertProfile(p)) {
            ok = false;
            break;
        }
    }
    if (ok) {
        m_db.commit();
    } else {
        m_db.rollback();
    }
    return ok;
}

bool DatabaseManager::selectProfile(const QString& id) {
    m_db.transaction();
    QSqlQuery q1(m_db);
    bool ok = q1.exec(QStringLiteral("UPDATE server_profiles SET is_selected = 0"));
    if (ok && !id.isEmpty()) {
        QSqlQuery q2(m_db);
        q2.prepare(QStringLiteral("UPDATE server_profiles SET is_selected = 1 WHERE id = ?"));
        q2.addBindValue(id);
        ok = q2.exec();
    }
    if (ok) m_db.commit();
    else m_db.rollback();
    return ok;
}

bool DatabaseManager::setFavorite(const QString& id, bool favorite) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE server_profiles SET is_favorite = ? WHERE id = ?"));
    q.addBindValue(favorite ? 1 : 0);
    q.addBindValue(id);
    return q.exec();
}

bool DatabaseManager::updateLatency(const QString& id, std::optional<qint64> latencyMs) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("UPDATE server_profiles SET latency_ms = ? WHERE id = ?"));
    q.addBindValue(latencyMs.has_value() ? QVariant(*latencyMs) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(id);
    return q.exec();
}

bool DatabaseManager::deleteProfile(const QString& id) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM server_profiles WHERE id = ?"));
    q.addBindValue(id);
    return q.exec();
}

bool DatabaseManager::deleteProfilesBySubscription(const QString& subscriptionId) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM server_profiles WHERE subscription_id = ?"));
    q.addBindValue(subscriptionId);
    return q.exec();
}

static Subscription subscriptionFromQuery(const QSqlQuery& q) {
    Subscription s;
    s.id = q.value(0).toString();
    s.name = q.value(1).toString();
    s.url = q.value(2).toString();
    s.autoUpdate = q.value(3).toInt() != 0;
    s.updateIntervalHours = q.value(4).toInt();
    if (!q.value(5).isNull()) s.lastUpdatedAt = q.value(5).toLongLong();
    s.profileCount = q.value(6).toInt();
    if (!q.value(7).isNull()) s.uploadUsedBytes = q.value(7).toLongLong();
    if (!q.value(8).isNull()) s.downloadUsedBytes = q.value(8).toLongLong();
    if (!q.value(9).isNull()) s.totalBytes = q.value(9).toLongLong();
    if (!q.value(10).isNull()) s.expireTimestamp = q.value(10).toLongLong();
    s.createdAt = q.value(11).toLongLong();
    return s;
}

QList<Subscription> DatabaseManager::getAllSubscriptions() const {
    QList<Subscription> list;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral(
            "SELECT id, name, url, auto_update, update_interval_hours, last_updated_at, "
            "profile_count, upload_used_bytes, download_used_bytes, total_bytes, expire_timestamp, created_at "
            "FROM subscriptions ORDER BY created_at DESC"))) {
        return list;
    }
    while (q.next()) {
        list.append(subscriptionFromQuery(q));
    }
    return list;
}

std::optional<Subscription> DatabaseManager::getSubscriptionById(const QString& id) const {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT id, name, url, auto_update, update_interval_hours, last_updated_at, "
        "profile_count, upload_used_bytes, download_used_bytes, total_bytes, expire_timestamp, created_at "
        "FROM subscriptions WHERE id = ?"));
    q.addBindValue(id);
    if (q.exec() && q.next()) {
        return subscriptionFromQuery(q);
    }
    return std::nullopt;
}

bool DatabaseManager::upsertSubscription(const Subscription& s) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO subscriptions "
        "(id, name, url, auto_update, update_interval_hours, last_updated_at, profile_count, "
        "upload_used_bytes, download_used_bytes, total_bytes, expire_timestamp, created_at) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) "
        "ON CONFLICT(id) DO UPDATE SET "
        "name=excluded.name, url=excluded.url, auto_update=excluded.auto_update, "
        "update_interval_hours=excluded.update_interval_hours, last_updated_at=excluded.last_updated_at, "
        "profile_count=excluded.profile_count, upload_used_bytes=excluded.upload_used_bytes, "
        "download_used_bytes=excluded.download_used_bytes, total_bytes=excluded.total_bytes, "
        "expire_timestamp=excluded.expire_timestamp"));
    q.addBindValue(s.id);
    q.addBindValue(s.name);
    q.addBindValue(s.url);
    q.addBindValue(s.autoUpdate ? 1 : 0);
    q.addBindValue(s.updateIntervalHours);
    q.addBindValue(s.lastUpdatedAt.has_value() ? QVariant(*s.lastUpdatedAt) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(s.profileCount);
    q.addBindValue(s.uploadUsedBytes.has_value() ? QVariant(*s.uploadUsedBytes) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(s.downloadUsedBytes.has_value() ? QVariant(*s.downloadUsedBytes) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(s.totalBytes.has_value() ? QVariant(*s.totalBytes) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(s.expireTimestamp.has_value() ? QVariant(*s.expireTimestamp) : QVariant(QMetaType(QMetaType::LongLong)));
    q.addBindValue(s.createdAt);
    return q.exec();
}

bool DatabaseManager::deleteSubscription(const QString& id) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral("DELETE FROM subscriptions WHERE id = ?"));
    q.addBindValue(id);
    return q.exec();
}

QList<TrafficRecord> DatabaseManager::getTrafficRecords(int limit) const {
    QList<TrafficRecord> list;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT id, profile_id, profile_name, engine_type, download_bytes, upload_bytes, "
        "duration_ms, started_at_ms, ended_at_ms "
        "FROM traffic_records ORDER BY ended_at_ms DESC LIMIT ?"));
    q.addBindValue(limit);
    if (!q.exec()) return list;
    while (q.next()) {
        TrafficRecord r;
        r.id = q.value(0).toLongLong();
        r.profileId = q.value(1).toString();
        r.profileName = q.value(2).toString();
        r.engineType = engineFromKey(q.value(3).toString());
        r.downloadBytes = q.value(4).toLongLong();
        r.uploadBytes = q.value(5).toLongLong();
        r.durationMs = q.value(6).toLongLong();
        r.startedAtMs = q.value(7).toLongLong();
        r.endedAtMs = q.value(8).toLongLong();
        list.append(r);
    }
    return list;
}

bool DatabaseManager::insertTrafficRecord(const TrafficRecord& r) {
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO traffic_records "
        "(profile_id, profile_name, engine_type, download_bytes, upload_bytes, duration_ms, started_at_ms, ended_at_ms) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
    q.addBindValue(r.profileId);
    q.addBindValue(r.profileName);
    q.addBindValue(engineToKey(r.engineType));
    q.addBindValue(r.downloadBytes);
    q.addBindValue(r.uploadBytes);
    q.addBindValue(r.durationMs);
    q.addBindValue(r.startedAtMs);
    q.addBindValue(r.endedAtMs);
    return q.exec();
}

bool DatabaseManager::clearTrafficHistory() {
    QSqlQuery q(m_db);
    return q.exec(QStringLiteral("DELETE FROM traffic_records"));
}

} // namespace VoidRay
