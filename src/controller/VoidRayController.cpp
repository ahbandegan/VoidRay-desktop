#include "controller/VoidRayController.h"
#include "core/Constants.h"
#include "core/Formatters.h"
#include "core/VoidRayLogger.h"
#include "data/SubscriptionDecoder.h"

#include <QClipboard>
#include <QDate>
#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QPointer>
#include <QSysInfo>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <memory>

namespace VoidRay {

static const QString kManualFilterId = QStringLiteral("__manual__");

VoidRayController::VoidRayController(QObject* parent) : QObject(parent) {
    connect(&VoidRayLogger::instance(), &VoidRayLogger::logsChanged, this, &VoidRayController::logsChanged);

    connect(&m_engine, &CoreProcessManager::stateChanged, this, [this](ConnectionStateKind state, const QString& err) {
        if (state == ConnectionStateKind::Connected) {
            m_durationTimer.start();
        } else {
            m_durationTimer.stop();
        }
        emit connectionStateChanged();
        rebuildStatsCaches();
        emit statsChanged();
        if (state == ConnectionStateKind::Error && !err.isEmpty()) {
            emit toastMessage(err);
        }
    });

    connect(&m_engine, &CoreProcessManager::statsUpdated, this, [this](const VpnStatistics&) {
        rebuildStatsCaches();
        emit statsChanged();
    });

    connect(&m_engine, &CoreProcessManager::sessionRecorded, this, [this](const TrafficRecord& rec) {
        m_db.insertTrafficRecord(rec);
        m_allSessions = m_db.getTrafficRecords(200);
        rebuildStatsCaches();
        emit statsChanged();
    });

    connect(&m_engine, &CoreProcessManager::tunCapabilityChanged, this, [this]() {
        m_tunCapabilityGranted = CoreProcessManager::hasTunCapability(m_settings.selectedEngine, m_settings);
        emit coreStatusChanged();
    });

    connect(&m_engine, &CoreProcessManager::tunElevationNeedsPassword, this, [this](const QString& reason) {
        emit tunPermissionPromptRequested(true, reason, true);
    });

    connect(&m_coreInstaller, &CoreInstaller::stateChanged, this, &VoidRayController::coreInstallChanged);
    connect(&m_coreInstaller, &CoreInstaller::coreInstalled, this, [this](VpnEngineType, const QString&, const QString&) {
        refreshCoreVersion();
        emit coreStatusChanged();
        emit settingsChanged();
    });
    connect(&m_coreInstaller, &CoreInstaller::allFinished, this, [this](bool success, const QString& message) {
        refreshCoreVersion();
        emit coreStatusChanged();
        emit settingsChanged();
        emit coreInstallChanged();
        emit coreInstallFinished(success, message);
        if (!message.isEmpty()) {
            emit toastMessage(message);
        }
    });

    m_durationTimer.setInterval(1000);
    connect(&m_durationTimer, &QTimer::timeout, this, [this]() {
        if (isConnected()) {
            emit statsChanged();
        }
    });
}

bool VoidRayController::initialize() {
    m_settings = m_settingsStore.load();
    VoidRayLogger::instance().setMinLevel(m_settings.logLevel);

    m_dbReady = m_db.initialize();
    refreshCoreVersion();

    if (!m_dbReady) {
        VoidRayLogger::instance().e(
            QStringLiteral("App"),
            QStringLiteral("SQLite database failed to initialize; profiles cannot be saved"));
        emit coreStatusChanged();
        emit settingsChanged();
        return false;
    }

    reloadAllData();

    VoidRayLogger::instance().i(
        QStringLiteral("App"),
        QStringLiteral("VoidRay Desktop v%1 ready (%2)").arg(appVersionText(), m_coreVersionText));

    if (m_settings.autoConnectOnLaunch && hasSelectedProfile()) {
        QTimer::singleShot(400, this, &VoidRayController::connectVpn);
    }

    if (!m_hasAutoUpdatedSubs && !m_allProfiles.isEmpty() && !m_allSubscriptions.isEmpty()) {
        m_hasAutoUpdatedSubs = true;
        QTimer::singleShot(500, this, [this]() {
            updateAllSubscriptions(true);
        });
    }
    return true;
}

void VoidRayController::reloadAllData() {
    m_allProfiles = m_db.getAllProfiles();
    m_allSubscriptions = m_db.getAllSubscriptions();
    m_allSessions = m_db.getTrafficRecords(200);
    ensureValidSelection();
    rebuildProfileCaches();
    rebuildStatsCaches();
    emit profilesChanged();
    emit statsChanged();
}

void VoidRayController::ensureValidSelection() {
    bool hasSelected = false;
    for (const auto& p : m_allProfiles) {
        if (p.isSelected) {
            hasSelected = true;
            break;
        }
    }
    if (!hasSelected) {
        for (auto& p : m_allProfiles) {
            if (!Formatters::isInfoNoticeProfile(p)) {
                m_db.selectProfile(p.id);
                p.isSelected = true;
                break;
            }
        }
    }
}

void VoidRayController::rebuildProfileCaches() {
    m_cachedProfiles.clear();
    m_cachedNoticeProfiles.clear();
    m_cachedSubscriptions.clear();
    m_cachedSelectedProfile.clear();
    m_connectableCount = 0;

    // Subscriptions
    for (const auto& sub : m_allSubscriptions) {
        const bool refreshing = m_refreshingSubIds.contains(sub.id);
        const bool selectedFilter = (m_selectedSubscriptionId == sub.id);
        m_cachedSubscriptions.append(sub.toVariantMap(refreshing, selectedFilter));
    }

    const QString normQuery = Formatters::normalizeForMatch(m_searchQuery.trimmed());

    QList<ServerProfile> filtered;
    for (const auto& p : m_allProfiles) {
        if (p.isSelected) {
            m_cachedSelectedProfile = p.toVariantMap(m_testingProfileIds.contains(p.id));
        }

        if (Formatters::isInfoNoticeProfile(p)) {
            if (m_selectedSubscriptionId.isEmpty() || p.subscriptionId == m_selectedSubscriptionId) {
                m_cachedNoticeProfiles.append(p.toVariantMap(false));
            }
            continue;
        }
        m_connectableCount++;

        // Subscription filter
        if (!m_selectedSubscriptionId.isEmpty()) {
            if (m_selectedSubscriptionId == kManualFilterId) {
                if (!p.subscriptionId.isEmpty()) continue;
            } else if (p.subscriptionId != m_selectedSubscriptionId) {
                continue;
            }
        }

        // Search filter (NFKD-normalized)
        if (!normQuery.isEmpty()) {
            const QString hay = Formatters::normalizeForMatch(
                p.name + QLatin1Char(' ') + p.serverAddress + QLatin1Char(' ') + protocolDisplayName(p.protocol) + QLatin1Char(' ') + Formatters::detectCountryCode(p.name, p.serverAddress));
            if (!hay.contains(normQuery)) continue;
        }

        filtered.append(p);
    }

    // Sort: Favorites pinned first, then Fastest Ping or default order
    std::stable_sort(filtered.begin(), filtered.end(), [this](const ServerProfile& a, const ServerProfile& b) {
        if (a.isFavorite != b.isFavorite) return a.isFavorite > b.isFavorite;
        if (m_sortMode == ProfileSortMode::FastestPing) {
            auto rank = [](const ServerProfile& p) -> qint64 {
                if (!p.latencyMs.has_value()) return 1000000LL;
                if (*p.latencyMs < 0) return 2000000LL;
                return *p.latencyMs;
            };
            const qint64 ra = rank(a);
            const qint64 rb = rank(b);
            if (ra != rb) return ra < rb;
        }
        return false;
    });

    for (const auto& p : filtered) {
        m_cachedProfiles.append(p.toVariantMap(m_testingProfileIds.contains(p.id)));
    }
}

void VoidRayController::rebuildStatsCaches() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QDate today = QDate::currentDate();
    const qint64 todayStartMs = QDateTime(today, QTime(0, 0, 0)).toMSecsSinceEpoch();

    const VpnStatistics live = m_engine.statistics();

    // Today's traffic
    qint64 todayRecorded = 0;
    for (const auto& rec : m_allSessions) {
        if (rec.endedAtMs >= todayStartMs) {
            todayRecorded += rec.totalBytes();
        }
    }
    m_todayTrafficBytes = todayRecorded + live.downloadBytes + live.uploadBytes;

    // Range cutoff
    qint64 cutoffMs = 0;
    if (m_statsRange == StatsTimeRange::SevenDays) {
        cutoffMs = QDateTime(today.addDays(-6), QTime(0, 0, 0)).toMSecsSinceEpoch();
    } else if (m_statsRange == StatsTimeRange::ThirtyDays) {
        cutoffMs = QDateTime(today.addDays(-29), QTime(0, 0, 0)).toMSecsSinceEpoch();
    }

    qint64 recDown = 0;
    qint64 recUp = 0;
    qint64 recDur = 0;
    m_cachedRecentSessions.clear();
    for (const auto& rec : m_allSessions) {
        if (cutoffMs > 0 && rec.endedAtMs < cutoffMs) continue;
        recDown += rec.downloadBytes;
        recUp += rec.uploadBytes;
        recDur += rec.durationMs;
        if (m_cachedRecentSessions.size() < 10) {
            m_cachedRecentSessions.append(rec.toVariantMap());
        }
    }

    const qint64 liveDur = isConnected()
        ? std::max(live.connectedDurationMs, std::max<qint64>(0, now - m_engine.connectedSinceMs()))
        : 0;
    m_statsTotalDown = recDown + live.downloadBytes;
    m_statsTotalUp = recUp + live.uploadBytes;
    m_statsPeriodDurationMs = recDur + liveDur;

    // 7-day bars
    struct BarRaw {
        QString label;
        qint64 down;
        qint64 up;
        bool isToday;
    };
    QList<BarRaw> bars;
    qint64 maxBytes = 1;
    const QLocale enLocale(QLocale::English, QLocale::UnitedStates);
    for (int daysAgo = 6; daysAgo >= 0; --daysAgo) {
        const QDate d = today.addDays(-daysAgo);
        const qint64 startMs = QDateTime(d, QTime(0, 0, 0)).toMSecsSinceEpoch();
        const qint64 endMs = QDateTime(d.addDays(1), QTime(0, 0, 0)).toMSecsSinceEpoch();
        const bool isTodayBar = (daysAgo == 0);
        qint64 down = isTodayBar ? live.downloadBytes : 0;
        qint64 up = isTodayBar ? live.uploadBytes : 0;
        for (const auto& rec : m_allSessions) {
            if (rec.endedAtMs >= startMs && rec.endedAtMs < endMs) {
                down += rec.downloadBytes;
                up += rec.uploadBytes;
            }
        }
        maxBytes = std::max({maxBytes, down, up});
        bars.append({enLocale.toString(d, QStringLiteral("ddd")), down, up, isTodayBar});
    }

    m_cachedDailyBars.clear();
    for (const auto& b : bars) {
        QVariantMap m;
        m[QStringLiteral("dayLabel")] = b.label;
        m[QStringLiteral("downloadBytes")] = b.down;
        m[QStringLiteral("uploadBytes")] = b.up;
        m[QStringLiteral("downFraction")] = b.down > 0 ? std::clamp(static_cast<double>(b.down) / static_cast<double>(maxBytes), 0.0, 1.0) : 0.0;
        m[QStringLiteral("upFraction")] = b.up > 0 ? std::clamp(static_cast<double>(b.up) / static_cast<double>(maxBytes), 0.0, 1.0) : 0.0;
        m[QStringLiteral("isToday")] = b.isToday;
        m_cachedDailyBars.append(m);
    }
}

void VoidRayController::refreshCoreVersion() {
    m_singBoxResolvedPath = CoreProcessManager::resolveCoreBinary(VpnEngineType::SingBox, m_settings);
    m_xrayResolvedPath = CoreProcessManager::resolveCoreBinary(VpnEngineType::Xray, m_settings);
    m_singBoxVersionText = CoreProcessManager::queryCoreVersion(VpnEngineType::SingBox, m_settings);
    m_xrayVersionText = CoreProcessManager::queryCoreVersion(VpnEngineType::Xray, m_settings);
    m_coreVersionText = m_settings.selectedEngine == VpnEngineType::SingBox
        ? m_singBoxVersionText
        : m_xrayVersionText;
    m_tunCapabilityGranted = CoreProcessManager::hasTunCapability(m_settings.selectedEngine, m_settings);
}

bool VoidRayController::activeCoreInstalled() const {
    return m_settings.selectedEngine == VpnEngineType::SingBox
        ? singBoxInstalled()
        : xrayInstalled();
}

// =============================================================================
// Property Getters
// =============================================================================

QString VoidRayController::connectionState() const {
    switch (m_engine.state()) {
    case ConnectionStateKind::Disconnected: return QStringLiteral("disconnected");
    case ConnectionStateKind::Preparing: return QStringLiteral("preparing");
    case ConnectionStateKind::Connecting: return QStringLiteral("connecting");
    case ConnectionStateKind::Connected: return QStringLiteral("connected");
    case ConnectionStateKind::Reconnecting: return QStringLiteral("reconnecting");
    case ConnectionStateKind::Disconnecting: return QStringLiteral("disconnecting");
    case ConnectionStateKind::Error: return QStringLiteral("error");
    }
    return QStringLiteral("disconnected");
}

QString VoidRayController::connectionError() const { return m_engine.errorMessage(); }
bool VoidRayController::isConnected() const { return m_engine.state() == ConnectionStateKind::Connected; }

bool VoidRayController::isTransitioning() const {
    const auto s = m_engine.state();
    return s == ConnectionStateKind::Preparing || s == ConnectionStateKind::Connecting ||
           s == ConnectionStateKind::Reconnecting || s == ConnectionStateKind::Disconnecting;
}

QString VoidRayController::durationText() const {
    if (!isConnected()) return QStringLiteral("00:00:00");
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 live = m_engine.connectedSinceMs() > 0 ? std::max<qint64>(0, now - m_engine.connectedSinceMs()) : 0;
    return Formatters::formatTimerHms(std::max(live, m_engine.statistics().connectedDurationMs));
}

QString VoidRayController::downloadSpeedText() const {
    return Formatters::formatLiveSpeed(isConnected() ? m_engine.statistics().downloadSpeedBytesPerSec : 0);
}

QString VoidRayController::uploadSpeedText() const {
    return Formatters::formatLiveSpeed(isConnected() ? m_engine.statistics().uploadSpeedBytesPerSec : 0);
}

QString VoidRayController::todayTrafficText() const {
    return Formatters::formatBytes(m_todayTrafficBytes);
}

QVariantMap VoidRayController::selectedProfile() const { return m_cachedSelectedProfile; }
bool VoidRayController::hasSelectedProfile() const { return !m_cachedSelectedProfile.isEmpty(); }
int VoidRayController::totalProfileCount() const { return m_allProfiles.size(); }
int VoidRayController::totalConnectableCount() const { return m_connectableCount; }

QString VoidRayController::sortMode() const {
    return m_sortMode == ProfileSortMode::FastestPing ? QStringLiteral("fastest") : QStringLiteral("default");
}

QString VoidRayController::sortModeLabel() const {
    return m_sortMode == ProfileSortMode::FastestPing ? QStringLiteral("Fastest Ping") : QStringLiteral("Default");
}

QString VoidRayController::selectedEngine() const { return engineToKey(m_settings.selectedEngine); }
QString VoidRayController::proxyMode() const { return proxyModeToKey(m_settings.proxyMode); }

QString VoidRayController::proxyModeLabel() const {
    switch (m_settings.proxyMode) {
    case ProxyMode::SystemProxy: return QStringLiteral("Proxy Mode");
    case ProxyMode::Tun: return QStringLiteral("TUN Mode");
    case ProxyMode::LocalOnly: return QStringLiteral("Local Only");
    }
    return QStringLiteral("Proxy Mode");
}

QString VoidRayController::dnsSubtitle() const { return Formatters::formatDnsSubtitle(m_settings.dnsPrimary); }
QString VoidRayController::routingMode() const { return routingModeToKey(m_settings.routingMode); }
QString VoidRayController::logLevel() const { return logLevelToKey(m_settings.logLevel); }
QString VoidRayController::appVersionText() const { return QStringLiteral(VOIDRAY_APP_VERSION); }
QString VoidRayController::osInfoText() const { return QStringLiteral("%1 (%2)").arg(QSysInfo::prettyProductName(), QSysInfo::currentCpuArchitecture()); }
bool VoidRayController::isWindows() const {
#ifdef Q_OS_WIN
    return true;
#else
    return false;
#endif
}
QVariantList VoidRayController::logs() const { return VoidRayLogger::instance().entriesVariantList(); }
int VoidRayController::logCount() const { return VoidRayLogger::instance().count(); }

QString VoidRayController::statsRangeLabel() const {
    switch (m_statsRange) {
    case StatsTimeRange::SevenDays: return QStringLiteral("7 Days");
    case StatsTimeRange::ThirtyDays: return QStringLiteral("30 Days");
    case StatsTimeRange::AllTime: return QStringLiteral("All Time");
    }
    return QStringLiteral("7 Days");
}

QString VoidRayController::statsRangeSubtitle() const {
    switch (m_statsRange) {
    case StatsTimeRange::SevenDays: return QStringLiteral("Past 7 days");
    case StatsTimeRange::ThirtyDays: return QStringLiteral("Past 30 days");
    case StatsTimeRange::AllTime: return QStringLiteral("All recorded sessions");
    }
    return QStringLiteral("Past 7 days");
}

QString VoidRayController::statsTotalDownloadText() const { return Formatters::formatBytes(m_statsTotalDown); }
QString VoidRayController::statsTotalUploadText() const { return Formatters::formatBytes(m_statsTotalUp); }
QString VoidRayController::statsCombinedBytesText() const { return Formatters::formatBytes(m_statsTotalDown + m_statsTotalUp); }
QString VoidRayController::statsPeriodDurationText() const { return Formatters::formatCompactDuration(m_statsPeriodDurationMs); }

// =============================================================================
// Actions
// =============================================================================

void VoidRayController::setSearchQuery(const QString& query) {
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    rebuildProfileCaches();
    emit filterChanged();
    emit profilesChanged();
}

void VoidRayController::setSelectedSubscriptionId(const QString& subId) {
    if (m_selectedSubscriptionId == subId) return;
    m_selectedSubscriptionId = subId;
    rebuildProfileCaches();
    emit filterChanged();
    emit profilesChanged();
}

void VoidRayController::toggleSortMode() {
    m_sortMode = (m_sortMode == ProfileSortMode::Default)
        ? ProfileSortMode::FastestPing
        : ProfileSortMode::Default;
    rebuildProfileCaches();
    emit filterChanged();
    emit profilesChanged();
}

void VoidRayController::toggleConnection() {
    if (isConnected() || isTransitioning()) {
        disconnectVpn();
    } else {
        connectVpn();
    }
}

void VoidRayController::connectVpn() {
    refreshCoreVersion();
    emit coreStatusChanged();
    if (!activeCoreInstalled()) {
        emit coreInstallPromptRequested(engineToKey(m_settings.selectedEngine), QStringLiteral("connect"));
        return;
    }

    std::optional<ServerProfile> selected;
    for (const auto& p : m_allProfiles) {
        if (p.isSelected) {
            selected = p;
            break;
        }
    }
    if (!selected.has_value()) {
        emit toastMessage(m_allProfiles.isEmpty()
            ? QStringLiteral("Import a profile to connect")
            : QStringLiteral("Select a profile first"));
        emit navigateToProfilesRequested();
        return;
    }

#if defined(Q_OS_LINUX) || defined(Q_OS_WIN)
    if (m_settings.proxyMode == ProxyMode::Tun && !m_tunCapabilityGranted) {
        emit tunPermissionPromptRequested(false, QString(), true);
        return;
    }
#endif

    m_engine.connectProfile(*selected, m_settings);
}

void VoidRayController::proceedConnectWithTun(const QString& sudoPassword) {
#ifdef Q_OS_WIN
    Q_UNUSED(sudoPassword);
    grantTunPermission();
#else
    std::optional<ServerProfile> selected;
    for (const auto& p : m_allProfiles) {
        if (p.isSelected) {
            selected = p;
            break;
        }
    }
    if (!selected.has_value()) return;
    m_engine.connectProfile(*selected, m_settings, sudoPassword);
#endif
}

void VoidRayController::disconnectVpn() {
    m_engine.disconnectVpn();
}

void VoidRayController::importSmart(const QString& rawText, const QString& fallbackName) {
    if (!m_dbReady) {
        emit toastMessage(QStringLiteral("Database unavailable — check Settings > Logs"));
        return;
    }

    QString cleaned = rawText;
    while (cleaned.startsWith(QChar(0xFEFF))) {
        cleaned.remove(0, 1);
    }
    const QString trimmed = cleaned.trimmed();
    if (trimmed.isEmpty()) {
        emit toastMessage(QStringLiteral("Import content is empty"));
        return;
    }

    // Detect single-line remote subscription URL (http:// or https://)
    if (!trimmed.contains(QLatin1Char('\n')) &&
        (trimmed.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive) ||
         trimmed.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive))) {
        const QUrl u(trimmed);
        const bool isHttpProxyLink = trimmed.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) &&
            !u.userInfo().isEmpty() &&
            (u.path().isEmpty() || u.path() == QStringLiteral("/")) &&
            !u.hasQuery();
        if (!isHttpProxyLink && !u.host().isEmpty()) {
            const QString fragmentName = u.fragment(QUrl::FullyDecoded).trimmed();
            const QString defaultName = !fallbackName.trimmed().isEmpty()
                ? fallbackName.trimmed()
                : (!fragmentName.isEmpty() ? fragmentName : u.host());
            addSubscription(defaultName, trimmed, true);
            return;
        }
    }

    const DecodedProfilesBatch batch = SubscriptionDecoder::decode(
        trimmed, m_settings.selectedEngine, QString(), fallbackName.trimmed());
    if (!batch.ok) {
        VoidRayLogger::instance().w(QStringLiteral("Import"), batch.error);
        emit toastMessage(batch.error);
        return;
    }

    if (!m_db.upsertProfiles(batch.profiles)) {
        VoidRayLogger::instance().e(QStringLiteral("Import"), QStringLiteral("Failed to write imported profiles to database"));
        emit toastMessage(QStringLiteral("Failed to save imported profile(s) to database"));
        return;
    }
    VoidRayLogger::instance().i(QStringLiteral("Import"), QStringLiteral("Imported %1 profile(s)").arg(batch.profiles.size()));
    reloadAllData();
    emit toastMessage(batch.profiles.size() == 1
        ? QStringLiteral("Imported '%1'").arg(batch.profiles.first().name)
        : QStringLiteral("Imported %1 profiles").arg(batch.profiles.size()));
}

void VoidRayController::importFromClipboard() {
    const QString clip = readClipboardText();
    if (clip.trimmed().isEmpty()) {
        emit toastMessage(QStringLiteral("Clipboard is empty"));
        return;
    }
    importSmart(clip);
}

void VoidRayController::importFromFileUrl(const QUrl& fileUrl) {
    const QString path = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        VoidRayLogger::instance().e(QStringLiteral("Import"), QStringLiteral("Unable to open file: %1").arg(path));
        emit toastMessage(QStringLiteral("Unable to open selected file"));
        return;
    }
    QString content = QString::fromUtf8(f.readAll());
    while (content.startsWith(QChar(0xFEFF))) {
        content.remove(0, 1);
    }
    if (content.trimmed().isEmpty()) {
        emit toastMessage(QStringLiteral("Selected file is empty"));
        return;
    }
    const QString baseName = QFileInfo(path).completeBaseName();
    importSmart(content, baseName);
}

void VoidRayController::addSubscription(const QString& name, const QString& url, bool autoUpdate) {
    if (!m_dbReady) {
        emit toastMessage(QStringLiteral("Database unavailable — check Settings > Logs"));
        return;
    }
    QString cleanedUrl = url;
    while (cleanedUrl.startsWith(QChar(0xFEFF))) {
        cleanedUrl.remove(0, 1);
    }
    const QString trimmedUrl = cleanedUrl.trimmed();
    if (!trimmedUrl.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) &&
        !trimmedUrl.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
        emit toastMessage(QStringLiteral("Subscription URL must start with http:// or https://"));
        return;
    }

    Subscription sub;
    const QUrl parsed(trimmedUrl);
    const QString fragmentName = parsed.fragment(QUrl::FullyDecoded).trimmed();
    sub.name = !name.trimmed().isEmpty()
        ? name.trimmed()
        : (!fragmentName.isEmpty() ? fragmentName : (!parsed.host().isEmpty() ? parsed.host() : QStringLiteral("Subscription")));
    sub.url = trimmedUrl;
    sub.autoUpdate = autoUpdate;
    sub.updateIntervalHours = Constants::DefaultSubscriptionUpdateIntervalHours;

    fetchAndApplySubscription(sub, true);
}

void VoidRayController::refreshSubscription(const QString& subId) {
    const auto subOpt = m_db.getSubscriptionById(subId);
    if (!subOpt.has_value()) return;
    fetchAndApplySubscription(*subOpt, false);
}

void VoidRayController::updateAllSubscriptions(bool silent) {
    QStringList targetIds;
    QSet<QString> seen;
    for (const auto& sub : m_allSubscriptions) {
        if (sub.id.isEmpty() || seen.contains(sub.id) || m_refreshingSubIds.contains(sub.id)) {
            continue;
        }
        seen.insert(sub.id);
        targetIds.append(sub.id);
    }

    if (targetIds.isEmpty()) {
        if (!silent && m_allSubscriptions.isEmpty()) {
            emit toastMessage(QStringLiteral("No subscriptions to update"));
        }
        return;
    }

    for (const QString& id : targetIds) {
        m_refreshingSubIds.insert(id);
    }
    m_isBusy = true;
    rebuildProfileCaches();
    emit busyChanged();
    emit profilesChanged();

    if (!silent) {
        emit toastMessage(QStringLiteral("Updating subscriptions..."));
    }

    struct BatchUpdateState {
        QStringList queue;
        int nextIndex = 0;
        int inFlight = 0;
        int maxConcurrency = 2;
        int successCount = 0;
        int totalProfiles = 0;
        bool silent = false;
    };

    auto state = std::make_shared<BatchUpdateState>();
    state->queue = targetIds;
    state->silent = silent;

    auto pump = std::make_shared<std::function<void()>>();
    QPointer<VoidRayController> self(this);

    *pump = [self, state, pump]() {
        if (!self) return;

        while (state->inFlight < state->maxConcurrency && state->nextIndex < state->queue.size()) {
            const QString subId = state->queue[state->nextIndex++];
            const auto subOpt = self->m_db.getSubscriptionById(subId);
            if (!subOpt.has_value()) {
                self->m_refreshingSubIds.remove(subId);
                self->m_isBusy = !self->m_refreshingSubIds.isEmpty();
                self->rebuildProfileCaches();
                emit self->busyChanged();
                emit self->profilesChanged();
                continue;
            }

            state->inFlight++;
            self->fetchAndApplySubscription(
                *subOpt,
                false,
                true,
                [self, state, pump](bool ok, int profileCount) {
                    if (!self) return;
                    state->inFlight--;
                    if (ok) {
                        state->successCount++;
                        state->totalProfiles += profileCount;
                    }
                    (*pump)();
                });
        }

        if (state->inFlight == 0 && state->nextIndex >= state->queue.size()) {
            const int totalTargets = state->queue.size();
            const int failedCount = totalTargets - state->successCount;
            QString summary;
            if (failedCount == 0) {
                summary = QStringLiteral("Updated %1 subscription(s) (%2 profiles)")
                    .arg(state->successCount)
                    .arg(state->totalProfiles);
            } else if (state->successCount == 0) {
                summary = QStringLiteral("Failed to update %1 subscription(s)").arg(totalTargets);
            } else {
                summary = QStringLiteral("Updated %1/%2 subscriptions (%3 profiles)")
                    .arg(state->successCount)
                    .arg(totalTargets)
                    .arg(state->totalProfiles);
            }

            VoidRayLogger::instance().i(QStringLiteral("Subscription"), summary);
            if (!state->silent) {
                emit self->toastMessage(summary);
            }
            *pump = nullptr;
        }
    };

    (*pump)();
}

DeepLinkAction VoidRayController::parseDeepLink(const QString& rawUrl) {
    const QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty()) return {};

    const QUrl uri(trimmed);
    if (!uri.isValid() || uri.scheme().compare(QStringLiteral("voidray"), Qt::CaseInsensitive) != 0) {
        return {};
    }

    const QString host = uri.host().toLower();
    if (host == QStringLiteral("settings")) {
        return {DeepLinkKind::Settings, QString()};
    }
    if (host == QStringLiteral("connect")) {
        return {DeepLinkKind::Connect, QString()};
    }
    if (host == QStringLiteral("import") || host == QStringLiteral("sub")) {
        const QUrlQuery query(uri);
        QString target;
        if (query.hasQueryItem(QStringLiteral("url"))) {
            target = query.queryItemValue(QStringLiteral("url"), QUrl::FullyDecoded).trimmed();
        } else {
            const qsizetype schemeEnd = trimmed.indexOf(QStringLiteral("://"));
            if (schemeEnd >= 0) {
                const qsizetype pathStart = trimmed.indexOf(QLatin1Char('/'), schemeEnd + 3);
                if (pathStart >= 0 && pathStart + 1 < trimmed.size()) {
                    target = trimmed.mid(pathStart + 1).trimmed();
                    if (target.contains(QStringLiteral("%3A%2F%2F"), Qt::CaseInsensitive)) {
                        target = QUrl::fromPercentEncoding(target.toUtf8()).trimmed();
                    }
                }
            }
        }
        if (target.isEmpty()) {
            return {};
        }
        return {
            host == QStringLiteral("import") ? DeepLinkKind::ImportConfig : DeepLinkKind::AddSubscription,
            target
        };
    }

    return {};
}

bool VoidRayController::handleDeepLink(const QString& rawUrl) {
    const DeepLinkAction action = parseDeepLink(rawUrl);
    if (action.kind == DeepLinkKind::None) {
        return false;
    }

    VoidRayLogger::instance().i(QStringLiteral("DeepLink"), QStringLiteral("Received voidray:// deep link"));

    switch (action.kind) {
    case DeepLinkKind::Settings:
        emit navigateToSettingsRequested();
        return true;
    case DeepLinkKind::Connect:
        connectVpn();
        return true;
    case DeepLinkKind::ImportConfig:
        emit navigateToProfilesRequested();
        importSmart(action.payload);
        return true;
    case DeepLinkKind::AddSubscription: {
        emit navigateToProfilesRequested();
        const QString inferredName = QUrl(action.payload).fragment(QUrl::FullyDecoded).trimmed();
        addSubscription(inferredName, action.payload, true);
        return true;
    }
    case DeepLinkKind::None:
        break;
    }
    return false;
}

void VoidRayController::fetchAndApplySubscription(
    const Subscription& sub,
    bool isNew,
    bool silent,
    std::function<void(bool, int)> onDone) {
    m_isBusy = true;
    m_refreshingSubIds.insert(sub.id);
    rebuildProfileCaches();
    emit busyChanged();
    emit profilesChanged();

    QPointer<VoidRayController> self(this);
    m_fetcher.fetch(sub.url, [self, sub, isNew, silent, onDone = std::move(onDone)](SubscriptionFetchResponse res) {
        if (!self) return;

        self->m_refreshingSubIds.remove(sub.id);
        self->m_isBusy = !self->m_refreshingSubIds.isEmpty();

        if (!res.ok) {
            VoidRayLogger::instance().e(QStringLiteral("Subscription"), res.error);
            self->rebuildProfileCaches();
            emit self->busyChanged();
            emit self->profilesChanged();
            if (!silent) {
                emit self->toastMessage(res.error);
            }
            if (onDone) onDone(false, 0);
            return;
        }

        const DecodedProfilesBatch batch = SubscriptionDecoder::decode(
            res.body, self->m_settings.selectedEngine, sub.id);
        if (!batch.ok) {
            self->rebuildProfileCaches();
            emit self->busyChanged();
            emit self->profilesChanged();
            if (!silent) {
                emit self->toastMessage(batch.error);
            }
            if (onDone) onDone(false, 0);
            return;
        }

        Subscription updated = sub;
        if (!res.profileTitle.isEmpty() && isNew) {
            updated.name = res.profileTitle;
        }
        if (res.updateIntervalHours.has_value()) updated.updateIntervalHours = *res.updateIntervalHours;
        if (res.uploadUsedBytes.has_value()) updated.uploadUsedBytes = res.uploadUsedBytes;
        if (res.downloadUsedBytes.has_value()) updated.downloadUsedBytes = res.downloadUsedBytes;
        if (res.totalBytes.has_value()) updated.totalBytes = res.totalBytes;
        if (res.expireTimestamp.has_value()) updated.expireTimestamp = res.expireTimestamp;
        updated.lastUpdatedAt = QDateTime::currentMSecsSinceEpoch();

        int connectableCount = 0;
        for (const auto& p : batch.profiles) {
            if (!Formatters::isInfoNoticeProfile(p)) connectableCount++;
        }
        updated.profileCount = connectableCount > 0 ? connectableCount : batch.profiles.size();

        if (!self->m_db.upsertSubscription(updated) ||
            !self->m_db.deleteProfilesBySubscription(updated.id) ||
            !self->m_db.upsertProfiles(batch.profiles)) {
            VoidRayLogger::instance().e(QStringLiteral("Subscription"), QStringLiteral("Failed to save synced subscription to database"));
            self->rebuildProfileCaches();
            emit self->busyChanged();
            emit self->profilesChanged();
            if (!silent) {
                emit self->toastMessage(QStringLiteral("Failed to save subscription to database"));
            }
            if (onDone) onDone(false, 0);
            return;
        }

        VoidRayLogger::instance().i(
            QStringLiteral("Subscription"),
            QStringLiteral("Synced '%1' (%2 configs)").arg(updated.name).arg(updated.profileCount));

        self->reloadAllData();
        emit self->busyChanged();
        if (!silent) {
            emit self->toastMessage(QStringLiteral("Synced '%1' (%2 configs)").arg(updated.name).arg(updated.profileCount));
        }
        if (onDone) onDone(true, updated.profileCount);
    });
}

void VoidRayController::deleteSubscription(const QString& subId) {
    // Disconnect if active profile belonged to this subscription
    for (const auto& p : m_allProfiles) {
        if (p.isSelected && p.subscriptionId == subId && (isConnected() || isTransitioning())) {
            disconnectVpn();
            break;
        }
    }
    if (m_selectedSubscriptionId == subId) {
        m_selectedSubscriptionId.clear();
        emit filterChanged();
    }
    m_db.deleteProfilesBySubscription(subId);
    m_db.deleteSubscription(subId);
    reloadAllData();
    emit toastMessage(QStringLiteral("Subscription removed"));
}

void VoidRayController::selectProfile(const QString& profileId) {
    m_db.selectProfile(profileId);
    for (auto& p : m_allProfiles) {
        p.isSelected = (p.id == profileId);
    }
    rebuildProfileCaches();
    emit profilesChanged();

    // If currently connected, reconnect with the newly chosen profile
    if (isConnected()) {
        connectVpn();
    }
}

void VoidRayController::toggleFavorite(const QString& profileId) {
    for (auto& p : m_allProfiles) {
        if (p.id == profileId) {
            p.isFavorite = !p.isFavorite;
            m_db.setFavorite(profileId, p.isFavorite);
            break;
        }
    }
    rebuildProfileCaches();
    emit profilesChanged();
}

void VoidRayController::pingProfile(const QString& profileId) {
    if (m_testingProfileIds.contains(profileId)) return;
    std::optional<ServerProfile> target;
    for (const auto& p : m_allProfiles) {
        if (p.id == profileId) {
            target = p;
            break;
        }
    }
    if (!target.has_value()) return;

    m_testingProfileIds.insert(profileId);
    rebuildProfileCaches();
    emit profilesChanged();

    m_pingTester.testProfile(*target, m_settings, [this](const QString& id, qint64 latency) {
        m_testingProfileIds.remove(id);
        m_db.updateLatency(id, latency);
        for (auto& p : m_allProfiles) {
            if (p.id == id) {
                p.latencyMs = latency;
                break;
            }
        }
        rebuildProfileCaches();
        emit profilesChanged();
    });
}

void VoidRayController::pingAllProfiles() {
    if (m_isTestingAll) return;
    QList<ServerProfile> targets;
    for (const auto& p : m_allProfiles) {
        if (Formatters::isInfoNoticeProfile(p)) continue;
        if (!m_selectedSubscriptionId.isEmpty()) {
            if (m_selectedSubscriptionId == kManualFilterId && !p.subscriptionId.isEmpty()) continue;
            if (m_selectedSubscriptionId != kManualFilterId && p.subscriptionId != m_selectedSubscriptionId) continue;
        }
        targets.append(p);
        m_testingProfileIds.insert(p.id);
    }
    if (targets.isEmpty()) {
        emit toastMessage(QStringLiteral("No profiles to ping"));
        return;
    }

    m_isTestingAll = true;
    rebuildProfileCaches();
    emit busyChanged();
    emit profilesChanged();
    emit toastMessage(QStringLiteral("Pinging %1 profile(s)...").arg(targets.size()));

    m_pingTester.testBatch(
        targets,
        m_settings,
        [this](const QString& id, qint64 latency) {
            m_testingProfileIds.remove(id);
            m_db.updateLatency(id, latency);
            for (auto& p : m_allProfiles) {
                if (p.id == id) {
                    p.latencyMs = latency;
                    break;
                }
            }
            rebuildProfileCaches();
            emit profilesChanged();
        },
        [this]() {
            m_isTestingAll = false;
            m_testingProfileIds.clear();
            rebuildProfileCaches();
            emit busyChanged();
            emit profilesChanged();
            emit toastMessage(QStringLiteral("Ping test completed"));
        });
}

void VoidRayController::copyProfileConfig(const QString& profileId) {
    for (const auto& p : m_allProfiles) {
        if (p.id == profileId) {
            const QString content = !p.rawUri.isEmpty() ? p.rawUri : p.rawConfig;
            copyTextToClipboard(content, QStringLiteral("Copied '%1' to clipboard").arg(p.name));
            return;
        }
    }
}

void VoidRayController::updateProfile(const QString& profileId, const QString& name, const QString& host, int port) {
    for (auto& p : m_allProfiles) {
        if (p.id == profileId) {
            if (!name.trimmed().isEmpty()) p.name = name.trimmed();
            if (!host.trimmed().isEmpty()) p.serverAddress = host.trimmed();
            if (port >= 1 && port <= 65535) p.serverPort = port;
            p.updatedAt = QDateTime::currentMSecsSinceEpoch();
            m_db.upsertProfile(p);
            rebuildProfileCaches();
            emit profilesChanged();
            emit toastMessage(QStringLiteral("Profile updated"));
            return;
        }
    }
}

void VoidRayController::deleteProfile(const QString& profileId) {
    for (const auto& p : m_allProfiles) {
        if (p.id == profileId && p.isSelected && (isConnected() || isTransitioning())) {
            disconnectVpn();
            break;
        }
    }
    m_db.deleteProfile(profileId);
    reloadAllData();
    emit toastMessage(QStringLiteral("Profile deleted"));
}

QString VoidRayController::readClipboardText() const {
    if (auto* cb = QGuiApplication::clipboard()) {
        return cb->text();
    }
    return QString();
}

void VoidRayController::copyTextToClipboard(const QString& text, const QString& toastLabel) {
    if (auto* cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        if (!toastLabel.isEmpty()) {
            emit toastMessage(toastLabel);
        }
    }
}

// =============================================================================
// Settings & Logs
// =============================================================================

void VoidRayController::selectEngine(const QString& engineKey) {
    const VpnEngineType next = engineFromKey(engineKey);
    if (m_settings.selectedEngine == next) return;
    m_settings.selectedEngine = next;
    m_settingsStore.save(m_settings);
    refreshCoreVersion();
    emit coreStatusChanged();
    emit settingsChanged();
    emit toastMessage(QStringLiteral("Switched VPN engine to %1").arg(engineToKey(next)));
    if (isConnected()) {
        connectVpn();
    }
}

void VoidRayController::selectProxyMode(const QString& modeKey) {
    const ProxyMode next = proxyModeFromKey(modeKey);
    if (m_settings.proxyMode == next) return;
    m_settings.proxyMode = next;
    m_settingsStore.save(m_settings);
    refreshCoreVersion();
    emit coreStatusChanged();
    emit settingsChanged();
    if (next == ProxyMode::Tun) {
        emit toastMessage(QStringLiteral("TUN Mode enabled (system-wide VPN)"));
    } else if (next == ProxyMode::SystemProxy) {
        emit toastMessage(QStringLiteral("Proxy Mode enabled (HTTP/SOCKS5)"));
    } else {
        emit toastMessage(QStringLiteral("Local Proxy Only mode enabled"));
    }
    if (isConnected()) {
        connectVpn();
    }
}

void VoidRayController::grantTunPermission() {
    m_engine.grantTunCapabilityAsync(m_settings.selectedEngine, m_settings, [this](bool ok, bool needsPasswordFallback, const QString& msg) {
        refreshCoreVersion();
        emit coreStatusChanged();
        if (needsPasswordFallback) {
            emit tunPermissionPromptRequested(true, msg, false);
            return;
        }
        emit tunPermissionResult(ok, msg);
        if (!msg.isEmpty()) {
            emit toastMessage(msg);
        }
    });
}

void VoidRayController::grantTunPermissionWithPassword(const QString& password, bool autoConnectAfter) {
    if (autoConnectAfter) {
        proceedConnectWithTun(password);
        return;
    }
    m_engine.grantTunCapabilityWithPasswordAsync(m_settings.selectedEngine, m_settings, password, [this](bool ok, const QString& msg) {
        refreshCoreVersion();
        emit coreStatusChanged();
        emit tunPermissionResult(ok, msg);
        if (!msg.isEmpty()) {
            emit toastMessage(msg);
        }
    });
}

void VoidRayController::setAutoConnectOnLaunch(bool enabled) {
    m_settings.autoConnectOnLaunch = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
}

void VoidRayController::setReconnectOnNetworkChange(bool enabled) {
    m_settings.reconnectOnNetworkChange = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
}

void VoidRayController::setCloseToTray(bool enabled) {
    m_settings.closeToTray = enabled;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
}

void VoidRayController::updateProxySettings(
    const QString& modeKey,
    int socksPort,
    int httpPort,
    const QString& singBoxPath,
    const QString& xrayPath) {
    m_settings.proxyMode = proxyModeFromKey(modeKey);
    m_settings.localSocksPort = std::clamp(socksPort, 1024, 65535);
    m_settings.localHttpPort = std::clamp(httpPort, 1024, 65535);
    m_settings.singBoxBinaryPath = singBoxPath.trimmed();
    m_settings.xrayBinaryPath = xrayPath.trimmed();
    m_settingsStore.save(m_settings);
    refreshCoreVersion();
    emit coreStatusChanged();
    emit settingsChanged();
    emit toastMessage(QStringLiteral("Desktop proxy & core settings saved"));
}

void VoidRayController::updateDnsAndRouting(
    const QString& primary,
    const QString& secondary,
    const QString& routingModeKey,
    int mtu,
    bool ipv6,
    bool sniffing,
    bool fakeDns) {
    m_settings.dnsPrimary = primary.trimmed().isEmpty() ? QString::fromLatin1(Constants::DefaultDnsPrimary) : primary.trimmed();
    m_settings.dnsSecondary = secondary.trimmed().isEmpty() ? QString::fromLatin1(Constants::DefaultDnsSecondary) : secondary.trimmed();
    m_settings.routingMode = routingModeFromKey(routingModeKey);
    m_settings.bypassLan = (m_settings.routingMode != RoutingMode::Global);
    m_settings.mtu = std::clamp(mtu, Constants::MinMtu, Constants::MaxMtu);
    m_settings.ipv6Enabled = ipv6;
    m_settings.enableSniffing = sniffing;
    m_settings.enableFakeDns = fakeDns;
    m_settingsStore.save(m_settings);
    emit settingsChanged();
    emit toastMessage(QStringLiteral("DNS & Routing settings saved"));
}

void VoidRayController::setLogLevel(const QString& levelKey) {
    m_settings.logLevel = logLevelFromKey(levelKey);
    VoidRayLogger::instance().setMinLevel(m_settings.logLevel);
    m_settingsStore.save(m_settings);
    emit settingsChanged();
}

void VoidRayController::clearLogs() {
    VoidRayLogger::instance().clear();
    emit toastMessage(QStringLiteral("Logs cleared"));
}

void VoidRayController::copyLogsToClipboard() {
    const int n = VoidRayLogger::instance().count();
    copyTextToClipboard(
        VoidRayLogger::instance().formatAllForClipboard(),
        QStringLiteral("Copied %1 log lines").arg(n));
}

void VoidRayController::resetDefaults() {
    m_settings = m_settingsStore.resetDefaults();
    VoidRayLogger::instance().setMinLevel(m_settings.logLevel);
    refreshCoreVersion();
    emit coreStatusChanged();
    emit settingsChanged();
    emit toastMessage(QStringLiteral("Settings reset to defaults"));
}

void VoidRayController::installCore(const QString& engineKey) {
    const VpnEngineType engine = engineFromKey(engineKey);
    if ((isConnected() || isTransitioning()) && m_settings.selectedEngine == engine) {
        disconnectVpn();
    }
    m_coreInstaller.installCores({engine});
}

void VoidRayController::installMissingCores() {
    refreshCoreVersion();
    QList<VpnEngineType> targets;
    if (!singBoxInstalled()) targets.append(VpnEngineType::SingBox);
    if (!xrayInstalled()) targets.append(VpnEngineType::Xray);
    if (targets.isEmpty()) {
        targets.append(m_settings.selectedEngine);
    }
    if ((isConnected() || isTransitioning()) && targets.contains(m_settings.selectedEngine)) {
        disconnectVpn();
    }
    m_coreInstaller.installCores(targets);
}

void VoidRayController::installAllCores() {
    if (isConnected() || isTransitioning()) {
        disconnectVpn();
    }
    m_coreInstaller.installCores({VpnEngineType::SingBox, VpnEngineType::Xray});
}

void VoidRayController::cancelCoreInstall() {
    m_coreInstaller.cancel();
}

void VoidRayController::refreshCoreStatus() {
    refreshCoreVersion();
    emit coreStatusChanged();
    emit settingsChanged();
}

// =============================================================================
// Statistics
// =============================================================================

void VoidRayController::cycleStatsRange() {
    switch (m_statsRange) {
    case StatsTimeRange::SevenDays: m_statsRange = StatsTimeRange::ThirtyDays; break;
    case StatsTimeRange::ThirtyDays: m_statsRange = StatsTimeRange::AllTime; break;
    case StatsTimeRange::AllTime: m_statsRange = StatsTimeRange::SevenDays; break;
    }
    rebuildStatsCaches();
    emit statsChanged();
}

void VoidRayController::clearTrafficHistory() {
    m_db.clearTrafficHistory();
    m_allSessions.clear();
    rebuildStatsCaches();
    emit statsChanged();
    emit toastMessage(QStringLiteral("Traffic history cleared"));
}

} // namespace VoidRay
