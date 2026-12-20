#include <QtTest>

#include "core/Formatters.h"
#include "core/Models.h"
#include "core/VoidRayLogger.h"
#include "data/DatabaseManager.h"
#include "data/ShareLinkParser.h"
#include "data/SubscriptionDecoder.h"
#include "data/SubscriptionFetcher.h"
#include "data/UniversalConfigBuilder.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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
};

QTEST_GUILESS_MAIN(TestVoidRayCore)
#include "test_voidray_core.moc"
