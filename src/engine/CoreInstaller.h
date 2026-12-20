#pragma once

#include "core/Models.h"

#include <QByteArray>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QPointer>
#include <QProcess>
#include <QQueue>
#include <QString>
#include <QTemporaryDir>
#include <memory>

namespace VoidRay {

struct CoreReleaseAsset {
    bool ok = false;
    QString tagName;
    QString assetName;
    QString downloadUrl;
    qint64 sizeBytes = 0;
    QString error;
};

class CoreInstaller : public QObject {
    Q_OBJECT
public:
    explicit CoreInstaller(QObject* parent = nullptr);
    ~CoreInstaller() override;

    static QString targetInstallDir();
    static QString coreBinaryFileName(VpnEngineType engine, const QString& osType = QString());
    static QString releaseApiUrl(VpnEngineType engine);
    static QString sourceRepositoryName(VpnEngineType engine);
    static QString currentPlatformOs();
    static QString currentPlatformArch();

    static CoreReleaseAsset selectAssetFromReleaseJson(
        VpnEngineType engine,
        const QByteArray& jsonBytes,
        const QString& osType = QString(),
        const QString& cpuArch = QString());

    static bool extractArchiveSync(const QString& archivePath, const QString& destDir, QString* errorOut = nullptr);
    static bool installExtractedCore(
        VpnEngineType engine,
        const QString& extractedDir,
        const QString& installDir,
        QString* installedBinaryPath = nullptr,
        QString* errorOut = nullptr);

    bool isInstalling() const { return m_isInstalling; }
    QString currentEngineKey() const;
    QString statusText() const { return m_statusText; }
    double progress() const { return m_progress; }
    QString lastError() const { return m_lastError; }

    void installCores(const QList<VpnEngineType>& engines);
    void cancel();

signals:
    void stateChanged();
    void coreInstalled(VpnEngineType engine, const QString& binaryPath, const QString& versionTag);
    void allFinished(bool success, const QString& message);

private:
    void startNextInQueue();
    void fetchReleaseMetadata(VpnEngineType engine);
    void downloadAsset(VpnEngineType engine, const CoreReleaseAsset& asset);
    void extractAndFinishCurrent(VpnEngineType engine, const CoreReleaseAsset& asset, const QString& archivePath);
    void failAll(const QString& error);
    void cleanupActiveTransfer();
    void setStatus(const QString& text, double progressValue);

    QNetworkAccessManager m_nam;
    QPointer<QNetworkReply> m_activeReply;
    std::unique_ptr<QFile> m_downloadFile;
    std::unique_ptr<QTemporaryDir> m_tempDir;

    QQueue<VpnEngineType> m_queue;
    VpnEngineType m_currentEngine = VpnEngineType::SingBox;
    int m_totalJobs = 0;
    int m_completedJobs = 0;
    bool m_isInstalling = false;
    bool m_cancelled = false;
    QString m_statusText;
    double m_progress = -1.0;
    QString m_lastError;
    QStringList m_installedSummary;
};

} // namespace VoidRay
