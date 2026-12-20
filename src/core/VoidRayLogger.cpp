#include "core/VoidRayLogger.h"
#include "core/Constants.h"

#include <QDateTime>
#include <QRegularExpression>

namespace VoidRay {

QString LogEntry::levelName() const {
    switch (level) {
    case LogLevel::Debug: return QStringLiteral("DEBUG");
    case LogLevel::Info: return QStringLiteral("INFO");
    case LogLevel::Warn: return QStringLiteral("WARN");
    case LogLevel::Error: return QStringLiteral("ERROR");
    }
    return QStringLiteral("INFO");
}

QVariantMap LogEntry::toVariantMap() const {
    QVariantMap m;
    const QString timeStr = QDateTime::fromMSecsSinceEpoch(timestampMs).toString(QStringLiteral("HH:mm:ss"));
    m[QStringLiteral("timestamp")] = timeStr;
    m[QStringLiteral("level")] = levelName();
    m[QStringLiteral("tag")] = tag;
    m[QStringLiteral("message")] = message;
    m[QStringLiteral("formatted")] = QStringLiteral("%1 [%2] %3: %4")
        .arg(timeStr, levelName(), tag, message);
    return m;
}

VoidRayLogger::VoidRayLogger(QObject* parent) : QObject(parent) {}

VoidRayLogger& VoidRayLogger::instance() {
    static VoidRayLogger logger;
    return logger;
}

QString VoidRayLogger::sanitize(const QString& raw) {
    if (raw.trimmed().isEmpty()) return raw;

    static const QRegularExpression kProxyUriRegex(
        QStringLiteral("(vless|vmess|trojan|ss|hy2|hysteria2|tuic|wireguard|wg)://[^\\s\"']+"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kSubUrlRegex(
        QStringLiteral("https?://[^\\s\"']*(sub|subscribe|token|key=)[^\\s\"']*"),
        QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression kUuidRegex(
        QStringLiteral("[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}"));
    static const QRegularExpression kSecretKvRegex(
        QStringLiteral("(password|passwd|secret|token|private_?key|public_?key|pbk|sid|short_?id|uuid|auth|authorization|cookie)\\s*[:=]\\s*[\"']?([^\"'\\s,&}]+)[\"']?"),
        QRegularExpression::CaseInsensitiveOption);

    QString result = raw;
    result.replace(kProxyUriRegex, QStringLiteral("\\1://[REDACTED]"));
    result.replace(kSubUrlRegex, QStringLiteral("[REDACTED_URL]"));
    result.replace(kUuidRegex, QStringLiteral("[REDACTED_UUID]"));
    result.replace(kSecretKvRegex, QStringLiteral("\\1=[REDACTED]"));
    return result;
}

void VoidRayLogger::setMinLevel(LogLevelPreference pref) {
    QMutexLocker locker(&m_mutex);
    switch (pref) {
    case LogLevelPreference::Debug: m_minLevel = LogLevel::Debug; break;
    case LogLevelPreference::Info: m_minLevel = LogLevel::Info; break;
    case LogLevelPreference::Warn: m_minLevel = LogLevel::Warn; break;
    case LogLevelPreference::Error: m_minLevel = LogLevel::Error; break;
    }
}

LogLevel VoidRayLogger::minLevel() const {
    QMutexLocker locker(&m_mutex);
    return m_minLevel;
}

void VoidRayLogger::d(const QString& tag, const QString& message) {
    log(LogLevel::Debug, tag, message);
}

void VoidRayLogger::i(const QString& tag, const QString& message) {
    log(LogLevel::Info, tag, message);
}

void VoidRayLogger::w(const QString& tag, const QString& message) {
    log(LogLevel::Warn, tag, message);
}

void VoidRayLogger::e(const QString& tag, const QString& message) {
    log(LogLevel::Error, tag, message);
}

void VoidRayLogger::clear() {
    {
        QMutexLocker locker(&m_mutex);
        m_buffer.clear();
    }
    emit logsChanged();
}

void VoidRayLogger::log(LogLevel level, const QString& tag, const QString& message) {
    {
        QMutexLocker locker(&m_mutex);
        if (static_cast<int>(level) < static_cast<int>(m_minLevel)) {
            return;
        }
        LogEntry entry;
        entry.timestampMs = QDateTime::currentMSecsSinceEpoch();
        entry.level = level;
        entry.tag = tag;
        entry.message = sanitize(message);

        while (static_cast<int>(m_buffer.size()) >= Constants::MaxLogEntries) {
            m_buffer.pop_front();
        }
        m_buffer.push_back(std::move(entry));
    }
    emit logsChanged();
}

QVariantList VoidRayLogger::entriesVariantList() const {
    QMutexLocker locker(&m_mutex);
    QVariantList list;
    list.reserve(static_cast<int>(m_buffer.size()));
    // Most recent first (matches Android logs.asReversed())
    for (auto it = m_buffer.rbegin(); it != m_buffer.rend(); ++it) {
        list.append(it->toVariantMap());
    }
    return list;
}

QString VoidRayLogger::formatAllForClipboard() const {
    QMutexLocker locker(&m_mutex);
    QStringList lines;
    lines.reserve(static_cast<int>(m_buffer.size()));
    for (const auto& entry : m_buffer) {
        const QString ts = QDateTime::fromMSecsSinceEpoch(entry.timestampMs).toString(QStringLiteral("HH:mm:ss"));
        lines.append(QStringLiteral("[%1] %2/%3: %4").arg(ts, entry.levelName(), entry.tag, entry.message));
    }
    return lines.join(QLatin1Char('\n'));
}

int VoidRayLogger::count() const {
    QMutexLocker locker(&m_mutex);
    return static_cast<int>(m_buffer.size());
}

} // namespace VoidRay
