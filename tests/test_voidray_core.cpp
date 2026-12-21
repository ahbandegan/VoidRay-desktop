#include <QtTest>

#include "controller/VoidRayController.h"
#include "core/Formatters.h"
#include "core/MaterialIconRenderer.h"
#include "core/Models.h"
#include "core/VoidRayLogger.h"
#include "data/DatabaseManager.h"
#include "data/ShareLinkParser.h"
#include "data/SubscriptionDecoder.h"
#include "data/SubscriptionFetcher.h"
#include "data/UniversalConfigBuilder.h"
#include "engine/CoreInstaller.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>

using namespace VoidRay;

class TestVoidRayCore : public QObject {
    Q_OBJECT

private slots:
    void testVlessRealityParse() {
        const QString uri = QStringLiteral(
            "vless://11111111-2222-3333-4444-555555555555@de.example.com:443"
            "?encryption=none&flow=xtls-rprx-vision&security=reality&sni=www.cloudflare.com"
            "&fp=chrome&pbk=PUBKEY123&sid=abcd&type=tcp#Germany%20Reality");
        const auto res = ShareLinkParser::parse(uri);
        QVERIFY2(res.ok, qPrintable(res.error));
        QCOMPARE(res.outbound.protocol, ProxyProtocol::Vless);
        QCOMPARE(res.outbound.server, QStringLiteral("de.example.com"));
        QCOMPARE(res.outbound.port, 443);
        QCOMPARE(res.outbound.uuid, QStringLiteral("11111111-2222-3333-4444-555555555555"));
        QCOMPARE(res.outbound.security, SecurityType::Reality);
        QCOMPARE(res.outbound.realityPublicKey, QStringLiteral("PUBKEY123"));
        QCOMPARE(res.outbound.realityShortId, QStringLiteral("abcd"));
        QCOMPARE(res.outbound.name, QStringLiteral("Germany Reality"));
    }

    void testVmessBase64Parse() {
        const QByteArray payload = R"({"v":"2","ps":"Netherlands WS","add":"nl.example.com","port":"443","id":"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee","aid":"0","net":"ws","type":"none","host":"cdn.example.com","path":"/ws","tls":"tls"})";
        const QString uri = QStringLiteral("vmess://") + QString::fromLatin1(payload.toBase64());
        const auto res = ShareLinkParser::parse(uri);
        QVERIFY2(res.ok, qPrintable(res.error));
        QCOMPARE(res.outbound.protocol, ProxyProtocol::Vmess);
        QCOMPARE(res.outbound.name, QStringLiteral("Netherlands WS"));
        QCOMPARE(res.outbound.transport, TransportType::Ws);
        QCOMPARE(res.outbound.security, SecurityType::Tls);
        QCOMPARE(res.outbound.path, QStringLiteral("/ws"));
    }

    void testShadowsocksAndHysteria2AndWireGuard() {
        const QString creds = QString::fromLatin1(QByteArray("aes-256-gcm:mysecret").toBase64());
        const auto ss = ShareLinkParser::parse(QStringLiteral("ss://%1@sg.example.com:8388#Singapore").arg(creds));
        QVERIFY2(ss.ok, qPrintable(ss.error));
        QCOMPARE(ss.outbound.protocol, ProxyProtocol::Shadowsocks);
        QCOMPARE(ss.outbound.encryption, QStringLiteral("aes-256-gcm"));
        QCOMPARE(ss.outbound.password, QStringLiteral("mysecret"));

        const auto hy2 = ShareLinkParser::parse(QStringLiteral("hy2://pass123@jp.example.com:443?sni=jp.example.com&obfs=salamander&obfs-password=obfspw#Tokyo"));
        QVERIFY2(hy2.ok, qPrintable(hy2.error));
        QCOMPARE(hy2.outbound.protocol, ProxyProtocol::Hysteria2);
        QCOMPARE(hy2.outbound.obfsType, QStringLiteral("salamander"));

        const auto wg = ShareLinkParser::parse(QStringLiteral("wg://PRIVKEY@1.2.3.4:51820?publickey=PUBKEY&psk=PSK123&reserved=1,2,3#Warp"));
        QVERIFY2(wg.ok, qPrintable(wg.error));
        QCOMPARE(wg.outbound.protocol, ProxyProtocol::WireGuard);
        QCOMPARE(wg.outbound.wireguardPresharedKey, QStringLiteral("PSK123"));
        QCOMPARE(wg.outbound.wireguardReserved, QList<int>({1, 2, 3}));
    }

    void testSubscriptionDecoderBase64AndMultiOutbound() {
        const QString rawLinks = QStringLiteral(
            "trojan://pw1@tr.example.com:443?sni=tr.example.com#Turkey%201\n"
            "trojan://pw2@us.example.com:443?sni=us.example.com#USA%201\n");
        const QString b64 = QString::fromLatin1(rawLinks.toUtf8().toBase64());

        const auto batch = SubscriptionDecoder::decode(b64, VpnEngineType::SingBox, QStringLiteral("sub1"));
        QVERIFY2(batch.ok, qPrintable(batch.error));
        QCOMPARE(batch.profiles.size(), 2);
        QCOMPARE(batch.profiles[0].name, QStringLiteral("Turkey 1"));
        QCOMPARE(batch.profiles[1].name, QStringLiteral("USA 1"));
    }

    void testConfigBuildersSingBoxAndXray() {
        ServerProfile p;
        p.name = QStringLiteral("Frankfurt");
        p.protocol = ProxyProtocol::Vless;
        p.serverAddress = QStringLiteral("de.example.com");
        p.serverPort = 443;
        p.rawUri = QStringLiteral("vless://11111111-2222-3333-4444-555555555555@de.example.com:443?security=reality&sni=example.com&pbk=PK&sid=12#Frankfurt");
        p.rawConfig = p.rawUri;

        AppSettings s;
        s.localSocksPort = 2080;
        s.localHttpPort = 2081;

        const auto sb = UniversalConfigBuilder::buildSingBoxJson(p, s, 9090);
        QVERIFY2(sb.ok, qPrintable(sb.error));
        const QJsonObject sbObj = QJsonDocument::fromJson(sb.json.toUtf8()).object();
        QVERIFY(sbObj.contains(QStringLiteral("inbounds")));
        QVERIFY(sbObj.contains(QStringLiteral("outbounds")));
        QVERIFY(sbObj.contains(QStringLiteral("experimental")));

        const auto xr = UniversalConfigBuilder::buildXrayJson(p, s, 10085);
        QVERIFY2(xr.ok, qPrintable(xr.error));
        const QJsonObject xrObj = QJsonDocument::fromJson(xr.json.toUtf8()).object();
        QVERIFY(xrObj.contains(QStringLiteral("routing")));
        QVERIFY(xrObj.contains(QStringLiteral("api")));
        QCOMPARE(xrObj.value(QStringLiteral("inbounds")).toArray().size(), 3);
    }

    void testFormattersAndRedaction() {
        // Stylized Unicode bold "Turkey" -> TR
        QCOMPARE(Formatters::detectCountryCode(QStringLiteral("𝗧𝘂𝗿𝗸𝗲𝘆 Node"), QStringLiteral("1.2.3.4")), QStringLiteral("TR"));
        QCOMPARE(Formatters::formatTimerHms(3661000), QStringLiteral("01:01:01"));
        QCOMPARE(Formatters::formatLiveSpeed(0), QStringLiteral("0.0 Mbps"));
        QCOMPARE(Formatters::formatBytes(1024 * 1024), QStringLiteral("1.0 MB"));

        const QString sanitized = VoidRayLogger::sanitize(
            QStringLiteral("Connecting vless://secret@host:443 uuid=11111111-2222-3333-4444-555555555555 password=topsecret"));
        QVERIFY(!sanitized.contains(QStringLiteral("topsecret")));
        QVERIFY(!sanitized.contains(QStringLiteral("11111111-2222-3333-4444-555555555555")));
        QVERIFY(sanitized.contains(QStringLiteral("[REDACTED]")));
    }

    void testUserInfoHeaderParsing() {
        const auto info = SubscriptionFetcher::parseUserInfoHeader(
            QStringLiteral("upload=1024; download=2048; total=1048576; expire=1800000000"));
        QCOMPARE(info.value(QStringLiteral("upload")), 1024LL);
        QCOMPARE(info.value(QStringLiteral("download")), 2048LL);
        QCOMPARE(info.value(QStringLiteral("total")), 1048576LL);
        QCOMPARE(info.value(QStringLiteral("expire")), 1800000000LL);
    }

    void testDatabaseCrud() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        DatabaseManager db(dir.filePath(QStringLiteral("test.db")));
        QVERIFY(db.initialize());

        ServerProfile p;
        p.name = QStringLiteral("Germany 1");
        p.protocol = ProxyProtocol::Vless;
        p.serverAddress = QStringLiteral("de.example.com");
        p.serverPort = 443;
        p.rawConfig = QStringLiteral("vless://test");
        QVERIFY(db.upsertProfile(p));
        QVERIFY(db.selectProfile(p.id));
        QVERIFY(db.setFavorite(p.id, true));
        QVERIFY(db.updateLatency(p.id, 78));

        const auto loaded = db.getProfileById(p.id);
        QVERIFY(loaded.has_value());
        QCOMPARE(loaded->isSelected, true);
        QCOMPARE(loaded->isFavorite, true);
        QCOMPARE(loaded->latencyMs.value_or(-1), 78LL);

        TrafficRecord rec;
        rec.profileId = p.id;
        rec.profileName = p.name;
        rec.downloadBytes = 50000;
        rec.uploadBytes = 10000;
        rec.durationMs = 60000;
        rec.startedAtMs = 1000;
        rec.endedAtMs = 61000;
        QVERIFY(db.insertTrafficRecord(rec));
        QCOMPARE(db.getTrafficRecords().size(), 1);
    }

    void testCoreInstallerAssetSelection() {
        const QByteArray singBoxRelease =
            "{\"tag_name\":\"v1.11.4\",\"assets\":["
            "{\"name\":\"sing-box-1.11.4-linux-amd64-musl.tar.gz\",\"browser_download_url\":\"https://example.com/musl.tar.gz\",\"size\":1000},"
            "{\"name\":\"sing-box-1.11.4-linux-amd64.tar.gz\",\"browser_download_url\":\"https://example.com/linux-amd64.tar.gz\",\"size\":25000000},"
            "{\"name\":\"sing-box-1.11.4-darwin-arm64.tar.gz\",\"browser_download_url\":\"https://example.com/darwin-arm64.tar.gz\",\"size\":24000000},"
            "{\"name\":\"sing-box-1.11.4-windows-amd64-legacy.zip\",\"browser_download_url\":\"https://example.com/win-legacy.zip\",\"size\":22000000},"
            "{\"name\":\"sing-box-1.11.4-windows-amd64.zip\",\"browser_download_url\":\"https://example.com/win-amd64.zip\",\"size\":26000000}"
            "]}";

        const auto sbLinux = CoreInstaller::selectAssetFromReleaseJson(VpnEngineType::SingBox, singBoxRelease, QStringLiteral("linux"), QStringLiteral("x86_64"));
        QVERIFY2(sbLinux.ok, qPrintable(sbLinux.error));
        QCOMPARE(sbLinux.tagName, QStringLiteral("v1.11.4"));
        QCOMPARE(sbLinux.assetName, QStringLiteral("sing-box-1.11.4-linux-amd64.tar.gz"));
        QCOMPARE(sbLinux.downloadUrl, QStringLiteral("https://example.com/linux-amd64.tar.gz"));

        const auto sbMac = CoreInstaller::selectAssetFromReleaseJson(VpnEngineType::SingBox, singBoxRelease, QStringLiteral("macos"), QStringLiteral("aarch64"));
        QVERIFY2(sbMac.ok, qPrintable(sbMac.error));
        QCOMPARE(sbMac.assetName, QStringLiteral("sing-box-1.11.4-darwin-arm64.tar.gz"));

        const auto sbWin = CoreInstaller::selectAssetFromReleaseJson(VpnEngineType::SingBox, singBoxRelease, QStringLiteral("windows"), QStringLiteral("x86_64"));
        QVERIFY2(sbWin.ok, qPrintable(sbWin.error));
        QCOMPARE(sbWin.assetName, QStringLiteral("sing-box-1.11.4-windows-amd64.zip"));

        const QByteArray xrayRelease =
            "{\"tag_name\":\"v25.2.21\",\"assets\":["
            "{\"name\":\"Xray-linux-64.zip.dgst\",\"browser_download_url\":\"https://example.com/xray.dgst\",\"size\":200},"
            "{\"name\":\"Xray-linux-64.zip\",\"browser_download_url\":\"https://example.com/Xray-linux-64.zip\",\"size\":18000000},"
            "{\"name\":\"Xray-macos-arm64-v8a.zip\",\"browser_download_url\":\"https://example.com/Xray-macos-arm64-v8a.zip\",\"size\":17000000},"
            "{\"name\":\"Xray-windows-64.zip\",\"browser_download_url\":\"https://example.com/Xray-windows-64.zip\",\"size\":19000000}"
            "]}";

        const auto xrLinux = CoreInstaller::selectAssetFromReleaseJson(VpnEngineType::Xray, xrayRelease, QStringLiteral("linux"), QStringLiteral("x86_64"));
        QVERIFY2(xrLinux.ok, qPrintable(xrLinux.error));
        QCOMPARE(xrLinux.assetName, QStringLiteral("Xray-linux-64.zip"));

        const auto xrMac = CoreInstaller::selectAssetFromReleaseJson(VpnEngineType::Xray, xrayRelease, QStringLiteral("darwin"), QStringLiteral("arm64"));
        QVERIFY2(xrMac.ok, qPrintable(xrMac.error));
        QCOMPARE(xrMac.assetName, QStringLiteral("Xray-macos-arm64-v8a.zip"));
    }

    void testCoreInstallerExtractAndInstall() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());

        // Create a dummy sing-box inside a nested folder and pack as .tar.gz
        const QString srcSub = tmp.filePath(QStringLiteral("src/sing-box-1.0-linux-amd64"));
        QVERIFY(QDir().mkpath(srcSub));
        const QString binName = CoreInstaller::coreBinaryFileName(VpnEngineType::SingBox);
        QFile dummyBin(QDir(srcSub).filePath(binName));
        QVERIFY(dummyBin.open(QIODevice::WriteOnly));
        dummyBin.write("#!/bin/sh\necho sing-box test\n");
        dummyBin.close();

        const QString tarPath = tmp.filePath(QStringLiteral("sing-box.tar.gz"));
        QProcess tarProc;
        tarProc.start(QStringLiteral("tar"), {QStringLiteral("-czf"), tarPath, QStringLiteral("-C"), tmp.filePath(QStringLiteral("src")), QStringLiteral("sing-box-1.0-linux-amd64")});
        QVERIFY(tarProc.waitForFinished(5000));
        QCOMPARE(tarProc.exitCode(), 0);

        const QString extractedDir = tmp.filePath(QStringLiteral("extracted"));
        QString err;
        QVERIFY2(CoreInstaller::extractArchiveSync(tarPath, extractedDir, &err), qPrintable(err));

        const QString installDir = tmp.filePath(QStringLiteral("installed_cores"));
        QString installedPath;
        QVERIFY2(CoreInstaller::installExtractedCore(VpnEngineType::SingBox, extractedDir, installDir, &installedPath, &err), qPrintable(err));
        QVERIFY(QFileInfo::exists(installedPath));
        QVERIFY(QFileInfo(installedPath).isExecutable());

        // Verify Xray binary + geoip.dat + geosite.dat installation
        const QString xrayExtractDir = tmp.filePath(QStringLiteral("xray_extracted"));
        QVERIFY(QDir().mkpath(xrayExtractDir));
        const QString xrayName = CoreInstaller::coreBinaryFileName(VpnEngineType::Xray);
        for (const QString& fn : {xrayName, QStringLiteral("geoip.dat"), QStringLiteral("geosite.dat")}) {
            QFile f(QDir(xrayExtractDir).filePath(fn));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("test-data");
            f.close();
        }
        QString installedXray;
        QVERIFY2(CoreInstaller::installExtractedCore(VpnEngineType::Xray, xrayExtractDir, installDir, &installedXray, &err), qPrintable(err));
        QVERIFY(QFileInfo::exists(installedXray));
        QVERIFY(QFileInfo(installedXray).isExecutable());
        QVERIFY(QFileInfo::exists(QDir(installDir).filePath(QStringLiteral("geoip.dat"))));
        QVERIFY(QFileInfo::exists(QDir(installDir).filePath(QStringLiteral("geosite.dat"))));
    }

    void testTunModeConfigs() {
        ServerProfile p;
        p.name = QStringLiteral("Frankfurt");
        p.protocol = ProxyProtocol::Vless;
        p.serverAddress = QStringLiteral("de.example.com");
        p.serverPort = 443;
        p.rawUri = QStringLiteral("vless://11111111-2222-3333-4444-555555555555@de.example.com:443?security=reality&sni=example.com&pbk=PK&sid=12#Frankfurt");
        p.rawConfig = p.rawUri;

        AppSettings s;
        s.proxyMode = ProxyMode::Tun;
        s.localSocksPort = 2080;
        s.localHttpPort = 2081;

        // sing-box TUN config
        const auto sb = UniversalConfigBuilder::buildSingBoxJson(p, s, 9090);
        QVERIFY2(sb.ok, qPrintable(sb.error));
        const QJsonObject sbObj = QJsonDocument::fromJson(sb.json.toUtf8()).object();
        const QJsonArray sbInbounds = sbObj.value(QStringLiteral("inbounds")).toArray();
        bool foundSbTun = false;
        for (const auto& v : sbInbounds) {
            const QJsonObject in = v.toObject();
            if (in.value(QStringLiteral("type")).toString() == QStringLiteral("tun")) {
                foundSbTun = true;
                QCOMPARE(in.value(QStringLiteral("stack")).toString(), QStringLiteral("gvisor"));
                QCOMPARE(in.value(QStringLiteral("auto_route")).toBool(), true);
                QCOMPARE(in.value(QStringLiteral("strict_route")).toBool(), true);
                QVERIFY(!in.contains(QStringLiteral("route_exclude_address")));
#if !defined(Q_OS_MACOS)
                QCOMPARE(in.value(QStringLiteral("interface_name")).toString(), QStringLiteral("voidray0"));
#endif
            }
        }
        QVERIFY(foundSbTun);

        // Verify sing-box TUN bootstrap DNS uses direct UDP (avoids local resolver deadlock)
        bool foundUdpLocalDns = false;
        for (const auto& v : sbObj.value(QStringLiteral("dns")).toObject().value(QStringLiteral("servers")).toArray()) {
            const QJsonObject srv = v.toObject();
            if (srv.value(QStringLiteral("tag")).toString() == QStringLiteral("local-dns")) {
                QCOMPARE(srv.value(QStringLiteral("type")).toString(), QStringLiteral("udp"));
                QVERIFY(!srv.value(QStringLiteral("server")).toString().isEmpty());
                foundUdpLocalDns = true;
            }
        }
        QVERIFY(foundUdpLocalDns);

        // Xray TUN config with fwmark loop prevention and DNS hijacking
        const auto xr = UniversalConfigBuilder::buildXrayJson(p, s, 10085);
        QVERIFY2(xr.ok, qPrintable(xr.error));
        const QJsonObject xrObj = QJsonDocument::fromJson(xr.json.toUtf8()).object();
        const QJsonArray xrInbounds = xrObj.value(QStringLiteral("inbounds")).toArray();
        bool foundXrTun = false;
        for (const auto& v : xrInbounds) {
            if (v.toObject().value(QStringLiteral("protocol")).toString() == QStringLiteral("tun")) {
                foundXrTun = true;
            }
        }
        QVERIFY(foundXrTun);
        QCOMPARE(xrObj.value(QStringLiteral("dns")).toObject().value(QStringLiteral("tag")).toString(), QStringLiteral("dns-internal"));

        const QJsonArray xrOutbounds = xrObj.value(QStringLiteral("outbounds")).toArray();
        int markedCount = 0;
        bool foundDnsOut = false;
        for (const auto& v : xrOutbounds) {
            const QJsonObject ob = v.toObject();
            const QString proto = ob.value(QStringLiteral("protocol")).toString();
            if (proto == QStringLiteral("dns")) {
                foundDnsOut = true;
            } else if (proto != QStringLiteral("blackhole")) {
                const int mark = ob.value(QStringLiteral("streamSettings")).toObject()
                    .value(QStringLiteral("sockopt")).toObject()
                    .value(QStringLiteral("mark")).toInt(0);
                QCOMPARE(mark, 255);
                markedCount++;
            }
        }
        QVERIFY(foundDnsOut);
        QCOMPARE(markedCount, 2);
    }

    void testMaterialIconRendererAllIcons() {
        const QStringList icons = MaterialIconRenderer::allIconNames();
        QVERIFY(icons.size() >= 50);
        QVERIFY(icons.contains(QStringLiteral("update")));
        for (const QString& name : icons) {
            const QImage img = MaterialIconRenderer::render(name, QColor(QStringLiteral("#06D6F0")), 32);
            QVERIFY2(!img.isNull(), qPrintable(QStringLiteral("Null image for icon: %1").arg(name)));
            QCOMPARE(img.width(), 32);
            QCOMPARE(img.height(), 32);
            bool hasVisiblePixel = false;
            for (int y = 0; y < img.height() && !hasVisiblePixel; ++y) {
                const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
                for (int x = 0; x < img.width(); ++x) {
                    if (qAlpha(row[x]) > 0) {
                        hasVisiblePixel = true;
                        break;
                    }
                }
            }
            QVERIFY2(hasVisiblePixel, qPrintable(QStringLiteral("Rendered blank image for icon: %1").arg(name)));
        }
    }

    void testUtf8BomImportDecoding() {
        const QString bomVless = QString(QChar(0xFEFF)) + QStringLiteral(
            "vless://11111111-2222-3333-4444-555555555555@de.example.com:443?security=tls&sni=de.example.com#BOM%20Node\r\n");
        const auto batch = SubscriptionDecoder::decode(bomVless, VpnEngineType::SingBox);
        QVERIFY2(batch.ok, qPrintable(batch.error));
        QCOMPARE(batch.profiles.size(), 1);
        QCOMPARE(batch.profiles.first().name, QStringLiteral("BOM Node"));
    }

    void testDeepLinkParsing() {
        const auto settings = VoidRayController::parseDeepLink(QStringLiteral("voidray://settings"));
        QCOMPARE(settings.kind, DeepLinkKind::Settings);

        const auto connectAction = VoidRayController::parseDeepLink(QStringLiteral("VOIDRAY://connect"));
        QCOMPARE(connectAction.kind, DeepLinkKind::Connect);

        const auto importQuery = VoidRayController::parseDeepLink(
            QStringLiteral("voidray://import?url=vless%3A%2F%2F1111%40de.example.com%3A443%3Fsecurity%3Dtls%23DE%20Node"));
        QCOMPARE(importQuery.kind, DeepLinkKind::ImportConfig);
        QCOMPARE(importQuery.payload, QStringLiteral("vless://1111@de.example.com:443?security=tls#DE Node"));

        const auto importPath = VoidRayController::parseDeepLink(
            QStringLiteral("voidray://import/vless://1111@de.example.com:443?security=tls#DE%20Node"));
        QCOMPARE(importPath.kind, DeepLinkKind::ImportConfig);
        QCOMPARE(importPath.payload, QStringLiteral("vless://1111@de.example.com:443?security=tls#DE%20Node"));

        const auto subQuery = VoidRayController::parseDeepLink(
            QStringLiteral("voidray://sub?url=https%3A%2F%2Fexample.com%2Fsub%3Ftoken%3Dabc%23My%20Sub"));
        QCOMPARE(subQuery.kind, DeepLinkKind::AddSubscription);
        QCOMPARE(subQuery.payload, QStringLiteral("https://example.com/sub?token=abc#My Sub"));

        const auto subPath = VoidRayController::parseDeepLink(
            QStringLiteral("voidray://sub/https://example.com/sub?token=abc#MySub"));
        QCOMPARE(subPath.kind, DeepLinkKind::AddSubscription);
        QCOMPARE(subPath.payload, QStringLiteral("https://example.com/sub?token=abc#MySub"));

        const auto emptyImport = VoidRayController::parseDeepLink(QStringLiteral("voidray://import"));
        QCOMPARE(emptyImport.kind, DeepLinkKind::None);

        const auto invalidScheme = VoidRayController::parseDeepLink(QStringLiteral("https://example.com/settings"));
        QCOMPARE(invalidScheme.kind, DeepLinkKind::None);

        const auto unknownHost = VoidRayController::parseDeepLink(QStringLiteral("voidray://unknown"));
        QCOMPARE(unknownHost.kind, DeepLinkKind::None);
    }
};

QTEST_GUILESS_MAIN(TestVoidRayCore)
#include "test_voidray_core.moc"
