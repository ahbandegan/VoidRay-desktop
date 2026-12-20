#include "data/SubscriptionFetcher.h"
#include "core/Constants.h"
#include "core/Formatters.h"
#include "core/VoidRayLogger.h"

#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSslError>
#include <QUrl>

namespace VoidRay {

SubscriptionFetcher::SubscriptionFetcher(QObject* parent) : QObject(parent) {}

void SubscriptionFetcher::fetch(
    const QString& subscriptionUrl,
    std::function<void(SubscriptionFetchResponse)> callback) {
    QString trimmedUrl = subscriptionUrl;
    if (trimmedUrl.startsWith(QChar(0xFEFF))) {
        trimmedUrl.remove(0, 1);
    }
    trimmedUrl = trimmedUrl.trimmed();
    if (!trimmedUrl.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive) &&
        !trimmedUrl.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)) {
        SubscriptionFetchResponse res;
        res.error = QStringLiteral("Subscription URL must start with http:// or https://");
        callback(std::move(res));
        return;
    }

    QNetworkRequest req{QUrl(trimmedUrl)};
    req.setTransferTimeout(Constants::DefaultSubscriptionTimeoutMs);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("VoidRay/%1 (Desktop)").arg(QStringLiteral(VOIDRAY_APP_VERSION)));
    req.setRawHeader("Accept", "*/*");

    QNetworkReply* reply = m_nam.get(req);
    connect(reply, &QNetworkReply::sslErrors, this, [reply](const QList<QSslError>& errors) {
        QStringList msgs;
        for (const auto& e : errors) {
            msgs.append(e.errorString());
        }
        VoidRayLogger::instance().w(
            QStringLiteral("Subscription"),
            QStringLiteral("Ignoring TLS warning while fetching subscription: %1").arg(msgs.join(QStringLiteral("; "))));
        reply->ignoreSslErrors();
    });
    connect(reply, &QNetworkReply::finished, this, [reply, cb = std::move(callback)]() {
        reply->deleteLater();
        SubscriptionFetchResponse res;

        const int httpCode = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError) {
            res.error = httpCode > 0
                ? QStringLiteral("Subscription server returned HTTP %1").arg(httpCode)
                : QStringLiteral("Failed to fetch subscription: %1").arg(reply->errorString());
            cb(std::move(res));
            return;
        }

        QString body = QString::fromUtf8(reply->readAll());
        if (body.startsWith(QChar(0xFEFF))) {
            body.remove(0, 1);
        }
        if (body.trimmed().isEmpty()) {
            res.error = QStringLiteral("Subscription response body is empty");
            cb(std::move(res));
            return;
        }

        auto getHeaderCI = [reply](const QByteArray& name) -> QString {
            for (const auto& pair : reply->rawHeaderPairs()) {
                if (pair.first.compare(name, Qt::CaseInsensitive) == 0) {
                    return QString::fromUtf8(pair.second);
                }
            }
            return QString();
        };

        const auto userInfo = parseUserInfoHeader(getHeaderCI("Subscription-Userinfo"));
        res.body = body;
        res.profileTitle = decodeProfileTitle(getHeaderCI("Profile-Title"));

        bool intOk = false;
        const int interval = getHeaderCI("Profile-Update-Interval").trimmed().toInt(&intOk);
        if (intOk && interval >= 1 && interval <= 720) {
            res.updateIntervalHours = interval;
        }

        if (userInfo.contains(QStringLiteral("upload"))) res.uploadUsedBytes = userInfo.value(QStringLiteral("upload"));
        if (userInfo.contains(QStringLiteral("download"))) res.downloadUsedBytes = userInfo.value(QStringLiteral("download"));
        if (userInfo.contains(QStringLiteral("total"))) res.totalBytes = userInfo.value(QStringLiteral("total"));
        if (userInfo.contains(QStringLiteral("expire"))) res.expireTimestamp = userInfo.value(QStringLiteral("expire"));

        res.ok = true;
        cb(std::move(res));
    });
}

QMap<QString, qint64> SubscriptionFetcher::parseUserInfoHeader(const QString& header) {
    QMap<QString, qint64> result;
    if (header.trimmed().isEmpty()) return result;
    for (const QString& part : header.split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
        const qsizetype eq = part.indexOf(QLatin1Char('='));
        if (eq > 0) {
            const QString key = part.left(eq).trimmed().toLower();
            bool ok = false;
            const qint64 val = part.mid(eq + 1).trimmed().toLongLong(&ok);
            if (!key.isEmpty() && ok) {
                result.insert(key, val);
            }
        }
    }
    return result;
}

QString SubscriptionFetcher::decodeProfileTitle(const QString& header) {
    const QString trimmed = header.trimmed();
    if (trimmed.isEmpty()) return QString();
    if (trimmed.startsWith(QStringLiteral("base64:"), Qt::CaseInsensitive)) {
        return Formatters::decodeBase64Tolerant(trimmed.mid(7)).value_or(QString()).trimmed();
    }
    return trimmed;
}

} // namespace VoidRay
