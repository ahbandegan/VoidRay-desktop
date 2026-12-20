#include "engine/RealDelayTester.h"
#include "core/Constants.h"
#include "core/VoidRayLogger.h"
#include "data/UniversalConfigBuilder.h"
#include "engine/CoreProcessManager.h"

#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QProcess>
#include <QStandardPaths>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QTimer>
#include <QUuid>
#include <memory>
#include <vector>

namespace VoidRay {

RealDelayTester::RealDelayTester(QObject* parent) : QObject(parent) {}

QList<int> RealDelayTester::allocateFreePorts(int count) {
    std::vector<std::unique_ptr<QTcpServer>> servers;
    QList<int> ports;
    for (int i = 0; i < count; ++i) {
        auto srv = std::make_unique<QTcpServer>();
        if (srv->listen(QHostAddress::LocalHost, 0)) {
            ports.append(srv->serverPort());
            servers.push_back(std::move(srv));
        }
    }
    for (auto& s : servers) s->close();
    return ports;
}

qint64 RealDelayTester::runTcpPing(const QString& host, int port, int timeoutMs) {
    if (host.trimmed().isEmpty() || port <= 0) return -1;
    QTcpSocket sock;
    QElapsedTimer timer;
    timer.start();
    sock.connectToHost(host, static_cast<quint16>(port));
    if (!sock.waitForConnected(timeoutMs)) {
        return -1;
    }
    const qint64 elapsed = timer.elapsed();
    sock.abort();
    return std::max<qint64>(1, elapsed);
}

qint64 RealDelayTester::runWarmHttpProxyPing(int localHttpProxyPort, const QString& testUrl, int timeoutMs) {
    QNetworkAccessManager nam;
    nam.setProxy(QNetworkProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), static_cast<quint16>(localHttpProxyPort)));

    const QUrl url(testUrl.trimmed().isEmpty() ? QString::fromLatin1(Constants::DefaultPingUrl) : testUrl.trimmed());

    auto sendProbe = [&nam, &url, timeoutMs](qint64* elapsedOut) -> bool {
        QNetworkRequest req(url);
        req.setTransferTimeout(timeoutMs);
        req.setRawHeader("Connection", "keep-alive");
        QElapsedTimer timer;
        timer.start();
        QNetworkReply* reply = nam.head(req);
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();
        const qint64 ms = timer.elapsed();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const bool ok = (reply->error() == QNetworkReply::NoError) || (code >= 200 && code < 400);
        reply->deleteLater();
        if (elapsedOut) *elapsedOut = std::max<qint64>(1, ms);
        return ok;
    };

    // Request #1: warm up tunnel + TLS handshake
    qint64 coldMs = -1;
    if (!sendProbe(&coldMs)) {
        return -1;
    }

    // Request #2: steady-state 1-RTT real delay (matches Android SingBoxRealDelayTester)
    qint64 warmMs = -1;
    if (sendProbe(&warmMs)) {
        return warmMs;
    }
    return coldMs;
}

void RealDelayTester::testProfile(
    const ServerProfile& profile,
    const AppSettings& settings,
    std::function<void(const QString&, qint64)> onResult) {
    testBatch({profile}, settings, std::move(onResult), nullptr);
}

void RealDelayTester::testBatch(
    const QList<ServerProfile>& profiles,
    const AppSettings& settings,
    std::function<void(const QString&, qint64)> onEachResult,
    std::function<void()> onFinished) {
    if (profiles.isEmpty()) {
        if (onFinished) onFinished();
        return;
    }

    const QString singBoxBin = CoreProcessManager::resolveCoreBinary(VpnEngineType::SingBox, settings);
    const QString pingUrl = settings.pingTestUrl;

    QThread* worker = QThread::create([this, profiles, settings, singBoxBin, pingUrl, onEachResult, onFinished]() {
        if (!singBoxBin.isEmpty()) {
            // Chunk into batches of 12 concurrent local ports via sing-box
            constexpr int kChunkSize = 12;
            for (int start = 0; start < profiles.size(); start += kChunkSize) {
                const QList<ServerProfile> chunk = profiles.mid(start, kChunkSize);
                const QList<int> ports = allocateFreePorts(chunk.size());
                QList<QPair<ServerProfile, int>> targets;
                for (int i = 0; i < std::min(chunk.size(), ports.size()); ++i) {
                    targets.append({chunk[i], ports[i]});
                }

                const auto [cfgJson, portMap] = UniversalConfigBuilder::buildSingBoxPingJson(targets, settings);
                const QString cfgPath = QDir::temp().filePath(
                    QStringLiteral("voidray_ping_%1.json").arg(QUuid::createUuid().toString(QUuid::Id128)));
                QFile f(cfgPath);
                if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    f.write(cfgJson.toUtf8());
                    f.close();
                }

                QProcess proc;
                proc.setProcessEnvironment(CoreProcessManager::cleanHostEnvironment());
                proc.start(singBoxBin, {QStringLiteral("run"), QStringLiteral("-c"), cfgPath});
                const bool started = proc.waitForStarted(1500);
                if (started) {
                    // Wait for first local port to open (up to 800ms)
                    if (!portMap.isEmpty()) {
                        const int firstPort = portMap.first();
                        for (int tries = 0; tries < 16; ++tries) {
                            QTcpSocket probe;
                            probe.connectToHost(QStringLiteral("127.0.0.1"), static_cast<quint16>(firstPort));
                            if (probe.waitForConnected(50)) {
                                probe.abort();
                                break;
                            }
                            QThread::msleep(50);
                        }
                    }

                    for (const auto& p : chunk) {
                        qint64 latency = -1;
                        if (portMap.contains(p.id)) {
                            latency = runWarmHttpProxyPing(portMap.value(p.id), pingUrl, Constants::DefaultPingTimeoutMs);
                        }
                        if (onEachResult) {
                            QMetaObject::invokeMethod(this, [onEachResult, id = p.id, latency]() {
                                onEachResult(id, latency);
                            }, Qt::QueuedConnection);
                        }
                    }

#ifdef Q_OS_WIN
                    proc.kill();
                    proc.waitForFinished(500);
#else
                    proc.terminate();
                    if (!proc.waitForFinished(1000)) {
                        proc.kill();
                        proc.waitForFinished(500);
                    }
#endif
                } else {
                    for (const auto& p : chunk) {
                        const qint64 latency = runTcpPing(p.serverAddress, p.serverPort, Constants::DefaultPingTimeoutMs);
                        if (onEachResult) {
                            QMetaObject::invokeMethod(this, [onEachResult, id = p.id, latency]() {
                                onEachResult(id, latency);
                            }, Qt::QueuedConnection);
                        }
                    }
                }
                QFile::remove(cfgPath);
            }
        } else {
            VoidRayLogger::instance().i(QStringLiteral("Ping"), QStringLiteral("Core binary not found; using TCP connect latency fallback"));
            for (const auto& p : profiles) {
                const qint64 latency = runTcpPing(p.serverAddress, p.serverPort, Constants::DefaultPingTimeoutMs);
                if (onEachResult) {
                    QMetaObject::invokeMethod(this, [onEachResult, id = p.id, latency]() {
                        onEachResult(id, latency);
                    }, Qt::QueuedConnection);
                }
            }
        }

        if (onFinished) {
            QMetaObject::invokeMethod(this, [onFinished]() {
                onFinished();
            }, Qt::QueuedConnection);
        }
    });

    connect(worker, &QThread::finished, worker, &QObject::deleteLater);
    worker->start();
}

} // namespace VoidRay
