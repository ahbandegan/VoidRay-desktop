#pragma once

#include "core/Models.h"
#include "data/DatabaseManager.h"
#include "data/SettingsStore.h"
#include "data/SubscriptionFetcher.h"
#include "engine/CoreInstaller.h"
#include "engine/CoreProcessManager.h"
#include "engine/RealDelayTester.h"

#include <QObject>
#include <QSet>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

namespace VoidRay {

enum class DeepLinkKind {
    None,
    ImportConfig,
    AddSubscription,
    Settings,
    Connect
};

struct DeepLinkAction {
    DeepLinkKind kind = DeepLinkKind::None;
    QString payload;
};

enum class ProfileSortMode {
    Default,
    FastestPing
};

enum class StatsTimeRange {
    SevenDays,
    ThirtyDays,
    AllTime
};

class VoidRayController : public QObject {
    Q_OBJECT

    // Home / Connection
    Q_PROPERTY(QString connectionState READ connectionState NOTIFY connectionStateChanged)
    Q_PROPERTY(QString connectionError READ connectionError NOTIFY connectionStateChanged)
    Q_PROPERTY(bool isConnected READ isConnected NOTIFY connectionStateChanged)
    Q_PROPERTY(bool isTransitioning READ isTransitioning NOTIFY connectionStateChanged)
    Q_PROPERTY(QString durationText READ durationText NOTIFY statsChanged)
    Q_PROPERTY(QString downloadSpeedText READ downloadSpeedText NOTIFY statsChanged)
    Q_PROPERTY(QString uploadSpeedText READ uploadSpeedText NOTIFY statsChanged)
    Q_PROPERTY(QString todayTrafficText READ todayTrafficText NOTIFY statsChanged)
    Q_PROPERTY(QVariantMap selectedProfile READ selectedProfile NOTIFY profilesChanged)
    Q_PROPERTY(bool hasSelectedProfile READ hasSelectedProfile NOTIFY profilesChanged)
    Q_PROPERTY(int totalProfileCount READ totalProfileCount NOTIFY profilesChanged)
    Q_PROPERTY(int totalConnectableCount READ totalConnectableCount NOTIFY profilesChanged)

    // Profiles & Subscriptions
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY profilesChanged)
    Q_PROPERTY(QVariantList noticeProfiles READ noticeProfiles NOTIFY profilesChanged)
    Q_PROPERTY(QVariantList subscriptions READ subscriptions NOTIFY profilesChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString selectedSubscriptionId READ selectedSubscriptionId WRITE setSelectedSubscriptionId NOTIFY filterChanged)
    Q_PROPERTY(QString sortMode READ sortMode NOTIFY filterChanged)
    Q_PROPERTY(QString sortModeLabel READ sortModeLabel NOTIFY filterChanged)
    Q_PROPERTY(bool isBusy READ isBusy NOTIFY busyChanged)
    Q_PROPERTY(bool isTestingAll READ isTestingAll NOTIFY busyChanged)

    // Settings & Logs
    Q_PROPERTY(QString selectedEngine READ selectedEngine NOTIFY settingsChanged)
    Q_PROPERTY(QString proxyMode READ proxyMode NOTIFY settingsChanged)
    Q_PROPERTY(QString proxyModeLabel READ proxyModeLabel NOTIFY settingsChanged)
    Q_PROPERTY(bool isTunMode READ isTunMode NOTIFY settingsChanged)
    Q_PROPERTY(bool tunCapabilityGranted READ tunCapabilityGranted NOTIFY coreStatusChanged)
    Q_PROPERTY(int localSocksPort READ localSocksPort NOTIFY settingsChanged)
    Q_PROPERTY(int localHttpPort READ localHttpPort NOTIFY settingsChanged)
    Q_PROPERTY(bool autoConnectOnLaunch READ autoConnectOnLaunch NOTIFY settingsChanged)
    Q_PROPERTY(bool reconnectOnNetworkChange READ reconnectOnNetworkChange NOTIFY settingsChanged)
    Q_PROPERTY(bool closeToTray READ closeToTray NOTIFY settingsChanged)
    Q_PROPERTY(QString dnsPrimary READ dnsPrimary NOTIFY settingsChanged)
    Q_PROPERTY(QString dnsSecondary READ dnsSecondary NOTIFY settingsChanged)
    Q_PROPERTY(QString dnsSubtitle READ dnsSubtitle NOTIFY settingsChanged)
    Q_PROPERTY(QString routingMode READ routingMode NOTIFY settingsChanged)
    Q_PROPERTY(int mtu READ mtu NOTIFY settingsChanged)
    Q_PROPERTY(bool ipv6Enabled READ ipv6Enabled NOTIFY settingsChanged)
    Q_PROPERTY(bool enableSniffing READ enableSniffing NOTIFY settingsChanged)
    Q_PROPERTY(bool enableFakeDns READ enableFakeDns NOTIFY settingsChanged)
    Q_PROPERTY(QString logLevel READ logLevel NOTIFY settingsChanged)
    Q_PROPERTY(QString singBoxBinaryPath READ singBoxBinaryPath NOTIFY settingsChanged)
    Q_PROPERTY(QString xrayBinaryPath READ xrayBinaryPath NOTIFY settingsChanged)
    Q_PROPERTY(QString coreVersionText READ coreVersionText NOTIFY settingsChanged)
    Q_PROPERTY(bool singBoxInstalled READ singBoxInstalled NOTIFY coreStatusChanged)
    Q_PROPERTY(bool xrayInstalled READ xrayInstalled NOTIFY coreStatusChanged)
    Q_PROPERTY(bool activeCoreInstalled READ activeCoreInstalled NOTIFY coreStatusChanged)
    Q_PROPERTY(bool anyCoreMissing READ anyCoreMissing NOTIFY coreStatusChanged)
    Q_PROPERTY(QString singBoxVersionText READ singBoxVersionText NOTIFY coreStatusChanged)
    Q_PROPERTY(QString xrayVersionText READ xrayVersionText NOTIFY coreStatusChanged)
    Q_PROPERTY(QString singBoxResolvedPath READ singBoxResolvedPath NOTIFY coreStatusChanged)
    Q_PROPERTY(QString xrayResolvedPath READ xrayResolvedPath NOTIFY coreStatusChanged)
    Q_PROPERTY(QString coreInstallDir READ coreInstallDir CONSTANT)
    Q_PROPERTY(bool isInstallingCore READ isInstallingCore NOTIFY coreInstallChanged)
    Q_PROPERTY(QString coreInstallStatus READ coreInstallStatus NOTIFY coreInstallChanged)
    Q_PROPERTY(double coreInstallProgress READ coreInstallProgress NOTIFY coreInstallChanged)
    Q_PROPERTY(QString coreInstallError READ coreInstallError NOTIFY coreInstallChanged)
    Q_PROPERTY(QString appVersionText READ appVersionText CONSTANT)
    Q_PROPERTY(QString osInfoText READ osInfoText CONSTANT)
    Q_PROPERTY(bool isWindows READ isWindows CONSTANT)
    Q_PROPERTY(QVariantList logs READ logs NOTIFY logsChanged)
    Q_PROPERTY(int logCount READ logCount NOTIFY logsChanged)

    // Statistics
    Q_PROPERTY(QString statsRangeLabel READ statsRangeLabel NOTIFY statsChanged)
    Q_PROPERTY(QString statsRangeSubtitle READ statsRangeSubtitle NOTIFY statsChanged)
    Q_PROPERTY(QString statsTotalDownloadText READ statsTotalDownloadText NOTIFY statsChanged)
    Q_PROPERTY(QString statsTotalUploadText READ statsTotalUploadText NOTIFY statsChanged)
    Q_PROPERTY(QString statsCombinedBytesText READ statsCombinedBytesText NOTIFY statsChanged)
    Q_PROPERTY(QString statsPeriodDurationText READ statsPeriodDurationText NOTIFY statsChanged)
    Q_PROPERTY(QVariantList statsDailyBars READ statsDailyBars NOTIFY statsChanged)
    Q_PROPERTY(QVariantList statsRecentSessions READ statsRecentSessions NOTIFY statsChanged)

public:
    explicit VoidRayController(QObject* parent = nullptr);
    ~VoidRayController() override = default;

    bool initialize();

    // Getters
    QString connectionState() const;
    QString connectionError() const;
    bool isConnected() const;
    bool isTransitioning() const;
    QString durationText() const;
    QString downloadSpeedText() const;
    QString uploadSpeedText() const;
    QString todayTrafficText() const;
    QVariantMap selectedProfile() const;
    bool hasSelectedProfile() const;
    int totalProfileCount() const;
    int totalConnectableCount() const;

    QVariantList profiles() const { return m_cachedProfiles; }
    QVariantList noticeProfiles() const { return m_cachedNoticeProfiles; }
    QVariantList subscriptions() const { return m_cachedSubscriptions; }
    QString searchQuery() const { return m_searchQuery; }
    QString selectedSubscriptionId() const { return m_selectedSubscriptionId; }
    QString sortMode() const;
    QString sortModeLabel() const;
    bool isBusy() const { return m_isBusy; }
    bool isTestingAll() const { return m_isTestingAll; }

    QString selectedEngine() const;
    QString proxyMode() const;
    QString proxyModeLabel() const;
    bool isTunMode() const { return m_settings.proxyMode == ProxyMode::Tun; }
    bool tunCapabilityGranted() const { return m_tunCapabilityGranted; }
    int localSocksPort() const { return m_settings.localSocksPort; }
    int localHttpPort() const { return m_settings.localHttpPort; }
    bool autoConnectOnLaunch() const { return m_settings.autoConnectOnLaunch; }
    bool reconnectOnNetworkChange() const { return m_settings.reconnectOnNetworkChange; }
    bool closeToTray() const { return m_settings.closeToTray; }
    QString dnsPrimary() const { return m_settings.dnsPrimary; }
    QString dnsSecondary() const { return m_settings.dnsSecondary; }
    QString dnsSubtitle() const;
    QString routingMode() const;
    int mtu() const { return m_settings.mtu; }
    bool ipv6Enabled() const { return m_settings.ipv6Enabled; }
    bool enableSniffing() const { return m_settings.enableSniffing; }
    bool enableFakeDns() const { return m_settings.enableFakeDns; }
    QString logLevel() const;
    QString singBoxBinaryPath() const { return m_settings.singBoxBinaryPath; }
    QString xrayBinaryPath() const { return m_settings.xrayBinaryPath; }
    QString coreVersionText() const { return m_coreVersionText; }
    bool singBoxInstalled() const { return !m_singBoxResolvedPath.isEmpty(); }
    bool xrayInstalled() const { return !m_xrayResolvedPath.isEmpty(); }
    bool activeCoreInstalled() const;
    bool anyCoreMissing() const { return !singBoxInstalled() || !xrayInstalled(); }
    QString singBoxVersionText() const { return m_singBoxVersionText; }
    QString xrayVersionText() const { return m_xrayVersionText; }
    QString singBoxResolvedPath() const { return m_singBoxResolvedPath; }
    QString xrayResolvedPath() const { return m_xrayResolvedPath; }
    QString coreInstallDir() const { return CoreInstaller::targetInstallDir(); }
    bool isInstallingCore() const { return m_coreInstaller.isInstalling(); }
    QString coreInstallStatus() const { return m_coreInstaller.statusText(); }
    double coreInstallProgress() const { return m_coreInstaller.progress(); }
    QString coreInstallError() const { return m_coreInstaller.lastError(); }
    QString appVersionText() const;
    QString osInfoText() const;
    bool isWindows() const;
    QVariantList logs() const;
    int logCount() const;

    QString statsRangeLabel() const;
    QString statsRangeSubtitle() const;
    QString statsTotalDownloadText() const;
    QString statsTotalUploadText() const;
    QString statsCombinedBytesText() const;
    QString statsPeriodDurationText() const;
    QVariantList statsDailyBars() const { return m_cachedDailyBars; }
    QVariantList statsRecentSessions() const { return m_cachedRecentSessions; }

    // Setters
    void setSearchQuery(const QString& query);
    void setSelectedSubscriptionId(const QString& subId);

    // Invokable actions
    Q_INVOKABLE void toggleConnection();
    Q_INVOKABLE void connectVpn();
    Q_INVOKABLE void disconnectVpn();

    Q_INVOKABLE void toggleSortMode();
    Q_INVOKABLE void importSmart(const QString& rawText, const QString& fallbackName = QString());
    Q_INVOKABLE void importFromClipboard();
    Q_INVOKABLE void importFromFileUrl(const QUrl& fileUrl);
    Q_INVOKABLE void addSubscription(const QString& name, const QString& url, bool autoUpdate);
    Q_INVOKABLE void refreshSubscription(const QString& subId);
    Q_INVOKABLE void updateAllSubscriptions(bool silent = false);
    Q_INVOKABLE void deleteSubscription(const QString& subId);
    Q_INVOKABLE bool handleDeepLink(const QString& rawUrl);

    static DeepLinkAction parseDeepLink(const QString& rawUrl);

    Q_INVOKABLE void selectProfile(const QString& profileId);
    Q_INVOKABLE void toggleFavorite(const QString& profileId);
    Q_INVOKABLE void pingProfile(const QString& profileId);
    Q_INVOKABLE void pingAllProfiles();
    Q_INVOKABLE void copyProfileConfig(const QString& profileId);
    Q_INVOKABLE void updateProfile(const QString& profileId, const QString& name, const QString& host, int port);
    Q_INVOKABLE void deleteProfile(const QString& profileId);

    Q_INVOKABLE QString readClipboardText() const;
    Q_INVOKABLE void copyTextToClipboard(const QString& text, const QString& toastLabel = QString());

    Q_INVOKABLE void selectEngine(const QString& engineKey);
    Q_INVOKABLE void selectProxyMode(const QString& modeKey);
    Q_INVOKABLE void grantTunPermission();
    Q_INVOKABLE void grantTunPermissionWithPassword(const QString& password, bool autoConnectAfter);
    Q_INVOKABLE void proceedConnectWithTun(const QString& sudoPassword = QString());
    Q_INVOKABLE void setAutoConnectOnLaunch(bool enabled);
    Q_INVOKABLE void setReconnectOnNetworkChange(bool enabled);
    Q_INVOKABLE void setCloseToTray(bool enabled);
    Q_INVOKABLE void updateProxySettings(const QString& modeKey, int socksPort, int httpPort, const QString& singBoxPath, const QString& xrayPath);
    Q_INVOKABLE void updateDnsAndRouting(const QString& primary, const QString& secondary, const QString& routingModeKey, int mtu, bool ipv6, bool sniffing, bool fakeDns);
    Q_INVOKABLE void setLogLevel(const QString& levelKey);
    Q_INVOKABLE void clearLogs();
    Q_INVOKABLE void copyLogsToClipboard();
    Q_INVOKABLE void resetDefaults();

    Q_INVOKABLE void installCore(const QString& engineKey);
    Q_INVOKABLE void installMissingCores();
    Q_INVOKABLE void installAllCores();
    Q_INVOKABLE void cancelCoreInstall();
    Q_INVOKABLE void refreshCoreStatus();

    Q_INVOKABLE void cycleStatsRange();
    Q_INVOKABLE void clearTrafficHistory();

signals:
    void connectionStateChanged();
    void statsChanged();
    void profilesChanged();
    void filterChanged();
    void busyChanged();
    void settingsChanged();
    void coreStatusChanged();
    void coreInstallChanged();
    void coreInstallPromptRequested(const QString& engineKey, const QString& reason);
    void coreInstallFinished(bool success, const QString& message);
    void tunPermissionPromptRequested(bool passwordMode, const QString& reason, bool autoConnectAfter);
    void tunPermissionResult(bool ok, const QString& message);
    void logsChanged();
    void toastMessage(const QString& message);
    void navigateToProfilesRequested();
    void navigateToSettingsRequested();

private:
    void reloadAllData();
    void rebuildProfileCaches();
    void rebuildStatsCaches();
    void refreshCoreVersion();
    void fetchAndApplySubscription(
        const Subscription& sub,
        bool isNew,
        bool silent = false,
        std::function<void(bool, int)> onDone = {});
    void ensureValidSelection();

    DatabaseManager m_db;
    SettingsStore m_settingsStore;
    SubscriptionFetcher m_fetcher;
    CoreProcessManager m_engine;
    CoreInstaller m_coreInstaller;
    RealDelayTester m_pingTester;
    QTimer m_durationTimer;

    AppSettings m_settings;
    QList<ServerProfile> m_allProfiles;
    QList<Subscription> m_allSubscriptions;
    QList<TrafficRecord> m_allSessions;

    QString m_searchQuery;
    QString m_selectedSubscriptionId;
    ProfileSortMode m_sortMode = ProfileSortMode::Default;
    StatsTimeRange m_statsRange = StatsTimeRange::SevenDays;

    bool m_isBusy = false;
    bool m_isTestingAll = false;
    QSet<QString> m_testingProfileIds;
    QSet<QString> m_refreshingSubIds;

    QVariantList m_cachedProfiles;
    QVariantList m_cachedNoticeProfiles;
    QVariantList m_cachedSubscriptions;
    QVariantMap m_cachedSelectedProfile;
    int m_connectableCount = 0;

    qint64 m_todayTrafficBytes = 0;
    qint64 m_statsTotalDown = 0;
    qint64 m_statsTotalUp = 0;
    qint64 m_statsPeriodDurationMs = 0;
    QVariantList m_cachedDailyBars;
    QVariantList m_cachedRecentSessions;

    QString m_coreVersionText;
    QString m_singBoxResolvedPath;
    QString m_xrayResolvedPath;
    QString m_singBoxVersionText;
    QString m_xrayVersionText;
    bool m_tunCapabilityGranted = false;
    bool m_dbReady = false;
    bool m_hasAutoUpdatedSubs = false;
};

} // namespace VoidRay
