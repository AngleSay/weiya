#include "installedappscanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QSet>
#include <QDateTime>
#include <QStringList>
#include <qglobal.h>

namespace dc {

namespace {

// 在安装目录下查找常见的日志 / 缓存子目录，返回第一个存在的路径。
QString guessCacheDir(const QString& installLocation, const QString& publisher, const QString& name)
{
    if (!installLocation.isEmpty()) {
        static const QStringList rel = {
            "logs", "log", "cache", "Cache", "logs\\crash", "Crashpad", "crashpad"
        };
        for (const QString& r : rel) {
            const QString cand = installLocation + QDir::separator() + r;
            if (QFileInfo::exists(cand)) return QDir::toNativeSeparators(cand);
        }
    }

    // 退而在用户 AppData 下按发布者 / 软件名关键词匹配目录
    const QString home = QDir::homePath();
    const QStringList bases = {
        home + "/AppData/Local", home + "/AppData/Roaming"
    };
    QStringList keys;
    const QString pub = publisher;
    if (!pub.isEmpty()) keys << pub;
    if (!name.isEmpty()) keys << name;

    for (const QString& base : bases) {
        QDir dir(base);
        if (!dir.exists()) continue;
        const QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& fi : entries) {
            const QString leaf = fi.fileName().toLower();
            for (const QString& k : keys) {
                if (k.length() >= 3 && leaf.contains(k.toLower())) {
                    return QDir::toNativeSeparators(fi.absoluteFilePath());
                }
            }
        }
    }
    return {};
}

QDateTime parseInstallDate(const QString& yyyymmdd)
{
    if (yyyymmdd.trimmed().length() == 8) {
        return QDateTime::fromString(yyyymmdd.trimmed(), "yyyyMMdd");
    }
    return {};
}

// 规范化安装位置：去首尾空白、剥离成对引号、统一为原生分隔符。
QString normalizeLocation(const QString& raw)
{
    QString s = raw.trimmed();
    if (s.size() >= 2 &&
        ((s.startsWith('"') && s.endsWith('"')) ||
         (s.startsWith('\'') && s.endsWith('\'')))) {
        s = s.mid(1, s.size() - 2).trimmed();
    }
    return QDir::toNativeSeparators(s);
}

} // namespace

void InstalledAppScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QStringList uninstallRoots = {
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
    };

    QSet<QString> seen;
    int count = 0;

    for (const QString& root : uninstallRoots) {
        QSettings reg(root, QSettings::NativeFormat);
        const QStringList subKeys = reg.childGroups();
        for (const QString& sub : subKeys) {
            if (count >= topN_) break;
            if (!isEnabled(SubCategory::InstalledApp)) break;

            QSettings app(root + "\\" + sub, QSettings::NativeFormat);
            const QString name = app.value("DisplayName").toString().trimmed();
            if (name.isEmpty()) continue;
            // 跳过系统组件与补丁包
            if (app.value("SystemComponent", 0).toInt() == 1) continue;
            const QString displayVersion = app.value("DisplayVersion").toString().trimmed();
            const QString publisher     = app.value("Publisher").toString().trimmed();
            const QString location      = normalizeLocation(app.value("InstallLocation").toString());
            const QString installDate   = app.value("InstallDate").toString().trimmed();
            const quint64 estKb         = app.value("EstimatedSize", 0).toULongLong();

            const QString dedup = name + "|" + location;
            if (seen.contains(dedup)) continue;
            seen.insert(dedup);

            ResultItem item;
            item.category    = Category::InstalledApp;
            item.subCategory = SubCategory::InstalledApp;
            item.entryName   = name;
            item.path        = location;
            item.version     = displayVersion;
            item.publisher   = publisher;
            item.cachePath   = guessCacheDir(location, publisher, name);
            item.drive       = fsutil::driveOf(item.path);
            item.lastUsed    = parseInstallDate(installDate);
            item.description = name;
            item.isDirectory = !location.isEmpty();

            // 占用：优先递归统计安装目录大小；取不到时退回注册表 EstimatedSize（KB）。
            if (!location.isEmpty() && QFileInfo::exists(location)) {
                item.sizeBytes = fsutil::directorySize(location);
                if (item.sizeBytes < 0) item.sizeBytes = static_cast<qint64>(estKb) * 1024;
            } else {
                item.sizeBytes = static_cast<qint64>(estKb) * 1024;
            }
            out.push_back(item);
            ++count;
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
