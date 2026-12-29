#include "dirsnapshot.h"

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>

namespace dc {

QString DirChange::stateText(State s)
{
    switch (s) {
    case Added:   return "新增";
    case Grew:    return "增长";
    case Shrank:  return "缩小";
    case Removed: return "消失";
    }
    return "-";
}

QString DirSnapshot::bucketOf(const QString& path)
{
    if (path.isEmpty()) return QStringLiteral("其他");
    QString p = QDir::fromNativeSeparators(path);
    // 形如 C:/Users/<用户>/... → 取 C:/Users
    static const QRegularExpression drive("^[A-Za-z]:/");
    QString rest = p;
    QString root;
    auto m = drive.match(p);
    if (m.hasMatch()) {
        root = m.captured(0);
        rest = p.mid(m.capturedLength());
    }
    const int slash = rest.indexOf('/');
    if (slash <= 0) return p;
    const QString first = rest.left(slash);
    return QDir::toNativeSeparators(root + first);
}

QMap<QString, qint64> DirSnapshot::aggregate(const QList<ResultItem>& items)
{
    QMap<QString, qint64> out;
    for (const ResultItem& it : items) {
        if (it.category == Category::RunningProcess || it.category == Category::StartupEntry ||
            it.category == Category::InstalledApp)
            continue;
        if (it.path.isEmpty()) continue;
        const QString bucket = bucketOf(it.path);
        out[bucket] += it.sizeBytes;
    }
    return out;
}

QString snapshotPath()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + "/AppData/Roaming/WeiYa";
#else
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(base);
    return base + "/dir-snapshot.json";
}

void DirSnapshot::save(const QMap<QString, qint64>& snapshot)
{
    QJsonObject obj;
    for (auto it = snapshot.constBegin(); it != snapshot.constEnd(); ++it) {
        obj[it.key()] = QString::number(it.value());
    }
    QFile f(snapshotPath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(obj).toJson(QJsonDocument::Compact));
    }
}

QMap<QString, qint64> DirSnapshot::load()
{
    QMap<QString, qint64> out;
    QFile f(snapshotPath());
    if (!f.open(QIODevice::ReadOnly)) return out;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    f.close();
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return out;
    const QJsonObject obj = doc.object();
    for (auto it = obj.constBegin(); it != obj.constEnd(); ++it) {
        out[it.key()] = it.value().toString().toLongLong();
    }
    return out;
}

QList<DirChange> DirSnapshot::diff(const QMap<QString, qint64>& prev,
                                   const QMap<QString, qint64>& cur)
{
    QList<DirChange> out;
    QSet<QString> keys;
    for (auto it = prev.constBegin(); it != prev.constEnd(); ++it) keys.insert(it.key());
    for (auto it = cur.constBegin(); it != cur.constEnd(); ++it) keys.insert(it.key());

    for (const QString& k : keys) {
        const qint64 prevB = prev.value(k, 0);
        const qint64 curB = cur.value(k, 0);
        if (prevB == 0 && curB > 0) {
            out << DirChange{k, prevB, curB, DirChange::Added};
        } else if (curB == 0 && prevB > 0) {
            out << DirChange{k, prevB, curB, DirChange::Removed};
        } else if (curB > prevB) {
            out << DirChange{k, prevB, curB, DirChange::Grew};
        } else if (curB < prevB) {
            out << DirChange{k, prevB, curB, DirChange::Shrank};
        }
    }
    std::sort(out.begin(), out.end(), [](const DirChange& a, const DirChange& b) {
        return qAbs(a.delta()) > qAbs(b.delta());
    });
    return out;
}

} // namespace dc
