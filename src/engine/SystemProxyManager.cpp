#include "engine/SystemProxyManager.h"
#include "core/VoidRayLogger.h"
#include "engine/CoreProcessManager.h"

#include <QProcess>
#include <QStandardPaths>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <wininet.h>
#include <QSettings>
#endif

namespace VoidRay {

namespace {
#if defined(Q_OS_LINUX) || defined(Q_OS_MACOS)
void runHostCommand(const QString& program, const QStringList& args) {
    QProcess p;
    p.setProcessEnvironment(CoreProcessManager::cleanHostEnvironment());
    p.start(program, args);
    if (!p.waitForFinished(3000)) {
        p.kill();
    }
}
#endif

#if defined(Q_OS_WIN)
void notifyWindowsProxyChanged() {
    InternetSetOptionW(nullptr, INTERNET_OPTION_SETTINGS_CHANGED, nullptr, 0);
    InternetSetOptionW(nullptr, INTERNET_OPTION_REFRESH, nullptr, 0);
}
#endif
} // namespace

SystemProxyManager::~SystemProxyManager() {
    if (m_active) {
        disable();
    }
}

bool SystemProxyManager::enable(const QString& host, int httpPort, int socksPort) {
    bool applied = false;

#if defined(Q_OS_LINUX)
    if (!QStandardPaths::findExecutable(QStringLiteral("gsettings")).isEmpty()) {
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy"), QStringLiteral("mode"), QStringLiteral("manual")});
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy.http"), QStringLiteral("host"), host});
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy.http"), QStringLiteral("port"), QString::number(httpPort)});
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy.https"), QStringLiteral("host"), host});
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy.https"), QStringLiteral("port"), QString::number(httpPort)});
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy.socks"), QStringLiteral("host"), host});
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy.socks"), QStringLiteral("port"), QString::number(socksPort)});
        applied = true;
    }

    const QString kwrite = !QStandardPaths::findExecutable(QStringLiteral("kwriteconfig6")).isEmpty()
        ? QStringLiteral("kwriteconfig6")
        : QStandardPaths::findExecutable(QStringLiteral("kwriteconfig5"));
    if (!kwrite.isEmpty()) {
        const QString httpVal = QStringLiteral("http://%1:%2").arg(host).arg(httpPort);
        const QString socksVal = QStringLiteral("socks://%1:%2").arg(host).arg(socksPort);
        runHostCommand(kwrite, {QStringLiteral("--file"), QStringLiteral("kioslaverc"), QStringLiteral("--group"), QStringLiteral("Proxy Settings"), QStringLiteral("--key"), QStringLiteral("ProxyType"), QStringLiteral("1")});
        runHostCommand(kwrite, {QStringLiteral("--file"), QStringLiteral("kioslaverc"), QStringLiteral("--group"), QStringLiteral("Proxy Settings"), QStringLiteral("--key"), QStringLiteral("httpProxy"), httpVal});
        runHostCommand(kwrite, {QStringLiteral("--file"), QStringLiteral("kioslaverc"), QStringLiteral("--group"), QStringLiteral("Proxy Settings"), QStringLiteral("--key"), QStringLiteral("httpsProxy"), httpVal});
        runHostCommand(kwrite, {QStringLiteral("--file"), QStringLiteral("kioslaverc"), QStringLiteral("--group"), QStringLiteral("Proxy Settings"), QStringLiteral("--key"), QStringLiteral("socksProxy"), socksVal});
        applied = true;
    }
#elif defined(Q_OS_WIN)
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings"), QSettings::NativeFormat);
    reg.setValue(QStringLiteral("ProxyEnable"), 1);
    reg.setValue(QStringLiteral("ProxyServer"), QStringLiteral("%1:%2").arg(host).arg(httpPort));
    reg.setValue(QStringLiteral("ProxyOverride"), QStringLiteral("localhost;127.*;10.*;172.16.*;192.168.*;<local>"));
    reg.sync();
    notifyWindowsProxyChanged();
    applied = true;
#elif defined(Q_OS_MACOS)
    runHostCommand(QStringLiteral("networksetup"), {QStringLiteral("-setwebproxy"), QStringLiteral("Wi-Fi"), host, QString::number(httpPort)});
    runHostCommand(QStringLiteral("networksetup"), {QStringLiteral("-setsecurewebproxy"), QStringLiteral("Wi-Fi"), host, QString::number(httpPort)});
    runHostCommand(QStringLiteral("networksetup"), {QStringLiteral("-setsocksfirewallproxy"), QStringLiteral("Wi-Fi"), host, QString::number(socksPort)});
    applied = true;
#endif

    m_active = true;
    VoidRayLogger::instance().i(
        QStringLiteral("SystemProxy"),
        applied
            ? QStringLiteral("Enabled system proxy (HTTP %1:%2, SOCKS5 %1:%3)").arg(host).arg(httpPort).arg(socksPort)
            : QStringLiteral("Local proxy active at HTTP %1:%2, SOCKS5 %1:%3 (no desktop proxy daemon detected)").arg(host).arg(httpPort).arg(socksPort));
    return applied;
}

void SystemProxyManager::disable() {
    if (!m_active) return;

#if defined(Q_OS_LINUX)
    if (!QStandardPaths::findExecutable(QStringLiteral("gsettings")).isEmpty()) {
        runHostCommand(QStringLiteral("gsettings"), {QStringLiteral("set"), QStringLiteral("org.gnome.system.proxy"), QStringLiteral("mode"), QStringLiteral("none")});
    }
    const QString kwrite = !QStandardPaths::findExecutable(QStringLiteral("kwriteconfig6")).isEmpty()
        ? QStringLiteral("kwriteconfig6")
        : QStandardPaths::findExecutable(QStringLiteral("kwriteconfig5"));
    if (!kwrite.isEmpty()) {
        runHostCommand(kwrite, {QStringLiteral("--file"), QStringLiteral("kioslaverc"), QStringLiteral("--group"), QStringLiteral("Proxy Settings"), QStringLiteral("--key"), QStringLiteral("ProxyType"), QStringLiteral("0")});
    }
#elif defined(Q_OS_WIN)
    QSettings reg(QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Internet Settings"), QSettings::NativeFormat);
    reg.setValue(QStringLiteral("ProxyEnable"), 0);
    reg.sync();
    notifyWindowsProxyChanged();
#elif defined(Q_OS_MACOS)
    runHostCommand(QStringLiteral("networksetup"), {QStringLiteral("-setwebproxystate"), QStringLiteral("Wi-Fi"), QStringLiteral("off")});
    runHostCommand(QStringLiteral("networksetup"), {QStringLiteral("-setsecurewebproxystate"), QStringLiteral("Wi-Fi"), QStringLiteral("off")});
    runHostCommand(QStringLiteral("networksetup"), {QStringLiteral("-setsocksfirewallproxystate"), QStringLiteral("Wi-Fi"), QStringLiteral("off")});
#endif

    m_active = false;
    VoidRayLogger::instance().i(QStringLiteral("SystemProxy"), QStringLiteral("System proxy disabled"));
}

} // namespace VoidRay
