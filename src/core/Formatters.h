#pragma once

#include "core/Models.h"

#include <QString>
#include <optional>

namespace VoidRay::Formatters {

QString normalizeForMatch(const QString& input);
bool isInfoNoticeProfile(const ServerProfile& profile);
QString detectCountryCode(const QString& name, const QString& host);
QString formatExpiryDate(std::optional<qint64> expireTimestampSeconds);
QString formatTimerHms(qint64 durationMs);
QString formatCompactDuration(qint64 durationMs);
QString formatLiveSpeed(qint64 bytesPerSecond);
QString formatBytes(qint64 bytes);
QString formatLatency(std::optional<qint64> latencyMs);
QString formatRelativeTime(std::optional<qint64> timestampMs, qint64 nowMs = 0);
QString extractTransportSummary(const ServerProfile& profile);
QString formatDnsSubtitle(const QString& dnsPrimary);
std::optional<QString> decodeBase64Tolerant(const QString& input);

} // namespace VoidRay::Formatters
