#include "engine/CoreProcessManager.h"
#include "core/Constants.h"
#include "core/VoidRayLogger.h"
#include "data/UniversalConfigBuilder.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpServer>
#include <QUrl>
#include <algorithm>

namespace VoidRay {

static int findFreeLocalPort(int preferred) {
    QTcpServer probe;
    if (probe.listen(QHostAddress::LocalHost, static_cast<quint16>(preferred))) {
        const int port = probe.serverPort();
        probe.close();
        return port;
    }
    if (probe.listen(QHostAddress::LocalHost, 0)) {
        const int port = probe.serverPort();
        probe.close();
        return port;
    }
    return preferred;
}

CoreProcessManager::CoreProcessManager(QObject* parent) : QObject(parent) {
    m_statsTimer.setInterval(Constants::StatsPollIntervalMs);
    connect(&m_statsTimer, &QTimer::timeout, this, &CoreProcessManager::pollStats);
}

CoreProcessManager::~CoreProcessManager() {
    m_stoppingIntentionally = true;
    m_statsTimer.stop();
    m_systemProxy.disable();
    if (m_process) {
        if (m_process->state() != QProcess::NotRunning) {
            m_process->terminate();
            if (!m_process->waitForFinished(1500)) {
                m_process->kill();
                m_process->waitForFinished(500);
            }
        }
    }
    cleanupRuntimeConfig();
}

QString CoreProcessManager::resolveCoreBinary(VpnEngineType engine, const AppSettings& settings) {
    const QString custom = engine == VpnEngineType::SingBox
        ? settings.singBoxBinaryPath.trimmed()
        : settings.xrayBinaryPath.trimmed();
    if (!custom.isEmpty() && QFileInfo::exists(custom) && QFileInfo(custom).isExecutable()) {
        return custom;
    }

    const QStringList candidates = engine == VpnEngineType::SingBox
        ? QStringList{QStringLiteral("sing-box"), QStringLiteral("sing-box.exe")}
        : QStringList{QStringLiteral("xray"), QStringLiteral("xray.exe")};

    const QString appDir = QCoreApplication::applicationDirPath();
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QStringList searchDirs = {
        QDir(appDir).filePath(QStringLiteral("cores")),
        appDir,
        QDir(dataDir).filePath(QStringLiteral("cores")),
    };

    for (const auto& dir : searchDirs) {
        for (const auto& name : candidates) {
            const QString path = QDir(dir).filePath(name);
            if (QFileInfo::exists(path) && QFileInfo(path).isExecutable()) {
                return path;
            }
        }
    }

    for (const auto& name : candidates) {
        const QString found = QStandardPaths::findExecutable(name);
        if (!found.isEmpty()) return found;
    }
    return QString();
}

QString CoreProcessManager::queryCoreVersion(VpnEngineType engine, const AppSettings& settings) {
    const QString bin = resolveCoreBinary(engine, settings);
    if (bin.isEmpty()) {
        return QStringLiteral("Not installed (place %1 in PATH or cores/)")
            .arg(engine == VpnEngineType::SingBox ? QStringLiteral("sing-box") : QStringLiteral("xray"));
    }

    QProcess p;
    p.start(bin, {QStringLiteral("version")});
    if (!p.waitForFinished(2000)) {
        p.kill();
        return QStringLiteral("Installed (%1)").arg(QFileInfo(bin).fileName());
    }
    const QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    const QString firstLine = out.section(QLatin1Char('\n'), 0, 0).trimmed();
    return firstLine.isEmpty() ? QFileInfo(bin).fileName() : firstLine;
}

void CoreProcessManager::connectProfile(const ServerProfile& profile, const AppSettings& settings) {
    if (m_process && m_process->state() != QProcess::NotRunning) {
        disconnectVpn();
    }

    m_stoppingIntentionally = false;
    m_activeProfile = profile;
    m_activeSettings = settings;
    m_stats = VpnStatistics{};
    m_prevDownBytes = 0;
    m_prevUpBytes = 0;
    m_connectedSinceMs = 0;

    setState(ConnectionStateKind::Preparing);

    const VpnEngineType engine = settings.selectedEngine;
    m_activeBinary = resolveCoreBinary(engine, settings);
    if (m_activeBinary.isEmpty()) {
        const QString name = engine == VpnEngineType::SingBox ? QStringLiteral("sing-box") : QStringLiteral("xray");
        const QString msg = QStringLiteral("%1 binary not found. Install '%1' in PATH or set its path in Settings.").arg(name);
        VoidRayLogger::instance().e(QStringLiteral("Engine"), msg);
        setState(ConnectionStateKind::Error, msg);
        return;
    }

    ConfigBuildResult built;
    if (engine == VpnEngineType::SingBox) {
        m_clashApiPort = findFreeLocalPort(Constants::DefaultClashApiPort);
        m_xrayApiPort = 0;
        built = UniversalConfigBuilder::buildSingBoxJson(profile, settings, m_clashApiPort);
    } else {
        m_clashApiPort = 0;
        m_xrayApiPort = findFreeLocalPort(Constants::DefaultXrayApiPort);
        built = UniversalConfigBuilder::buildXrayJson(profile, settings, m_xrayApiPort);
    }

    if (!built.ok) {
        VoidRayLogger::instance().e(QStringLiteral("Config"), built.error);
        setState(ConnectionStateKind::Error, built.error);
        return;
    }

    const QString runtimeDir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("runtime"));
    QDir().mkpath(runtimeDir);
    m_runtimeConfigPath = QDir(runtimeDir).filePath(QStringLiteral("active_config.json"));

    QFile f(m_runtimeConfigPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        const QString msg = QStringLiteral("Failed to write runtime config file");
        VoidRayLogger::instance().e(QStringLiteral("Engine"), msg);
        setState(ConnectionStateKind::Error, msg);
        return;
    }
    f.write(built.json.toUtf8());
    f.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner);
    f.close();

    setState(ConnectionStateKind::Connecting);
    VoidRayLogger::instance().i(
        QStringLiteral("Engine"),
        QStringLiteral("Starting %1 for '%2' (%3:%4)")
            .arg(engineToKey(engine), profile.name, profile.serverAddress)
            .arg(profile.serverPort));

    if (m_process) {
        m_process->deleteLater();
    }
    m_process = new QProcess(this);
    connect(m_process, &QProcess::started, this, &CoreProcessManager::onProcessStarted);
    connect(m_process, &QProcess::finished, this, &CoreProcessManager::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &CoreProcessManager::onProcessError);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &CoreProcessManager::onReadyReadStdout);
    connect(m_process, &QProcess::readyReadStandardError, this, &CoreProcessManager::onReadyReadStderr);

    const QStringList args = {QStringLiteral("run"), QStringLiteral("-c"), m_runtimeConfigPath};
    m_process->start(m_activeBinary, args);
}

void CoreProcessManager::disconnectVpn() {
    if (m_state == ConnectionStateKind::Disconnected && (!m_process || m_process->state() == QProcess::NotRunning)) {
        return;
    }

    m_stoppingIntentionally = true;
    setState(ConnectionStateKind::Disconnecting);
    m_statsTimer.stop();
    m_systemProxy.disable();
    finalizeSessionRecord();

    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->terminate();
        if (!m_process->waitForFinished(2000)) {
            m_process->kill();
            m_process->waitForFinished(1000);
        }
    }

    cleanupRuntimeConfig();
    m_connectedSinceMs = 0;
    m_stats = VpnStatistics{};
    emit statsUpdated(m_stats);
    setState(ConnectionStateKind::Disconnected);
    VoidRayLogger::instance().i(QStringLiteral("Engine"), QStringLiteral("Disconnected"));
}

void CoreProcessManager::onProcessStarted() {
    // Wait briefly (350ms) to verify process did not immediately crash on config error
    QTimer::singleShot(350, this, [this]() {
        if (m_stoppingIntentionally || !m_process || m_process->state() != QProcess::Running) {
            return;
        }
        m_connectedSinceMs = QDateTime::currentMSecsSinceEpoch();
        if (m_activeSettings.proxyMode == ProxyMode::SystemProxy) {
            const int httpPort = m_activeSettings.selectedEngine == VpnEngineType::SingBox
                ? m_activeSettings.localSocksPort
                : m_activeSettings.localHttpPort;
            m_systemProxy.enable(QStringLiteral("127.0.0.1"), httpPort, m_activeSettings.localSocksPort);
        }
        setState(ConnectionStateKind::Connected);
        m_statsTimer.start();
        VoidRayLogger::instance().i(
            QStringLiteral("Engine"),
            QStringLiteral("Connected via %1").arg(engineToKey(m_activeSettings.selectedEngine)));
    });
}

void CoreProcessManager::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    m_statsTimer.stop();
    m_systemProxy.disable();

    if (m_stoppingIntentionally) {
        cleanupRuntimeConfig();
        return;
    }

    finalizeSessionRecord();
    cleanupRuntimeConfig();
    m_connectedSinceMs = 0;
    m_stats = VpnStatistics{};
    emit statsUpdated(m_stats);

    const QString msg = QStringLiteral("%1 exited unexpectedly (code %2%3)")
        .arg(engineToKey(m_activeSettings.selectedEngine))
        .arg(exitCode)
        .arg(exitStatus == QProcess::CrashExit ? QStringLiteral(", crashed") : QString());
    VoidRayLogger::instance().e(QStringLiteral("Engine"), msg);
    setState(ConnectionStateKind::Error, msg);
}

void CoreProcessManager::onProcessError(QProcess::ProcessError error) {
    if (m_stoppingIntentionally) return;
    if (error == QProcess::FailedToStart) {
        m_statsTimer.stop();
        m_systemProxy.disable();
        cleanupRuntimeConfig();
        const QString msg = QStringLiteral("Failed to launch %1 executable").arg(m_activeBinary);
        VoidRayLogger::instance().e(QStringLiteral("Engine"), msg);
        setState(ConnectionStateKind::Error, msg);
    }
}

void CoreProcessManager::onReadyReadStdout() {
    if (!m_process) return;
    const QString text = QString::fromUtf8(m_process->readAllStandardOutput());
    for (const QString& line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        VoidRayLogger::instance().i(engineToKey(m_activeSettings.selectedEngine), line.trimmed());
    }
}

void CoreProcessManager::onReadyReadStderr() {
    if (!m_process) return;
    const QString text = QString::fromUtf8(m_process->readAllStandardError());
    for (const QString& line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString trimmed = line.trimmed();
        if (trimmed.contains(QStringLiteral("FATAL"), Qt::CaseInsensitive) ||
            trimmed.contains(QStringLiteral("ERROR"), Qt::CaseInsensitive)) {
            VoidRayLogger::instance().e(engineToKey(m_activeSettings.selectedEngine), trimmed);
        } else {
            VoidRayLogger::instance().w(engineToKey(m_activeSettings.selectedEngine), trimmed);
        }
    }
}

void CoreProcessManager::pollStats() {
    if (m_state != ConnectionStateKind::Connected) return;
    m_stats.connectedDurationMs = std::max<qint64>(0, QDateTime::currentMSecsSinceEpoch() - m_connectedSinceMs);

    if (m_activeSettings.selectedEngine == VpnEngineType::SingBox && m_clashApiPort > 0) {
        pollSingBoxStats();
    } else if (m_activeSettings.selectedEngine == VpnEngineType::Xray && m_xrayApiPort > 0) {
        pollXrayStats();
    } else {
        emit statsUpdated(m_stats);
    }
}

void CoreProcessManager::pollSingBoxStats() {
    if (m_statsRequestInFlight) {
        emit statsUpdated(m_stats);
        return;
    }
    m_statsRequestInFlight = true;

    QNetworkRequest req{QUrl(QStringLiteral("http://127.0.0.1:%1/connections").arg(m_clashApiPort))};
    req.setTransferTimeout(800);
    QNetworkReply* reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        m_statsRequestInFlight = false;
        reply->deleteLater();
        if (m_state != ConnectionStateKind::Connected) return;

        if (reply->error() == QNetworkReply::NoError) {
            const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
            const qint64 downTotal = static_cast<qint64>(obj.value(QStringLiteral("downloadTotal")).toDouble(0));
            const qint64 upTotal = static_cast<qint64>(obj.value(QStringLiteral("uploadTotal")).toDouble(0));
            m_stats.downloadSpeedBytesPerSec = std::max<qint64>(0, downTotal - m_prevDownBytes);
            m_stats.uploadSpeedBytesPerSec = std::max<qint64>(0, upTotal - m_prevUpBytes);
            m_prevDownBytes = downTotal;
            m_prevUpBytes = upTotal;
            m_stats.downloadBytes = downTotal;
            m_stats.uploadBytes = upTotal;
        }
        m_stats.connectedDurationMs = std::max<qint64>(0, QDateTime::currentMSecsSinceEpoch() - m_connectedSinceMs);
        emit statsUpdated(m_stats);
    });
}

void CoreProcessManager::pollXrayStats() {
    if (m_statsRequestInFlight || m_activeBinary.isEmpty()) {
        emit statsUpdated(m_stats);
        return;
    }
    m_statsRequestInFlight = true;

    auto* proc = new QProcess(this);
    connect(proc, &QProcess::finished, this, [this, proc](int exitCode, QProcess::ExitStatus) {
        m_statsRequestInFlight = false;
        proc->deleteLater();
        if (m_state != ConnectionStateKind::Connected) return;

        if (exitCode == 0) {
            const QString out = QString::fromUtf8(proc->readAllStandardOutput());
            const QJsonObject obj = QJsonDocument::fromJson(out.toUtf8()).object();
            const QJsonArray statsArr = obj.value(QStringLiteral("stat")).toArray();
            qint64 downTotal = m_prevDownBytes;
            qint64 upTotal = m_prevUpBytes;
            for (const auto& item : statsArr) {
                const QJsonObject s = item.toObject();
                const QString name = s.value(QStringLiteral("name")).toString();
                const qint64 val = static_cast<qint64>(s.value(QStringLiteral("value")).toDouble(0));
                if (name.contains(QStringLiteral("outbound>>>proxy>>>traffic>>>downlink"))) downTotal = val;
                else if (name.contains(QStringLiteral("outbound>>>proxy>>>traffic>>>uplink"))) upTotal = val;
            }
            m_stats.downloadSpeedBytesPerSec = std::max<qint64>(0, downTotal - m_prevDownBytes);
            m_stats.uploadSpeedBytesPerSec = std::max<qint64>(0, upTotal - m_prevUpBytes);
            m_prevDownBytes = downTotal;
            m_prevUpBytes = upTotal;
            m_stats.downloadBytes = downTotal;
            m_stats.uploadBytes = upTotal;
        }
        m_stats.connectedDurationMs = std::max<qint64>(0, QDateTime::currentMSecsSinceEpoch() - m_connectedSinceMs);
        emit statsUpdated(m_stats);
    });
    proc->start(m_activeBinary, {
        QStringLiteral("api"),
        QStringLiteral("statsquery"),
        QStringLiteral("-s"),
        QStringLiteral("127.0.0.1:%1").arg(m_xrayApiPort),
    });
}

void CoreProcessManager::setState(ConnectionStateKind state, const QString& errorMessage) {
    m_state = state;
    m_errorMessage = errorMessage;
    emit stateChanged(m_state, m_errorMessage);
}

void CoreProcessManager::cleanupRuntimeConfig() {
    if (!m_runtimeConfigPath.isEmpty() && QFile::exists(m_runtimeConfigPath)) {
        QFile::remove(m_runtimeConfigPath);
    }
}

void CoreProcessManager::finalizeSessionRecord() {
    if (m_connectedSinceMs <= 0) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const qint64 dur = std::max<qint64>(0, now - m_connectedSinceMs);
    if (dur < 1000 && m_stats.downloadBytes == 0 && m_stats.uploadBytes == 0) {
        return;
    }

    TrafficRecord rec;
    rec.profileId = m_activeProfile.id;
    rec.profileName = m_activeProfile.name;
    rec.engineType = m_activeSettings.selectedEngine;
    rec.downloadBytes = m_stats.downloadBytes;
    rec.uploadBytes = m_stats.uploadBytes;
    rec.durationMs = dur;
    rec.startedAtMs = m_connectedSinceMs;
    rec.endedAtMs = now;
    emit sessionRecorded(rec);
}

} // namespace VoidRay
