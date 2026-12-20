#include "engine/CoreInstaller.h"
#include "core/Formatters.h"
#include "core/VoidRayLogger.h"
#include "engine/CoreProcessManager.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSslError>
#include <QStandardPaths>
#include <QSysInfo>
#include <QThread>
#include <QUrl>
#include <algorithm>

namespace VoidRay {

namespace {

QString normalizeOs(const QString& osType) {
    const QString o = osType.trimmed().toLower();
    if (o.contains(QStringLiteral("mac")) || o.contains(QStringLiteral("osx")) || o.contains(QStringLiteral("darwin"))) {
        return QStringLiteral("darwin");
    }
    if (o.startsWith(QStringLiteral("win"))) return QStringLiteral("windows");
    return QStringLiteral("linux");
}

QString normalizeArch(const QString& cpuArch) {
    const QString a = cpuArch.trimmed().toLower();
    if (a == QStringLiteral("x86_64") || a == QStringLiteral("amd64") || a == QStringLiteral("x64")) {
        return QStringLiteral("amd64");
    }
    if (a == QStringLiteral("arm64") || a == QStringLiteral("aarch64")) {
        return QStringLiteral("arm64");
    }
    if (a == QStringLiteral("arm") || a == QStringLiteral("armv7") || a == QStringLiteral("armv7l") || a == QStringLiteral("armhf")) {
        return QStringLiteral("armv7");
    }
    if (a == QStringLiteral("i386") || a == QStringLiteral("i686") || a == QStringLiteral("x86") || a == QStringLiteral("386")) {
        return QStringLiteral("386");
    }
    return a;
}

bool isRevocationUnavailableSslError(QSslError::SslError code) {
    return code == QSslError::CertificateStatusUnknown
        || code == QSslError::OcspInternalError
        || code == QSslError::OcspTryLater
        || code == QSslError::OcspNoResponseFound
        || code == QSslError::OcspMalformedRequest
        || code == QSslError::OcspMalformedResponse
        || code == QSslError::OcspStatusUnknown;
}

void attachRevocationTolerantSslHandler(QNetworkReply* reply) {
    if (!reply) return;
    QObject::connect(reply, &QNetworkReply::sslErrors, reply, [reply](const QList<QSslError>& errors) {
        QList<QSslError> ignorable;
        for (const auto& e : errors) {
            if (isRevocationUnavailableSslError(e.error())) {
                ignorable.append(e);
            }
        }
        if (!ignorable.isEmpty() && ignorable.size() == errors.size()) {
            VoidRayLogger::instance().w(
                QStringLiteral("CoreInstaller"),
                QStringLiteral("Ignoring Windows revocation check unavailability while contacting GitHub"));
            reply->ignoreSslErrors(ignorable);
        }
    });
}

bool copyReplacingFile(const QString& srcPath, const QString& dstPath, bool makeExecutable, QString* errorOut) {
    const QString tmpDst = dstPath + QStringLiteral(".new");
    QFile::remove(tmpDst);
    if (!QFile::copy(srcPath, tmpDst)) {
        if (errorOut) *errorOut = QStringLiteral("Failed to write %1").arg(dstPath);
        return false;
    }
    if (makeExecutable) {
        QFile::setPermissions(
            tmpDst,
            QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner |
            QFileDevice::ReadGroup | QFileDevice::ExeGroup |
            QFileDevice::ReadOther | QFileDevice::ExeOther);
    }
    if (QFile::exists(dstPath) && !QFile::remove(dstPath)) {
        QFile::remove(tmpDst);
        if (errorOut) *errorOut = QStringLiteral("Could not replace existing file %1 (is it currently running?)").arg(dstPath);
        return false;
    }
    if (!QFile::rename(tmpDst, dstPath)) {
        QFile::remove(tmpDst);
        if (errorOut) *errorOut = QStringLiteral("Failed to finalize %1").arg(dstPath);
        return false;
    }
    return true;
}

} // namespace

CoreInstaller::CoreInstaller(QObject* parent) : QObject(parent) {}

CoreInstaller::~CoreInstaller() {
    cancel();
}

QString CoreInstaller::targetInstallDir() {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(dataDir).filePath(QStringLiteral("cores"));
}

QString CoreInstaller::currentPlatformOs() {
#if defined(Q_OS_WIN)
    return QStringLiteral("windows");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("darwin");
#else
    return QStringLiteral("linux");
#endif
}

QString CoreInstaller::currentPlatformArch() {
    return normalizeArch(QSysInfo::currentCpuArchitecture());
}

QString CoreInstaller::coreBinaryFileName(VpnEngineType engine, const QString& osType) {
    const QString os = osType.isEmpty() ? currentPlatformOs() : normalizeOs(osType);
    const QString base = engine == VpnEngineType::SingBox ? QStringLiteral("sing-box") : QStringLiteral("xray");
    return os == QStringLiteral("windows") ? base + QStringLiteral(".exe") : base;
}

QString CoreInstaller::releaseApiUrl(VpnEngineType engine) {
    if (engine == VpnEngineType::SingBox) {
        return QStringLiteral("https://api.github.com/repos/SagerNet/sing-box/releases/latest");
    }
    return QStringLiteral("https://api.github.com/repos/XTLS/Xray-core/releases/latest");
}

QString CoreInstaller::sourceRepositoryName(VpnEngineType engine) {
    return engine == VpnEngineType::SingBox
        ? QStringLiteral("SagerNet/sing-box")
        : QStringLiteral("XTLS/Xray-core");
}

CoreReleaseAsset CoreInstaller::selectAssetFromReleaseJson(
    VpnEngineType engine,
    const QByteArray& jsonBytes,
    const QString& osType,
    const QString& cpuArch) {
    CoreReleaseAsset result;
    const QJsonDocument doc = QJsonDocument::fromJson(jsonBytes);
    if (!doc.isObject()) {
        result.error = QStringLiteral("Invalid release metadata response from GitHub.");
        return result;
    }

    const QJsonObject root = doc.object();
    result.tagName = root.value(QStringLiteral("tag_name")).toString().trimmed();
    const QJsonArray assets = root.value(QStringLiteral("assets")).toArray();
    if (assets.isEmpty()) {
        result.error = QStringLiteral("No downloadable assets found in latest GitHub release.");
        return result;
    }

    const QString os = osType.isEmpty() ? currentPlatformOs() : normalizeOs(osType);
    const QString arch = cpuArch.isEmpty() ? currentPlatformArch() : normalizeArch(cpuArch);

    QRegularExpression exactPattern;
    if (engine == VpnEngineType::SingBox) {
        // e.g. sing-box-1.11.4-linux-amd64.tar.gz, sing-box-1.11.4-windows-amd64.zip, sing-box-1.11.4-darwin-arm64.tar.gz
        const QString ext = (os == QStringLiteral("windows")) ? QStringLiteral("zip") : QStringLiteral("tar\\.gz");
        exactPattern = QRegularExpression(
            QStringLiteral("^sing-box-[0-9A-Za-z._-]+-%1-%2\\.%3$")
                .arg(QRegularExpression::escape(os), QRegularExpression::escape(arch), ext),
            QRegularExpression::CaseInsensitiveOption);
    } else {
        // Xray-core: Xray-linux-64.zip, Xray-linux-arm64-v8a.zip, Xray-macos-arm64-v8a.zip, Xray-windows-64.zip
        QString xrayOs = os;
        if (os == QStringLiteral("darwin")) xrayOs = QStringLiteral("macos");

        QString xrayArch;
        if (arch == QStringLiteral("amd64")) xrayArch = QStringLiteral("64");
        else if (arch == QStringLiteral("arm64")) xrayArch = QStringLiteral("arm64-v8a");
        else if (arch == QStringLiteral("armv7")) xrayArch = QStringLiteral("arm32-v7a");
        else if (arch == QStringLiteral("386")) xrayArch = QStringLiteral("32");
        else xrayArch = arch;

        exactPattern = QRegularExpression(
            QStringLiteral("^Xray-%1-%2\\.zip$")
                .arg(QRegularExpression::escape(xrayOs), QRegularExpression::escape(xrayArch)),
            QRegularExpression::CaseInsensitiveOption);
    }

    for (const QJsonValue& val : assets) {
        const QJsonObject obj = val.toObject();
        const QString name = obj.value(QStringLiteral("name")).toString();
        const QString url = obj.value(QStringLiteral("browser_download_url")).toString();
        if (name.isEmpty() || url.isEmpty()) continue;

        if (exactPattern.match(name).hasMatch()) {
            // Skip musl / legacy / fips / dgst variants if regex somehow overlaps
            if (name.contains(QStringLiteral("musl"), Qt::CaseInsensitive) ||
                name.contains(QStringLiteral("legacy"), Qt::CaseInsensitive) ||
                name.contains(QStringLiteral("fips"), Qt::CaseInsensitive) ||
                name.endsWith(QStringLiteral(".dgst"), Qt::CaseInsensitive)) {
                continue;
            }
            result.ok = true;
            result.assetName = name;
            result.downloadUrl = url;
            result.sizeBytes = static_cast<qint64>(obj.value(QStringLiteral("size")).toDouble(0));
            return result;
        }
    }

    result.error = QStringLiteral("No matching %1 release package found for %2/%3.")
        .arg(engineToKey(engine), os, arch);
    return result;
}

bool CoreInstaller::extractArchiveSync(const QString& archivePath, const QString& destDir, QString* errorOut) {
    QDir().mkpath(destDir);

    auto runTool = [](const QString& program, const QStringList& args, QString* stderrOut) -> bool {
        QProcess proc;
        proc.setProcessEnvironment(CoreProcessManager::cleanHostEnvironment());
        proc.start(program, args);
        if (!proc.waitForStarted(10000)) {
            return false;
        }
        if (!proc.waitForFinished(120000)) {
            proc.kill();
            proc.waitForFinished(1000);
            if (stderrOut) *stderrOut = QStringLiteral("Extraction timed out.");
            return false;
        }
        if (proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
            if (stderrOut) {
                *stderrOut = QString::fromUtf8(proc.readAllStandardError()).trimmed();
            }
            return false;
        }
        return true;
    };

    QString lastErr;
    if (archivePath.endsWith(QStringLiteral(".tar.gz"), Qt::CaseInsensitive) ||
        archivePath.endsWith(QStringLiteral(".tgz"), Qt::CaseInsensitive)) {
        if (runTool(QStringLiteral("tar"), {QStringLiteral("-xzf"), archivePath, QStringLiteral("-C"), destDir}, &lastErr)) {
            return true;
        }
        if (errorOut) {
            *errorOut = lastErr.isEmpty()
                ? QStringLiteral("Failed to extract .tar.gz archive (is 'tar' installed?).")
                : QStringLiteral("Failed to extract archive: %1").arg(lastErr);
        }
        return false;
    }

    if (archivePath.endsWith(QStringLiteral(".zip"), Qt::CaseInsensitive)) {
#if defined(Q_OS_WIN)
        const QString nativeArchive = QDir::toNativeSeparators(archivePath);
        const QString nativeDest = QDir::toNativeSeparators(destDir);
        if (runTool(QStringLiteral("tar.exe"), {QStringLiteral("-xf"), nativeArchive, QStringLiteral("-C"), nativeDest}, &lastErr)) {
            return true;
        }
        if (runTool(
                QStringLiteral("powershell.exe"),
                {QStringLiteral("-NoProfile"),
                 QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                 QStringLiteral("-Command"),
                 QStringLiteral("Expand-Archive -Force -LiteralPath '%1' -DestinationPath '%2'")
                     .arg(QString(nativeArchive).replace(QLatin1Char('\''), QStringLiteral("''")),
                          QString(nativeDest).replace(QLatin1Char('\''), QStringLiteral("''")))},
                &lastErr)) {
            return true;
        }
#else
        if (!QStandardPaths::findExecutable(QStringLiteral("unzip")).isEmpty() &&
            runTool(QStringLiteral("unzip"), {QStringLiteral("-o"), QStringLiteral("-q"), archivePath, QStringLiteral("-d"), destDir}, &lastErr)) {
            return true;
        }
        if (!QStandardPaths::findExecutable(QStringLiteral("bsdtar")).isEmpty() &&
            runTool(QStringLiteral("bsdtar"), {QStringLiteral("-xf"), archivePath, QStringLiteral("-C"), destDir}, &lastErr)) {
            return true;
        }
        if (!QStandardPaths::findExecutable(QStringLiteral("python3")).isEmpty() &&
            runTool(QStringLiteral("python3"), {QStringLiteral("-m"), QStringLiteral("zipfile"), QStringLiteral("-e"), archivePath, destDir}, &lastErr)) {
            return true;
        }
#endif
        if (errorOut) {
            *errorOut = lastErr.isEmpty()
                ? QStringLiteral("Failed to extract .zip archive (install 'unzip' or 'python3').")
                : QStringLiteral("Failed to extract .zip archive: %1").arg(lastErr);
        }
        return false;
    }

    if (errorOut) *errorOut = QStringLiteral("Unsupported archive format: %1").arg(QFileInfo(archivePath).fileName());
    return false;
}

bool CoreInstaller::installExtractedCore(
    VpnEngineType engine,
    const QString& extractedDir,
    const QString& installDir,
    QString* installedBinaryPath,
    QString* errorOut) {
    const QString targetBinaryName = coreBinaryFileName(engine);
    QString foundBinary;
    QString foundGeoip;
    QString foundGeosite;

    QDirIterator it(extractedDir, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString filePath = it.next();
        const QString fileName = QFileInfo(filePath).fileName();
        if (fileName.compare(targetBinaryName, Qt::CaseInsensitive) == 0) {
            foundBinary = filePath;
        } else if (engine == VpnEngineType::Xray) {
            if (fileName.compare(QStringLiteral("geoip.dat"), Qt::CaseInsensitive) == 0) {
                foundGeoip = filePath;
            } else if (fileName.compare(QStringLiteral("geosite.dat"), Qt::CaseInsensitive) == 0) {
                foundGeosite = filePath;
            }
        }
    }

    if (foundBinary.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Could not find '%1' inside downloaded archive.").arg(targetBinaryName);
        return false;
    }

    if (!QDir().mkpath(installDir)) {
        if (errorOut) *errorOut = QStringLiteral("Could not create core directory: %1").arg(installDir);
        return false;
    }

    const QString destBinary = QDir(installDir).filePath(targetBinaryName);
    if (!copyReplacingFile(foundBinary, destBinary, true, errorOut)) {
        return false;
    }

    // Best-effort install Xray geo assets alongside binary
    if (engine == VpnEngineType::Xray) {
        if (!foundGeoip.isEmpty()) {
            copyReplacingFile(foundGeoip, QDir(installDir).filePath(QStringLiteral("geoip.dat")), false, nullptr);
        }
        if (!foundGeosite.isEmpty()) {
            copyReplacingFile(foundGeosite, QDir(installDir).filePath(QStringLiteral("geosite.dat")), false, nullptr);
        }
    }

    if (installedBinaryPath) *installedBinaryPath = destBinary;
    return true;
}

QString CoreInstaller::currentEngineKey() const {
    return engineToKey(m_currentEngine);
}

void CoreInstaller::installCores(const QList<VpnEngineType>& engines) {
    if (m_isInstalling || engines.isEmpty()) return;

    m_queue.clear();
    for (const VpnEngineType e : engines) {
        if (!m_queue.contains(e)) {
            m_queue.enqueue(e);
        }
    }
    m_totalJobs = m_queue.size();
    m_completedJobs = 0;
    m_cancelled = false;
    m_isInstalling = true;
    m_lastError.clear();
    m_installedSummary.clear();
    emit stateChanged();

    startNextInQueue();
}

void CoreInstaller::cancel() {
    if (!m_isInstalling) return;
    m_cancelled = true;
    m_queue.clear();
    cleanupActiveTransfer();
    m_isInstalling = false;
    m_progress = -1.0;
    m_statusText = QStringLiteral("Installation cancelled");
    emit stateChanged();
    emit allFinished(false, QStringLiteral("Core installation cancelled"));
}

void CoreInstaller::startNextInQueue() {
    if (m_cancelled) return;
    if (m_queue.isEmpty()) {
        cleanupActiveTransfer();
        m_isInstalling = false;
        m_progress = 1.0;
        const QString msg = m_installedSummary.isEmpty()
            ? QStringLiteral("Core installation complete")
            : QStringLiteral("Installed %1").arg(m_installedSummary.join(QStringLiteral(" & ")));
        m_statusText = msg;
        emit stateChanged();
        emit allFinished(true, msg);
        return;
    }

    m_currentEngine = m_queue.dequeue();
    fetchReleaseMetadata(m_currentEngine);
}

void CoreInstaller::fetchReleaseMetadata(VpnEngineType engine) {
    const QString name = engineToKey(engine);
    setStatus(QStringLiteral("Checking latest %1 release on GitHub...").arg(name), -1.0);
    VoidRayLogger::instance().i(
        QStringLiteral("CoreInstaller"),
        QStringLiteral("Fetching latest release metadata for %1 from %2").arg(name, sourceRepositoryName(engine)));

    QNetworkRequest req{QUrl(releaseApiUrl(engine))};
    req.setTransferTimeout(20000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("VoidRay/%1 (Desktop)").arg(QStringLiteral(VOIDRAY_APP_VERSION)));
    req.setRawHeader("Accept", "application/vnd.github+json");

    m_activeReply = m_nam.get(req);
    attachRevocationTolerantSslHandler(m_activeReply);
    connect(m_activeReply, &QNetworkReply::finished, this, [this, engine]() {
        QNetworkReply* reply = m_activeReply;
        m_activeReply = nullptr;
        if (!reply) return;
        reply->deleteLater();

        if (m_cancelled) return;

        const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError) {
            const QString msg = httpCode == 403
                ? QStringLiteral("GitHub API rate limit reached (HTTP 403). Please try again later.")
                : (httpCode > 0
                    ? QStringLiteral("GitHub returned HTTP %1 while checking %2 release.").arg(httpCode).arg(engineToKey(engine))
                    : QStringLiteral("Network error checking %1 release: %2").arg(engineToKey(engine), reply->errorString()));
            failAll(msg);
            return;
        }

        const CoreReleaseAsset asset = selectAssetFromReleaseJson(engine, reply->readAll());
        if (!asset.ok) {
            failAll(asset.error);
            return;
        }

        downloadAsset(engine, asset);
    });
}

void CoreInstaller::downloadAsset(VpnEngineType engine, const CoreReleaseAsset& asset) {
    cleanupActiveTransfer();

    m_tempDir = std::make_unique<QTemporaryDir>();
    if (!m_tempDir->isValid()) {
        failAll(QStringLiteral("Failed to create temporary directory for download."));
        return;
    }

    const QString archivePath = m_tempDir->filePath(asset.assetName);
    m_downloadFile = std::make_unique<QFile>(archivePath);
    if (!m_downloadFile->open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        failAll(QStringLiteral("Failed to open temporary file for writing."));
        return;
    }

    const QString name = engineToKey(engine);
    const QString verLabel = asset.tagName.isEmpty() ? name : QStringLiteral("%1 %2").arg(name, asset.tagName);
    setStatus(QStringLiteral("Downloading %1...").arg(verLabel), 0.0);
    VoidRayLogger::instance().i(
        QStringLiteral("CoreInstaller"),
        QStringLiteral("Downloading %1 (%2)").arg(asset.assetName, Formatters::formatBytes(asset.sizeBytes)));

    QNetworkRequest req{QUrl(asset.downloadUrl)};
    req.setTransferTimeout(180000);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("VoidRay/%1 (Desktop)").arg(QStringLiteral(VOIDRAY_APP_VERSION)));

    m_activeReply = m_nam.get(req);
    attachRevocationTolerantSslHandler(m_activeReply);

    connect(m_activeReply, &QNetworkReply::readyRead, this, [this]() {
        if (m_cancelled || !m_activeReply || !m_downloadFile) return;
        const QByteArray chunk = m_activeReply->readAll();
        if (!chunk.isEmpty()) {
            m_downloadFile->write(chunk);
        }
    });

    connect(m_activeReply, &QNetworkReply::downloadProgress, this, [this, verLabel, expectedSize = asset.sizeBytes](qint64 received, qint64 total) {
        if (m_cancelled) return;
        const qint64 denom = total > 0 ? total : expectedSize;
        if (denom > 0) {
            const double frac = std::clamp(static_cast<double>(received) / static_cast<double>(denom), 0.0, 1.0);
            const double overall = (static_cast<double>(m_completedJobs) + frac * 0.9) / static_cast<double>(std::max(1, m_totalJobs));
            setStatus(
                QStringLiteral("Downloading %1 (%2 / %3)")
                    .arg(verLabel, Formatters::formatBytes(received), Formatters::formatBytes(denom)),
                overall);
        } else {
            setStatus(QStringLiteral("Downloading %1 (%2)...").arg(verLabel, Formatters::formatBytes(received)), -1.0);
        }
    });

    connect(m_activeReply, &QNetworkReply::finished, this, [this, engine, asset, archivePath]() {
        QNetworkReply* reply = m_activeReply;
        m_activeReply = nullptr;
        if (!reply) return;
        reply->deleteLater();

        if (m_downloadFile) {
            const QByteArray remaining = reply->readAll();
            if (!remaining.isEmpty()) {
                m_downloadFile->write(remaining);
            }
            m_downloadFile->flush();
            m_downloadFile->close();
        }

        if (m_cancelled) return;

        if (reply->error() != QNetworkReply::NoError) {
            const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QString msg = httpCode > 0
                ? QStringLiteral("Download failed for %1 (HTTP %2).").arg(engineToKey(engine)).arg(httpCode)
                : QStringLiteral("Download failed for %1: %2").arg(engineToKey(engine), reply->errorString());
            failAll(msg);
            return;
        }

        extractAndFinishCurrent(engine, asset, archivePath);
    });
}

void CoreInstaller::extractAndFinishCurrent(VpnEngineType engine, const CoreReleaseAsset& asset, const QString& archivePath) {
    const QString name = engineToKey(engine);
    const double extractProg = (static_cast<double>(m_completedJobs) + 0.92) / static_cast<double>(std::max(1, m_totalJobs));
    setStatus(QStringLiteral("Extracting and installing %1...").arg(name), extractProg);

    const QString extractDir = m_tempDir->filePath(QStringLiteral("extracted"));
    const QString installDir = targetInstallDir();
    // Transfer temp dir lifetime to the extraction thread so cancel() cannot delete it mid-extraction
    std::shared_ptr<QTemporaryDir> tempDirGuard(m_tempDir.release());

    QThread* worker = QThread::create([this, engine, asset, archivePath, extractDir, installDir, tempDirGuard]() {
        Q_UNUSED(tempDirGuard);
        QString err;
        QString installedPath;
        bool ok = extractArchiveSync(archivePath, extractDir, &err);
        if (ok) {
            ok = installExtractedCore(engine, extractDir, installDir, &installedPath, &err);
        }

        QMetaObject::invokeMethod(this, [this, engine, asset, ok, installedPath, err]() {
            if (m_cancelled) return;
            if (!ok) {
                failAll(err);
                return;
            }

            m_completedJobs++;
            const QString label = asset.tagName.isEmpty()
                ? engineToKey(engine)
                : QStringLiteral("%1 (%2)").arg(engineToKey(engine), asset.tagName);
            m_installedSummary.append(label);
            VoidRayLogger::instance().i(
                QStringLiteral("CoreInstaller"),
                QStringLiteral("Installed %1 at %2").arg(label, installedPath));
            emit coreInstalled(engine, installedPath, asset.tagName);

            startNextInQueue();
        }, Qt::QueuedConnection);
    });
    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

void CoreInstaller::failAll(const QString& error) {
    cleanupActiveTransfer();
    m_queue.clear();
    m_isInstalling = false;
    m_progress = -1.0;
    m_lastError = error;
    m_statusText = error;
    VoidRayLogger::instance().e(QStringLiteral("CoreInstaller"), error);
    emit stateChanged();
    emit allFinished(false, error);
}

void CoreInstaller::cleanupActiveTransfer() {
    if (m_activeReply) {
        m_activeReply->disconnect(this);
        m_activeReply->abort();
        m_activeReply->deleteLater();
        m_activeReply = nullptr;
    }
    if (m_downloadFile) {
        if (m_downloadFile->isOpen()) m_downloadFile->close();
        m_downloadFile.reset();
    }
    m_tempDir.reset();
}

void CoreInstaller::setStatus(const QString& text, double progressValue) {
    m_statusText = text;
    m_progress = progressValue;
    emit stateChanged();
}

} // namespace VoidRay
