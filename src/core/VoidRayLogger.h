#pragma once

#include "core/Models.h"

#include <QMutex>
#include <QObject>
#include <QVariantList>
#include <deque>

namespace VoidRay {

enum class LogLevel {
    Debug = 0,
    Info = 1,
    Warn = 2,
    Error = 3
};

struct LogEntry {
    qint64 timestampMs = 0;
    LogLevel level = LogLevel::Info;
    QString tag;
    QString message;

    QVariantMap toVariantMap() const;
    QString levelName() const;
};

class VoidRayLogger : public QObject {
    Q_OBJECT
public:
    static VoidRayLogger& instance();

    static QString sanitize(const QString& raw);

    void setMinLevel(LogLevelPreference pref);
    LogLevel minLevel() const;

    void d(const QString& tag, const QString& message);
    void i(const QString& tag, const QString& message);
    void w(const QString& tag, const QString& message);
    void e(const QString& tag, const QString& message);
    void clear();

    QVariantList entriesVariantList() const;
    QString formatAllForClipboard() const;
    int count() const;

signals:
    void logsChanged();

private:
    explicit VoidRayLogger(QObject* parent = nullptr);
    void log(LogLevel level, const QString& tag, const QString& message);

    mutable QMutex m_mutex;
    LogLevel m_minLevel = LogLevel::Info;
    std::deque<LogEntry> m_buffer;
};

} // namespace VoidRay
