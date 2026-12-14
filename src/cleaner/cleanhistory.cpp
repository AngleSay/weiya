#include "cleanhistory.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace dc {

QString CleanHistory::filePath()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + "/AppData/Roaming/WeiYa";
#else
    const QString base = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(base);
    return base + "/clean-history.json";
}

void CleanHistory::append(const CleanReport& report, const QList<ResultItem>& items)
{
    QJsonArray arr;
    const QList<CleanHistoryEntry> old = load();
    for (const CleanHistoryEntry& e : old) {
        QJsonObject o;
        o["time"]       = e.time.toString(Qt::ISODate);
        o["itemCount"]  = e.itemCount;
        o["success"]    = e.success;
        o["failed"]     = e.failed;
        o["freedBytes"] = QString::number(e.freedBytes);
        QJsonObject bySub;
        for (auto it = e.bySub.constBegin(); it != e.bySub.constEnd(); ++it) {
            bySub[it.key()] = it.value();
        }
        o["bySub"] = bySub;
        arr.append(o);
    }

    QMap<QString, int> bySub;
    for (const ResultItem& it : items) {
        bySub[subCategoryName(it.subCategory)] += 1;
    }
    QJsonObject cur;
    cur["time"]       = QDateTime::currentDateTime().toString(Qt::ISODate);
    cur["itemCount"]  = items.size();
    cur["success"]    = report.success;
    cur["failed"]     = report.failed;
    cur["freedBytes"] = QString::number(report.freedBytes);
    QJsonObject curBySub;
    for (auto it = bySub.constBegin(); it != bySub.constEnd(); ++it) {
        curBySub[it.key()] = it.value();
    }
    cur["bySub"] = curBySub;
    arr.append(cur);

    // 超出上限丢弃最旧记录
    while (arr.size() > kMaxEntries) arr.removeFirst();

    QFile f(filePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
    }
}

QList<CleanHistoryEntry> CleanHistory::load()
{
    QList<CleanHistoryEntry> out;
    QFile f(filePath());
    if (!f.open(QIODevice::ReadOnly)) return out;

    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isArray()) return out;

    const QJsonArray arr = doc.array();
    // 存储顺序为旧到新，列表展示要新在前：正向遍历并前置
    for (auto it = arr.constBegin(); it != arr.constEnd(); ++it) {
        const QJsonObject o = it->toObject();
        CleanHistoryEntry e;
        e.time       = QDateTime::fromString(o.value("time").toString(), Qt::ISODate);
        e.itemCount  = o.value("itemCount").toInt();
        e.success    = o.value("success").toInt();
        e.failed     = o.value("failed").toInt();
        e.freedBytes = o.value("freedBytes").toString().toLongLong();
        const QJsonObject bySub = o.value("bySub").toObject();
        for (auto s = bySub.constBegin(); s != bySub.constEnd(); ++s) {
            e.bySub[s.key()] = s.value().toInt();
        }
        out.prepend(e);
    }
    return out;
}

bool CleanHistory::clear()
{
    QFile f(filePath());
    return f.remove();
}

} // namespace dc
