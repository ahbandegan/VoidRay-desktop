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
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTcpServer>
#include <QUrl>
#include <algorithm>
#include <string>

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#endif

namespace VoidRay {

namespace {

int findFreeLocalPort(int preferred) {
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

#ifdef Q_OS_LINUX
QString findSystemBinary(const QString& name) {
    const QString found = QStandardPaths::findExecutable(name);
    if (!found.isEmpty()) return found;
    const QStringList extraDirs = {
        QStringLiteral("/usr/sbin"),
        QStringLiteral("/sbin"),
        QStringLiteral("/usr/bin"),
        QStringLiteral("/bin"),
    };
    for (const auto& dir : extraDirs) {
        const QString candidate = QDir(dir).filePath(name);
        if (QFileInfo::exists(candidate) && QFileInfo(candidate).isExecutable()) {
            return candidate;
        }
    }
    return QString();
}

bool isPolkitAgentMissingError(const QString& stderrText) {
    return stderrText.contains(QStringLiteral("No authentication agent"), Qt::CaseInsensitive) ||
           stderrText.contains(QStringLiteral("polkit"), Qt::CaseInsensitive) ||
           stderrText.contains(QStringLiteral("cannot open display"), Qt::CaseInsensitive);
}
#endif

bool ensureBinaryExecutable(const QString& path) {
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) return false;
    if (fi.isExecutable()) return true;
    const QFileDevice::Permissions perms = QFile::permissions(path)
        | QFileDevice::ExeOwner
        | QFileDevice::ExeGroup
        | QFileDevice::ExeOther;
    QFile::setPermissions(path, perms);
    return QFileInfo(path).isExecutable();
}

} // namespace

QProcessEnvironment CoreProcessManager::cleanHostEnvironment() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (env.contains(QStringLiteral("VOIDRAY_ORIG_LD_LIBRARY_PATH"))) {
        const QString orig = env.value(QStringLiteral("VOIDRAY_ORIG_LD_LIBRARY_PATH"));
        if (orig.isEmpty()) {
            env.remove(QStringLiteral("LD_LIBRARY_PATH"));
        } else {
            env.insert(QStringLiteral("LD_LIBRARY_PATH"), orig);
        }
        env.remove(QStringLiteral("QT_PLUGIN_PATH"));
        env.remove(QStringLiteral("QML_IMPORT_PATH"));
        env.remove(QStringLiteral("QML2_IMPORT_PATH"));
    }
    return env;
}

CoreProcessManager::CoreProcessManager(QObject* parent) : QObject(parent) {
    // Local 127.0.0.1 API polling must never go through OS system proxy
    m_nam.setProxy(QNetworkProxy::NoProxy);
    m_statsTimer.setInterval(Constants::StatsPollIntervalMs);
    connect(&m_statsTimer, &QTimer::timeout, this, &CoreProcessManager::pollStats);
}

CoreProcessManager::~CoreProcessManager() {
    m_stoppingIntentionally = true;
    m_statsTimer.stop();
    m_systemProxy.disable();
    if (m_elevateProcess) {
        if (m_elevateProcess->state() != QProcess::NotRunning) {
            m_elevateProcess->kill();
            m_elevateProcess->waitForFinished(500);
        }
    }
    if (m_process && m_process->state() != QProcess::NotRunning) {
        if (m_isElevatedHelper) {
            m_process->closeWriteChannel();
            m_process->waitForFinished(2500);
        }
        if (m_process->state() != QProcess::NotRunning) {
#ifdef Q_OS_WIN
            m_process->kill();
            m_process->waitForFinished(1000);
#else
            m_process->terminate();
            if (!m_process->waitForFinished(1500)) {
                m_process->kill();
                m_process->waitForFinished(500);
            }
#endif
        }
    }
    cleanupRuntimeConfig();
}

bool CoreProcessManager::isRunningAsRoot() {
#ifdef Q_OS_UNIX
    return geteuid() == 0;
#elif defined(Q_OS_WIN)
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) {
        return false;
    }
    TOKEN_ELEVATION elevation{};
    DWORD size = 0;
    const BOOL ok = GetTokenInformation(token, TokenElevation, &elevation, sizeof(elevation), &size);
    CloseHandle(token);
    return ok && elevation.TokenIsElevated != 0;
#else
    return false;
#endif
}

bool CoreProcessManager::hasTunCapability(VpnEngineType engine, const AppSettings& settings) {
#if defined(Q_OS_LINUX)
    if (isRunningAsRoot()) return true;
    if (engine != VpnEngineType::SingBox) {
        // Xray TUN requires configuring ip addr / ip route / ip rule via elevated helper
        return false;
    }

    const QString bin = resolveCoreBinary(engine, settings);
    if (bin.isEmpty()) return false;
    const QString canonical = QFileInfo(bin).canonicalFilePath();
    const QString getcapBin = findSystemBinary(QStringLiteral("getcap"));
    if (getcapBin.isEmpty() || canonical.isEmpty()) return false;

    QProcess p;
    p.setProcessEnvironment(cleanHostEnvironment());
    p.start(getcapBin, {canonical});
    if (!p.waitForFinished(1500)) {
        p.kill();
        return false;
    }
    const QString out = QString::fromUtf8(p.readAllStandardOutput());
    return out.contains(QStringLiteral("cap_net_admin"), Qt::CaseInsensitive);
#elif defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    Q_UNUSED(engine);
    Q_UNUSED(settings);
    return isRunningAsRoot();
#else
    Q_UNUSED(engine);
    Q_UNUSED(settings);
    return true;
#endif
}

void CoreProcessManager::grantTunCapabilityAsync(
    VpnEngineType engine,
    const AppSettings& settings,
    std::function<void(bool ok, bool needsPasswordFallback, const QString& message)> callback) {
#if defined(Q_OS_LINUX)
    if (hasTunCapability(engine, settings)) {
        if (callback) callback(true, false, QStringLiteral("TUN permission is already granted"));
        return;
    }
    if (engine != VpnEngineType::SingBox) {
        if (callback) callback(true, false, QStringLiteral("Xray TUN will request elevation when connecting"));
        return;
    }

    const QString bin = resolveCoreBinary(engine, settings);
    if (bin.isEmpty()) {
        if (callback) callback(false, false, QStringLiteral("sing-box binary is not installed yet"));
        return;
    }

    const QString canonical = QFileInfo(bin).canonicalFilePath();
    const QString pkexecBin = findSystemBinary(QStringLiteral("pkexec"));
    const QString setcapBin = findSystemBinary(QStringLiteral("setcap"));
    if (setcapBin.isEmpty()) {
        if (callback) {
            callback(false, false, QStringLiteral("Could not find 'setcap' on this system."));
        }
        return;
    }
    if (pkexecBin.isEmpty()) {
        const bool hasSudo = !findSystemBinary(QStringLiteral("sudo")).isEmpty();
        if (callback) {
            callback(false, hasSudo, QStringLiteral("Desktop Polkit ('pkexec') is unavailable."));
        }
        return;
    }

    if (m_elevateProcess) {
        if (m_elevateProcess->state() != QProcess::NotRunning) {
            m_elevateProcess->kill();
            m_elevateProcess->waitForFinished(500);
        }
        m_elevateProcess->deleteLater();
    }

    VoidRayLogger::instance().i(
        QStringLiteral("TUN"),
        QStringLiteral("Requesting one-time CAP_NET_ADMIN capability for %1").arg(canonical));

    m_elevateProcess = new QProcess(this);
    m_elevateProcess->setProcessEnvironment(cleanHostEnvironment());
    connect(m_elevateProcess, &QProcess::finished, this, [this, engine, settings, callback](int exitCode, QProcess::ExitStatus exitStatus) {
        QProcess* proc = m_elevateProcess;
        m_elevateProcess = nullptr;
        const QString stderrText = proc ? QString::fromUtf8(proc->readAllStandardError()).trimmed() : QString();
        if (proc) proc->deleteLater();

        if (exitStatus == QProcess::NormalExit && exitCode == 0 && hasTunCapability(engine, settings)) {
            VoidRayLogger::instance().i(QStringLiteral("TUN"), QStringLiteral("TUN capability granted successfully"));
            emit tunCapabilityChanged();
            if (callback) callback(true, false, QStringLiteral("TUN permission granted"));
            return;
        }

        if (isPolkitAgentMissingError(stderrText)) {
            const bool hasSudo = !findSystemBinary(QStringLiteral("sudo")).isEmpty();
            VoidRayLogger::instance().w(QStringLiteral("TUN"), QStringLiteral("No Polkit authentication agent detected; password fallback available"));
            if (callback) {
                callback(false, hasSudo, QStringLiteral("No desktop Polkit authentication agent is running."));
            }
            return;
        }

        if (exitCode == 126 || exitCode == 127) {
            if (callback) callback(false, false, QStringLiteral("TUN permission request was cancelled"));
            return;
        }

        const QString err = stderrText.isEmpty()
            ? QStringLiteral("Failed to grant TUN capability (exit code %1)").arg(exitCode)
            : QStringLiteral("Failed to grant TUN capability: %1").arg(stderrText);
        VoidRayLogger::instance().w(QStringLiteral("TUN"), err);
        if (callback) callback(false, false, err);
    });

    m_elevateProcess->start(pkexecBin, {
        setcapBin,
        QStringLiteral("cap_net_admin,cap_net_bind_service,cap_net_raw=+ep"),
        canonical,
    });
#elif defined(Q_OS_WIN)
    Q_UNUSED(engine);
    Q_UNUSED(settings);
    if (isRunningAsRoot()) {
        if (callback) callback(true, false, QStringLiteral("Running with Administrator privileges"));
        return;
    }
    const QString exePath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const std::wstring wExe = exePath.toStdWString();
    HINSTANCE res = ShellExecuteW(nullptr, L"runas", wExe.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<INT_PTR>(res) > 32) {
        VoidRayLogger::instance().i(QStringLiteral("TUN"), QStringLiteral("Relaunching VoidRay as Administrator for TUN Mode"));
        if (callback) callback(true, false, QStringLiteral("Restarting VoidRay as Administrator..."));
        QTimer::singleShot(150, qApp, &QCoreApplication::quit);
    } else {
        VoidRayLogger::instance().w(QStringLiteral("TUN"), QStringLiteral("Administrator elevation (UAC) was cancelled or blocked"));
        if (callback) callback(false, false, QStringLiteral("Administrator permission was cancelled. Use Proxy Mode or run VoidRay as Administrator."));
    }
#else
    Q_UNUSED(engine);
    Q_UNUSED(settings);
    if (callback) callback(true, false, QStringLiteral("TUN mode ready"));
#endif
}

void CoreProcessManager::grantTunCapabilityWithPasswordAsync(
    VpnEngineType engine,
    const AppSettings& settings,
    const QString& password,
    std::function<void(bool ok, const QString& message)> callback) {
#if defined(Q_OS_LINUX)
    if (hasTunCapability(engine, settings)) {
        if (callback) callback(true, QStringLiteral("TUN permission is already granted"));
        return;
    }
    const QString bin = resolveCoreBinary(engine, settings);
    if (bin.isEmpty()) {
        if (callback) callback(false, QStringLiteral("Core binary is not installed yet"));
        return;
    }
    const QString canonical = QFileInfo(bin).canonicalFilePath();
    const QString sudoBin = findSystemBinary(QStringLiteral("sudo"));
    const QString setcapBin = findSystemBinary(QStringLiteral("setcap"));
    if (sudoBin.isEmpty() || setcapBin.isEmpty()) {
        if (callback) callback(false, QStringLiteral("Could not find 'sudo' or 'setcap' on this system."));
        return;
    }

    if (m_elevateProcess) {
        if (m_elevateProcess->state() != QProcess::NotRunning) {
            m_elevateProcess->kill();
            m_elevateProcess->waitForFinished(500);
        }
        m_elevateProcess->deleteLater();
    }

    m_elevateProcess = new QProcess(this);
    m_elevateProcess->setProcessEnvironment(cleanHostEnvironment());
    connect(m_elevateProcess, &QProcess::finished, this, [this, engine, settings, callback](int exitCode, QProcess::ExitStatus exitStatus) {
        QProcess* proc = m_elevateProcess;
        m_elevateProcess = nullptr;
        const QString stderrText = proc ? QString::fromUtf8(proc->readAllStandardError()).trimmed() : QString();
        if (proc) proc->deleteLater();

        if (exitStatus == QProcess::NormalExit && exitCode == 0 && hasTunCapability(engine, settings)) {
            VoidRayLogger::instance().i(QStringLiteral("TUN"), QStringLiteral("TUN capability granted successfully via sudo"));
            emit tunCapabilityChanged();
            if (callback) callback(true, QStringLiteral("TUN permission granted"));
            return;
        }
        const QString err = stderrText.contains(QStringLiteral("incorrect password"), Qt::CaseInsensitive) ||
                            stderrText.contains(QStringLiteral("try again"), Qt::CaseInsensitive)
            ? QStringLiteral("Incorrect administrator password.")
            : (stderrText.isEmpty()
                ? QStringLiteral("Administrator authorization failed (exit code %1)").arg(exitCode)
                : QStringLiteral("Administrator authorization failed: %1").arg(stderrText));
        if (callback) callback(false, err);
    });

    m_elevateProcess->start(sudoBin, {
        QStringLiteral("-S"),
        QStringLiteral("-k"),
        QStringLiteral("-p"),
        QString(),
        setcapBin,
        QStringLiteral("cap_net_admin,cap_net_bind_service,cap_net_raw=+ep"),
        canonical,
    });
    if (m_elevateProcess->waitForStarted(2000)) {
        const QByteArray payload = (password + QLatin1Char('\n')).toUtf8();
        m_elevateProcess->write(payload);
        m_elevateProcess->closeWriteChannel();
    }
#else
    Q_UNUSED(engine);
    Q_UNUSED(settings);
    Q_UNUSED(password);
    if (callback) callback(true, QStringLiteral("TUN mode ready"));
#endif
}

QString CoreProcessManager::resolveCoreBinary(VpnEngineType engine, const AppSettings& settings) {
    const QString custom = engine == VpnEngineType::SingBox
        ? settings.singBoxBinaryPath.trimmed()
        : settings.xrayBinaryPath.trimmed();
    if (!custom.isEmpty() && ensureBinaryExecutable(custom)) {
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
            if (ensureBinaryExecutable(path)) {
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
    p.setProcessEnvironment(cleanHostEnvironment());
    p.start(bin, {QStringLiteral("version")});
    if (!p.waitForFinished(2000)) {
        p.kill();
        return QStringLiteral("Installed (%1)").arg(QFileInfo(bin).fileName());
    }
    const QString out = QString::fromUtf8(p.readAllStandardOutput()).trimmed();
    const QString firstLine = out.section(QLatin1Char('\n'), 0, 0).trimmed();
    return firstLine.isEmpty() ? QFileInfo(bin).fileName() : firstLine;
}

void CoreProcessManager::connectProfile(const ServerProfile& profile, const AppSettings& settings, const QString& sudoPassword) {
    if ((m_process && m_process->state() != QProcess::NotRunning) ||
        (m_elevateProcess && m_elevateProcess->state() != QProcess::NotRunning)) {
        disconnectVpn();
    }

    m_stoppingIntentionally = false;
    m_isElevatedHelper = false;
    m_waitingForTunReady = false;
    m_lastStderrSummary.clear();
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

#if defined(Q_OS_LINUX)
    if (settings.proxyMode == ProxyMode::Tun) {
        if (engine == VpnEngineType::SingBox) {
            if (hasTunCapability(engine, settings)) {
                launchCoreProcess();
                return;
            }
            if (!sudoPassword.isEmpty()) {
                grantTunCapabilityWithPasswordAsync(engine, settings, sudoPassword, [this, sudoPassword](bool ok, const QString& msg) {
                    if (m_stoppingIntentionally) return;
                    if (ok) {
                        launchCoreProcess();
                    } else if (msg.contains(QStringLiteral("Incorrect"), Qt::CaseInsensitive)) {
                        cleanupRuntimeConfig();
                        setState(ConnectionStateKind::Disconnected);
                        emit tunElevationNeedsPassword(msg);
                    } else {
                        launchElevatedHelper(false, sudoPassword);
                    }
                });
                return;
            }
            const QString pkexecBin = findSystemBinary(QStringLiteral("pkexec"));
            const QString setcapBin = findSystemBinary(QStringLiteral("setcap"));
            if (!pkexecBin.isEmpty() && !setcapBin.isEmpty()) {
                // One-time capability grant so sing-box can create TUN interface cleanly as user
                grantTunCapabilityAsync(engine, settings, [this](bool ok, bool needsPasswordFallback, const QString& msg) {
                    if (m_stoppingIntentionally) return;
                    if (ok) {
                        launchCoreProcess();
                    } else if (needsPasswordFallback) {
                        cleanupRuntimeConfig();
                        setState(ConnectionStateKind::Disconnected);
                        emit tunElevationNeedsPassword(msg);
                    } else if (msg.contains(QStringLiteral("cancelled"), Qt::CaseInsensitive)) {
                        cleanupRuntimeConfig();
                        setState(ConnectionStateKind::Disconnected);
                    } else {
                        // Fallback to pkexec elevated helper if filesystem doesn't support setcap
                        VoidRayLogger::instance().w(
                            QStringLiteral("TUN"),
                            QStringLiteral("setcap unavailable (%1); falling back to pkexec TUN helper").arg(msg));
                        launchElevatedHelper(false);
                    }
                });
                return;
            }
            if (!pkexecBin.isEmpty()) {
                launchElevatedHelper(false);
                return;
            }
            if (!findSystemBinary(QStringLiteral("sudo")).isEmpty()) {
                cleanupRuntimeConfig();
                setState(ConnectionStateKind::Disconnected);
                emit tunElevationNeedsPassword(QStringLiteral("Administrator password is required to enable TUN mode."));
                return;
            }
            cleanupRuntimeConfig();
            const QString msg = QStringLiteral("TUN mode requires root privileges or 'pkexec'.");
            VoidRayLogger::instance().e(QStringLiteral("TUN"), msg);
            setState(ConnectionStateKind::Error, msg);
            return;
        } else {
            // Xray-core TUN needs elevated ip addr/route/rule configuration
            launchElevatedHelper(true, sudoPassword);
            return;
        }
    }
#endif

    launchCoreProcess();
}

void CoreProcessManager::launchCoreProcess() {
    setState(ConnectionStateKind::Connecting);
    m_isElevatedHelper = false;
    m_waitingForTunReady = false;

    const VpnEngineType engine = m_activeSettings.selectedEngine;
    const QString modeTag = m_activeSettings.proxyMode == ProxyMode::Tun
        ? QStringLiteral("TUN")
        : (m_activeSettings.proxyMode == ProxyMode::SystemProxy ? QStringLiteral("Proxy") : QStringLiteral("Local"));
    VoidRayLogger::instance().i(
        QStringLiteral("Engine"),
        QStringLiteral("Starting %1 [%2] for '%3' (%4:%5)")
            .arg(engineToKey(engine), modeTag, m_activeProfile.name, m_activeProfile.serverAddress)
            .arg(m_activeProfile.serverPort));

    if (m_process) {
        m_process->deleteLater();
    }
    m_process = new QProcess(this);
    m_process->setProcessEnvironment(cleanHostEnvironment());
    connect(m_process, &QProcess::started, this, &CoreProcessManager::onProcessStarted);
    connect(m_process, &QProcess::finished, this, &CoreProcessManager::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &CoreProcessManager::onProcessError);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &CoreProcessManager::onReadyReadStdout);
    connect(m_process, &QProcess::readyReadStandardError, this, &CoreProcessManager::onReadyReadStderr);

    const QStringList args = {QStringLiteral("run"), QStringLiteral("-c"), m_runtimeConfigPath};
    m_process->start(m_activeBinary, args);
}

void CoreProcessManager::launchElevatedHelper(bool isXrayTun, const QString& sudoPassword) {
#if defined(Q_OS_LINUX)
    const QString pkexecBin = isRunningAsRoot() ? QString() : findSystemBinary(QStringLiteral("pkexec"));
    const QString sudoBin = isRunningAsRoot() ? QString() : findSystemBinary(QStringLiteral("sudo"));
    if (!isRunningAsRoot() && pkexecBin.isEmpty() && sudoPassword.isEmpty()) {
        if (!sudoBin.isEmpty()) {
            cleanupRuntimeConfig();
            setState(ConnectionStateKind::Disconnected);
            emit tunElevationNeedsPassword(QStringLiteral("Administrator password is required to enable TUN mode."));
            return;
        }
        cleanupRuntimeConfig();
        const QString msg = QStringLiteral("TUN mode requires administrator privileges (pkexec/sudo not found).");
        VoidRayLogger::instance().e(QStringLiteral("TUN"), msg);
        setState(ConnectionStateKind::Error, msg);
        return;
    }

    const QString runtimeDir = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("runtime"));
    QDir().mkpath(runtimeDir);
    m_runtimeHelperPath = QDir(runtimeDir).filePath(QStringLiteral("voidray_tun_helper.sh"));

    QString script;
    if (isXrayTun) {
        const bool bypassLan = m_activeSettings.bypassLan || m_activeSettings.routingMode != RoutingMode::Global;
        script = QStringLiteral(
            "#!/bin/sh\n"
            "set -u\n"
            "BIN=\"$1\"\n"
            "CFG=\"$2\"\n"
            "IFACE=\"%1\"\n"
            "TUN_ADDR=\"%2\"\n"
            "BYPASS_LAN=\"%3\"\n"
            "FWMARK=\"0x%4\"\n"
            "RT_TABLE=\"%5\"\n"
            "CORE_PID=\"\"\n"
            "WATCHER_PID=\"\"\n"
            "CLEANED=0\n"
            "clear_rules() {\n"
            "  ip rule del pref 9000 table \"$RT_TABLE\" 2>/dev/null || true\n"
            "  for cidr in 10.0.0.0/8 172.16.0.0/12 192.168.0.0/16; do\n"
            "    ip rule del pref 8995 to \"$cidr\" lookup main 2>/dev/null || true\n"
            "  done\n"
            "  ip rule del pref 8994 dport 53 lookup \"$RT_TABLE\" 2>/dev/null || true\n"
            "  for cidr in 127.0.0.0/8 169.254.0.0/16 224.0.0.0/4 255.255.255.255/32; do\n"
            "    ip rule del pref 8992 to \"$cidr\" lookup main 2>/dev/null || true\n"
            "  done\n"
            "  ip rule del pref 8990 fwmark \"$FWMARK\" lookup main 2>/dev/null || true\n"
            "  ip route flush table \"$RT_TABLE\" 2>/dev/null || true\n"
            "}\n"
            "cleanup() {\n"
            "  [ \"$CLEANED\" -eq 1 ] && return\n"
            "  CLEANED=1\n"
            "  [ -n \"$WATCHER_PID\" ] && kill \"$WATCHER_PID\" 2>/dev/null || true\n"
            "  clear_rules\n"
            "  if [ -n \"$CORE_PID\" ] && kill -0 \"$CORE_PID\" 2>/dev/null; then\n"
            "    kill -TERM \"$CORE_PID\" 2>/dev/null || true\n"
            "    i=0\n"
            "    while [ $i -lt 15 ] && kill -0 \"$CORE_PID\" 2>/dev/null; do\n"
            "      sleep 0.1\n"
            "      i=$((i + 1))\n"
            "    done\n"
            "    kill -KILL \"$CORE_PID\" 2>/dev/null || true\n"
            "  fi\n"
            "}\n"
            "trap 'cleanup; exit 0' TERM INT\n"
            "clear_rules\n"
            "\"$BIN\" run -c \"$CFG\" &\n"
            "CORE_PID=$!\n"
            "i=0\n"
            "while [ $i -lt 30 ]; do\n"
            "  if ! kill -0 \"$CORE_PID\" 2>/dev/null; then\n"
            "    wait \"$CORE_PID\"\n"
            "    RC=$?\n"
            "    cleanup\n"
            "    exit \"${RC:-1}\"\n"
            "  fi\n"
            "  if ip link show \"$IFACE\" >/dev/null 2>&1; then\n"
            "    break\n"
            "  fi\n"
            "  sleep 0.1\n"
            "  i=$((i + 1))\n"
            "done\n"
            "if ! ip link show \"$IFACE\" >/dev/null 2>&1; then\n"
            "  echo \"ERROR: TUN interface $IFACE was not created by xray\" >&2\n"
            "  cleanup\n"
            "  exit 1\n"
            "fi\n"
            "ip addr replace \"$TUN_ADDR\" dev \"$IFACE\"\n"
            "ip link set dev \"$IFACE\" up\n"
            "sysctl -w \"net.ipv4.conf.$IFACE.rp_filter=0\" >/dev/null 2>&1 || true\n"
            "ip route replace default dev \"$IFACE\" table \"$RT_TABLE\"\n"
            "ip rule add pref 8990 fwmark \"$FWMARK\" lookup main\n"
            "for cidr in 127.0.0.0/8 169.254.0.0/16 224.0.0.0/4 255.255.255.255/32; do\n"
            "  ip rule add pref 8992 to \"$cidr\" lookup main\n"
            "done\n"
            "ip rule add pref 8994 dport 53 lookup \"$RT_TABLE\" 2>/dev/null || true\n"
            "if [ \"$BYPASS_LAN\" = \"1\" ]; then\n"
            "  for cidr in 10.0.0.0/8 172.16.0.0/12 192.168.0.0/16; do\n"
            "    ip rule add pref 8995 to \"$cidr\" lookup main\n"
            "  done\n"
            "fi\n"
            "ip rule add pref 9000 lookup \"$RT_TABLE\"\n"
            "echo \"VOIDRAY_TUN_READY\"\n"
            "( while kill -0 \"$CORE_PID\" 2>/dev/null; do sleep 0.3; done; kill -USR1 $$ 2>/dev/null ) &\n"
            "WATCHER_PID=$!\n"
            "trap 'cleanup; exit 1' USR1\n"
            "cat >/dev/null\n"
            "cleanup\n"
            "exit 0\n")
            .arg(QString::fromLatin1(Constants::XrayTunInterfaceName),
                 QString::fromLatin1(Constants::SingBoxTunIpv4),
                 bypassLan ? QStringLiteral("1") : QStringLiteral("0"),
                 QString::number(Constants::XrayTunFwMark, 16),
                 QString::number(Constants::XrayTunRouteTable));
    } else {
        script = QStringLiteral(
            "#!/bin/sh\n"
            "set -u\n"
            "BIN=\"$1\"\n"
            "CFG=\"$2\"\n"
            "CORE_PID=\"\"\n"
            "WATCHER_PID=\"\"\n"
            "CLEANED=0\n"
            "cleanup() {\n"
            "  [ \"$CLEANED\" -eq 1 ] && return\n"
            "  CLEANED=1\n"
            "  [ -n \"$WATCHER_PID\" ] && kill \"$WATCHER_PID\" 2>/dev/null || true\n"
            "  if [ -n \"$CORE_PID\" ] && kill -0 \"$CORE_PID\" 2>/dev/null; then\n"
            "    kill -TERM \"$CORE_PID\" 2>/dev/null || true\n"
            "    i=0\n"
            "    while [ $i -lt 20 ] && kill -0 \"$CORE_PID\" 2>/dev/null; do\n"
            "      sleep 0.1\n"
            "      i=$((i + 1))\n"
            "    done\n"
            "    kill -KILL \"$CORE_PID\" 2>/dev/null || true\n"
            "  fi\n"
            "}\n"
            "trap 'cleanup; exit 0' TERM INT\n"
            "\"$BIN\" run -c \"$CFG\" &\n"
            "CORE_PID=$!\n"
            "sleep 0.4\n"
            "if ! kill -0 \"$CORE_PID\" 2>/dev/null; then\n"
            "  wait \"$CORE_PID\"\n"
            "  exit $?\n"
            "fi\n"
            "echo \"VOIDRAY_TUN_READY\"\n"
            "( while kill -0 \"$CORE_PID\" 2>/dev/null; do sleep 0.3; done; kill -USR1 $$ 2>/dev/null ) &\n"
            "WATCHER_PID=$!\n"
            "trap 'cleanup; exit 1' USR1\n"
            "cat >/dev/null\n"
            "cleanup\n"
            "exit 0\n");
    }

    QFile hf(m_runtimeHelperPath);
    if (!hf.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        cleanupRuntimeConfig();
        setState(ConnectionStateKind::Error, QStringLiteral("Failed to write TUN helper script"));
        return;
    }
    hf.write(script.toUtf8());
    hf.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    hf.close();

    setState(ConnectionStateKind::Connecting);
    m_isElevatedHelper = true;
    m_waitingForTunReady = true;

    VoidRayLogger::instance().i(
        QStringLiteral("TUN"),
        QStringLiteral("Starting elevated %1 TUN for '%2'")
            .arg(engineToKey(m_activeSettings.selectedEngine), m_activeProfile.name));

    if (m_process) {
        m_process->deleteLater();
    }
    m_process = new QProcess(this);
    m_process->setProcessEnvironment(cleanHostEnvironment());
    connect(m_process, &QProcess::started, this, &CoreProcessManager::onProcessStarted);
    connect(m_process, &QProcess::finished, this, &CoreProcessManager::onProcessFinished);
    connect(m_process, &QProcess::errorOccurred, this, &CoreProcessManager::onProcessError);
    connect(m_process, &QProcess::readyReadStandardOutput, this, &CoreProcessManager::onReadyReadStdout);
    connect(m_process, &QProcess::readyReadStandardError, this, &CoreProcessManager::onReadyReadStderr);

    if (isRunningAsRoot()) {
        m_process->start(QStringLiteral("/bin/sh"), {m_runtimeHelperPath, m_activeBinary, m_runtimeConfigPath});
    } else if (!sudoPassword.isEmpty() && !sudoBin.isEmpty()) {
        m_process->start(sudoBin, {
            QStringLiteral("-S"),
            QStringLiteral("-k"),
            QStringLiteral("-p"),
            QString(),
            QStringLiteral("/bin/sh"),
            m_runtimeHelperPath,
            m_activeBinary,
            m_runtimeConfigPath,
        });
        if (m_process->waitForStarted(2000)) {
            const QByteArray payload = (sudoPassword + QLatin1Char('\n')).toUtf8();
            m_process->write(payload);
        }
    } else {
        m_process->start(pkexecBin, {QStringLiteral("/bin/sh"), m_runtimeHelperPath, m_activeBinary, m_runtimeConfigPath});
    }
#else
    Q_UNUSED(isXrayTun);
    Q_UNUSED(sudoPassword);
    launchCoreProcess();
#endif
}

void CoreProcessManager::disconnectVpn() {
    if (m_state == ConnectionStateKind::Disconnected &&
        (!m_process || m_process->state() == QProcess::NotRunning) &&
        (!m_elevateProcess || m_elevateProcess->state() == QProcess::NotRunning)) {
        return;
    }

    m_stoppingIntentionally = true;
    m_waitingForTunReady = false;
    setState(ConnectionStateKind::Disconnecting);
    m_statsTimer.stop();
    m_systemProxy.disable();
    finalizeSessionRecord();

    if (m_elevateProcess && m_elevateProcess->state() != QProcess::NotRunning) {
        m_elevateProcess->terminate();
        if (!m_elevateProcess->waitForFinished(1000)) {
            m_elevateProcess->kill();
            m_elevateProcess->waitForFinished(500);
        }
    }

    if (m_process && m_process->state() != QProcess::NotRunning) {
        if (m_isElevatedHelper) {
            // Closing stdin signals the elevated helper to tear down routes & terminate the core cleanly
            m_process->closeWriteChannel();
            m_process->waitForFinished(3500);
        }
        if (m_process->state() != QProcess::NotRunning) {
#ifdef Q_OS_WIN
            m_process->kill();
            m_process->waitForFinished(1500);
#else
            m_process->terminate();
            if (!m_process->waitForFinished(2000)) {
                m_process->kill();
                m_process->waitForFinished(1000);
            }
#endif
        }
    }

    m_isElevatedHelper = false;
    cleanupRuntimeConfig();
    m_connectedSinceMs = 0;
    m_stats = VpnStatistics{};
    emit statsUpdated(m_stats);
    setState(ConnectionStateKind::Disconnected);
    VoidRayLogger::instance().i(QStringLiteral("Engine"), QStringLiteral("Disconnected"));
}

void CoreProcessManager::onProcessStarted() {
    if (m_waitingForTunReady) {
        // Elevated TUN helper will print VOIDRAY_TUN_READY once Polkit auth & interface setup complete
        return;
    }

    const int settleMs = m_activeSettings.proxyMode == ProxyMode::Tun ? 500 : 350;
    QTimer::singleShot(settleMs, this, [this]() {
        if (m_stoppingIntentionally || !m_process || m_process->state() != QProcess::Running) {
            return;
        }
        markConnected();
    });
}

void CoreProcessManager::markConnected() {
    m_waitingForTunReady = false;
    m_connectedSinceMs = QDateTime::currentMSecsSinceEpoch();
    if (m_activeSettings.proxyMode == ProxyMode::SystemProxy) {
        const int httpPort = m_activeSettings.selectedEngine == VpnEngineType::SingBox
            ? m_activeSettings.localSocksPort
            : m_activeSettings.localHttpPort;
        m_systemProxy.enable(QStringLiteral("127.0.0.1"), httpPort, m_activeSettings.localSocksPort);
    } else {
        m_systemProxy.disable();
    }
    setState(ConnectionStateKind::Connected);
    m_statsTimer.start();
    VoidRayLogger::instance().i(
        QStringLiteral("Engine"),
        QStringLiteral("Connected via %1 (%2)")
            .arg(engineToKey(m_activeSettings.selectedEngine),
                 m_activeSettings.proxyMode == ProxyMode::Tun ? QStringLiteral("TUN Mode") : QStringLiteral("Proxy Mode")));
}

void CoreProcessManager::onProcessFinished(int exitCode, QProcess::ExitStatus exitStatus) {
    m_statsTimer.stop();
    m_systemProxy.disable();
    const bool wasWaitingForElevatedTun = m_waitingForTunReady && m_isElevatedHelper;
    m_waitingForTunReady = false;
    m_isElevatedHelper = false;

    if (m_stoppingIntentionally) {
        cleanupRuntimeConfig();
        return;
    }

    finalizeSessionRecord();
    cleanupRuntimeConfig();
    m_connectedSinceMs = 0;
    m_stats = VpnStatistics{};
    emit statsUpdated(m_stats);

    if (wasWaitingForElevatedTun) {
#ifdef Q_OS_LINUX
        if (isPolkitAgentMissingError(m_lastStderrSummary) && !findSystemBinary(QStringLiteral("sudo")).isEmpty()) {
            setState(ConnectionStateKind::Disconnected);
            emit tunElevationNeedsPassword(QStringLiteral("No desktop Polkit authentication agent is running."));
            return;
        }
        if (m_lastStderrSummary.contains(QStringLiteral("incorrect password"), Qt::CaseInsensitive) ||
            m_lastStderrSummary.contains(QStringLiteral("try again"), Qt::CaseInsensitive)) {
            setState(ConnectionStateKind::Disconnected);
            emit tunElevationNeedsPassword(QStringLiteral("Incorrect administrator password."));
            return;
        }
#endif
        if (exitCode == 126 || exitCode == 127) {
            const QString msg = QStringLiteral("TUN authorization cancelled");
            VoidRayLogger::instance().w(QStringLiteral("TUN"), msg);
            setState(ConnectionStateKind::Disconnected);
            return;
        }
    }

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
        m_waitingForTunReady = false;
        m_isElevatedHelper = false;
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
        const QString trimmed = line.trimmed();
        if (m_waitingForTunReady && trimmed == QStringLiteral("VOIDRAY_TUN_READY")) {
            markConnected();
            continue;
        }
        VoidRayLogger::instance().i(engineToKey(m_activeSettings.selectedEngine), trimmed);
    }
}

void CoreProcessManager::onReadyReadStderr() {
    if (!m_process) return;
    const QString text = QString::fromUtf8(m_process->readAllStandardError());
    for (const QString& line : text.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const QString trimmed = line.trimmed();
        m_lastStderrSummary = trimmed;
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
    if (!m_runtimeHelperPath.isEmpty() && QFile::exists(m_runtimeHelperPath)) {
        QFile::remove(m_runtimeHelperPath);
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
