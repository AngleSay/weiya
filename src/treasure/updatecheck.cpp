#include "updatecheck.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>

namespace dc::treasure {

namespace {
// GitHub 官方接口与内置加速回退节点
const QString kGithubApi =
    QStringLiteral("https://api.github.com/repos/AngleSay/weiya/releases/latest");
const QString kFallbackApi =
    QStringLiteral("https://ghproxy.net/https://api.github.com/repos/AngleSay/weiya/releases/latest");
} // namespace

UpdateChecker::UpdateChecker(QObject* parent) : QObject(parent)
{
    nam_ = new QNetworkAccessManager(this);
}

void UpdateChecker::check(const QString& currentVersion)
{
    currentVersion_ = currentVersion;
    fallbackTries_ = 0;
    fetch(QUrl(kGithubApi), false);
}

void UpdateChecker::fetch(const QUrl& url, bool fallback)
{
    if (reply_) reply_->abort();
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("WeiYa-UpdateChecker"));
    req.setTransferTimeout(5000);
    reply_ = nam_->get(req);
    connect(reply_, &QNetworkReply::finished, this, &UpdateChecker::onReply);
    Q_UNUSED(fallback);
}

void UpdateChecker::onReply()
{
    if (!reply_) return;
    const QByteArray data = reply_->readAll();
    const auto err = reply_->error();
    const QString errStr = reply_->errorString();
    reply_->deleteLater();
    reply_ = nullptr;

    UpdateInfo info;
    info.checked = true;

    if (err != QNetworkReply::NoError) {
        // 直连失败，回退加速节点一次
        if (fallbackTries_ == 0) {
            ++fallbackTries_;
            fetch(QUrl(kFallbackApi), true);
            return;
        }
        info.error = errStr;
        emit finished(info);
        return;
    }

    const QJsonDocument doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {
        info.error = QStringLiteral("更新信息解析失败");
        emit finished(info);
        return;
    }
    const QJsonObject o = doc.object();
    info.latestVersion = o.value(QStringLiteral("tag_name")).toString();
    info.notes = o.value(QStringLiteral("body")).toString();
    info.url = o.value(QStringLiteral("html_url")).toString();

    const QString cur = currentVersion_.section(QRegularExpression(QStringLiteral("[^0-9.]")), 0, 0);
    const QString lat = info.latestVersion.section(QRegularExpression(QStringLiteral("[^0-9.]")), 0, 0);
    info.hasUpdate = !lat.isEmpty() && lat != cur;
    emit finished(info);
}

} // namespace dc::treasure
