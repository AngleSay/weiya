#include "ruleconfig.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringList>
#include <QStandardPaths>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QEventLoop>

namespace dc::rules {

namespace {

// 本地规则缓存路径（远程规则下载后落地），离线时回退使用。
QString cachedRulesPath()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(base);
    return base + "/cached-rules.json";
}

static SubCategory subFromText(const QString& text)
{
    static const QHash<QString, SubCategory> map = {
        {"TempFile",        SubCategory::TempFile},
        {"Prefetch",        SubCategory::Prefetch},
        {"LogFile",         SubCategory::LogFile},
        {"CrashDump",       SubCategory::CrashDump},
        {"Thumbnail",       SubCategory::Thumbnail},
        {"RecycleBin",      SubCategory::RecycleBin},
        {"BrowserChrome",   SubCategory::BrowserChrome},
        {"BrowserEdge",     SubCategory::BrowserEdge},
        {"UpdateCache",     SubCategory::UpdateCache},
        {"DevCache",        SubCategory::DevCache},
        {"BrokenShortcut",  SubCategory::BrokenShortcut},
    };
    return map.value(text, SubCategory::TempFile);
}

static Category categoryForSub(SubCategory sub)
{
    if (sub == SubCategory::BrowserChrome || sub == SubCategory::BrowserEdge) {
        return Category::BrowserCache;
    }
    return Category::JunkFile;
}

// 解析规则 JSON 文档为目标列表（与本地配置同一套字段口径）。
QList<JunkTarget> targetsFromDoc(const QJsonDocument& doc)
{
    QList<JunkTarget> targets;
    if (!doc.isObject()) return targets;
    const QJsonArray arr = doc.object().value("targets").toArray();
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        const QString rawPath = o.value("path").toString();
        if (rawPath.isEmpty()) continue;
        JunkTarget t;
        t.path        = expandEnv(QDir::fromNativeSeparators(rawPath));
        t.nameFilter  = o.value("nameFilter").toString();
        t.description = o.value("description").toString();
        t.sub         = subFromText(o.value("sub").toString());
        t.category    = categoryForSub(t.sub);
        t.recursive   = o.value("recursive").toBool(false);
        targets.push_back(t);
    }
    return targets;
}

QJsonDocument readLocalDoc()
{
    const QString configPath =
        QCoreApplication::applicationDirPath() + "/config/junk-rules.json";
    QFile file(configPath);
    if (!file.open(QIODevice::ReadOnly)) return {};
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();
    return err.error == QJsonParseError::NoError ? doc : QJsonDocument{};
}

} // namespace

QString remoteRulesUrl()
{
    const QJsonDocument doc = readLocalDoc();
    if (!doc.isObject()) return {};
    return doc.object().value("rulesUrl").toString().trimmed();
}

QList<JunkTarget> loadExternalJunkTargets()
{
    QList<JunkTarget> targets;
    const QString url = remoteRulesUrl();

    if (!url.isEmpty()) {
        // 同步拉取远程规则（短超时），成功则写入本地缓存；失败回退缓存与本地配置。
        QNetworkAccessManager nam;
        QNetworkRequest req{QUrl(url)};
        req.setHeader(QNetworkRequest::UserAgentHeader, "WeiYa-Rules");
        QNetworkReply* reply = nam.get(req);
        QEventLoop loop;
        QObject::connect(reply, &QNetworkReply::finished, &loop, &QEventLoop::quit);
        loop.exec();
        const QByteArray body = reply->readAll();
        reply->deleteLater();

        QJsonParseError err{};
        const QJsonDocument remote = QJsonDocument::fromJson(body, &err);
        if (err.error == QJsonParseError::NoError && remote.isObject()) {
            targets = targetsFromDoc(remote);
            QFile cache(cachedRulesPath());
            if (cache.open(QIODevice::WriteOnly)) cache.write(body);
            return targets;
        }
        // 远程不可用：尝试本地缓存
        QFile cache(cachedRulesPath());
        if (cache.open(QIODevice::ReadOnly)) {
            const QJsonDocument cached = QJsonDocument::fromJson(cache.readAll(), &err);
            if (err.error == QJsonParseError::NoError) return targetsFromDoc(cached);
        }
    }

    // 回退本地配置文件
    const QJsonDocument doc = readLocalDoc();
    return targetsFromDoc(doc);
}

QString expandEnv(const QString& path)
{
    static const QRegularExpression re("%([A-Za-z0-9_]+)%");
    QString out = path;
    // 逐段替换；环境变量值可能含空格，不需要二次展开。
    QRegularExpressionMatchIterator i = re.globalMatch(out);
    while (i.hasNext()) {
        const QRegularExpressionMatch m = i.next();
        const QString var = m.captured(1);
        const QByteArray val = qgetenv(var.toUtf8());
        if (!val.isEmpty()) {
            out.replace(m.captured(0), QString::fromLocal8Bit(val));
        }
    }
    return out;
}

ScanThresholds loadScanThresholds()
{
    ScanThresholds th;
    const QString configPath =
        QCoreApplication::applicationDirPath() + "/config/junk-rules.json";
    QFile file(configPath);
    if (!file.open(QIODevice::ReadOnly)) return th;

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &err);
    file.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return th;

    const QJsonObject o = doc.object().value("thresholds").toObject();
    if (o.isEmpty()) return th;

    // 逐项覆盖：类型不符或非法值（≤0）保留默认
    const qint64 largeMin = o.value("largeFileMinMB").toDouble(-1);
    if (largeMin > 0) th.largeFileMinMB = largeMin;
    const int largeTopN = o.value("largeFileTopN").toInt(-1);
    if (largeTopN > 0) th.largeFileTopN = largeTopN;
    const qint64 dupMin = o.value("duplicateMinMB").toDouble(-1);
    if (dupMin > 0) th.duplicateMinMB = dupMin;
    const int idleActive = o.value("idleActiveDays").toInt(-1);
    if (idleActive > 0) th.idleActiveDays = idleActive;
    const int idleLow = o.value("idleLowDays").toInt(-1);
    if (idleLow > 0) th.idleLowDays = idleLow;
    const int idleOld = o.value("idleOldDays").toInt(-1);
    if (idleOld > 0) th.idleOldDays = idleOld;
    const qint64 idleMin = o.value("idleMinMB").toDouble(-1);
    if (idleMin > 0) th.idleMinMB = idleMin;
    const int idleTop = o.value("idleTopN").toInt(-1);
    if (idleTop > 0) th.idleTopN = idleTop;
    const int appTopN = o.value("installedAppTopN").toInt(-1);
    if (appTopN > 0) th.installedAppTopN = appTopN;
    return th;
}

} // namespace dc::rules
