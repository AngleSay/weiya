#include "feedbackstore.h"

#include <QDir>
#include <QFile>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDirIterator>

namespace dc {

QString FeedbackStore::filePath()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + "/AppData/Roaming/WeiYa";
#else
    const QString base = QStandardPaths::writableLocation(
        QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(base);
    return base + "/feedback.json";
}

QHash<QString, QPair<int, int>> FeedbackStore::load()
{
    QHash<QString, QPair<int, int>> data;
    QFile f(filePath());
    if (!f.open(QIODevice::ReadOnly)) return data;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) return data;
    const QJsonArray arr = doc.object().value("entries").toArray();
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        const QString key = o.value("key").toString();
        if (key.isEmpty()) continue;
        data[key] = { o.value("keep").toInt(), o.value("remove").toInt() };
    }
    return data;
}

void FeedbackStore::save(const QHash<QString, QPair<int, int>>& data)
{
    QJsonArray arr;
    for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
        QJsonObject o;
        o["key"] = it.key();
        o["keep"] = it.value().first;
        o["remove"] = it.value().second;
        arr.append(o);
    }
    QJsonObject root;
    root["entries"] = arr;
    QFile f(filePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
        f.close();
    }
}

void FeedbackStore::record(const QString& key, Action action)
{
    if (key.isEmpty()) return;
    auto data = load();
    auto& pair = data[key];
    if (action == Keep) ++pair.first;
    else                ++pair.second;
    save(data);
}

int FeedbackStore::keepVotes(const QString& key)
{
    return load().value(key).first;
}

int FeedbackStore::removeVotes(const QString& key)
{
    return load().value(key).second;
}

bool FeedbackStore::isKept(const QString& key)
{
    return keepVotes(key) > 0;
}

int FeedbackStore::scoreAdjustment(const QString& key)
{
    const auto pair = load().value(key);
    // 每次手动保留 +12 必要性，每次手动删除 -10；上限收敛到 ±25，避免一票定终身。
    const int adj = pair.first * 12 - pair.second * 10;
    return qBound(-25, adj, 25);
}

} // namespace dc
