#include "junkrules.h"

#include <QDir>
#include <QFileInfo>
#include <qglobal.h>

namespace dc::rules {

#ifdef _WIN32
static QString env(const QString& key, const QString& fallback = {})
{
    QByteArray v = qgetenv(key.toLocal8Bit());
    return v.isEmpty() ? fallback : QString::fromLocal8Bit(v);
}
#endif

#ifdef _WIN32

// 收集某个浏览器 User Data 下各 Profile 的缓存目录
static QList<JunkTarget> browserProfileTargets(const QString& userDataDir,
                                              const QString& browserName,
                                              SubCategory sub)
{
    QList<JunkTarget> out;
    QDir ud(userDataDir);
    if (!ud.exists()) return out;

    const QStringList profiles =
        ud.entryList(QStringList{"Default", "Profile *"}, QDir::Directories);

    const QStringList cacheSubDirs = {
        "Cache", "Code Cache", "GPUCache", "Service Worker\\CacheStorage"
    };

    for (const QString& profile : profiles) {
        for (const QString& subDir : cacheSubDirs) {
            QString p = ud.absoluteFilePath(profile + "\\" + subDir);
            if (QFileInfo::exists(p)) {
                out.push_back({p, {},
                               QString("%1 · %2 缓存").arg(browserName, profile),
                               Category::BrowserCache, sub, true});
            }
        }
    }
    return out;
}

#endif

QList<JunkTarget> systemJunkTargets()
{
    QList<JunkTarget> out;
#ifdef _WIN32
    const QString local = env("LOCALAPPDATA");
    const QString winDir = env("WINDIR", "C:\\Windows");

    // 用户临时目录
    out.push_back({env("TEMP"), {}, "用户临时文件", Category::JunkFile, SubCategory::TempFile, true});
    out.push_back({env("TMP"), {}, "用户临时文件", Category::JunkFile, SubCategory::TempFile, true});

    // 系统临时 / 预读取 / 日志 / 转储
    out.push_back({winDir + "\\Temp", {}, "系统临时文件", Category::JunkFile, SubCategory::TempFile, true});
    out.push_back({winDir + "\\Prefetch", {}, "预读取缓存", Category::JunkFile, SubCategory::Prefetch, true});
    out.push_back({winDir + "\\Logs\\CBS", {}, "CBS 日志", Category::JunkFile, SubCategory::LogFile, true});
    out.push_back({winDir + "\\Minidump", {}, "崩溃小转储", Category::JunkFile, SubCategory::CrashDump, true});
    out.push_back({local + "\\CrashDumps", {}, "程序崩溃转储", Category::JunkFile, SubCategory::CrashDump, true});

    // 内存转储（单个文件）
    QString memDump = winDir + "\\Memory.dmp";
    if (QFileInfo::exists(memDump)) {
        out.push_back({memDump, {}, "系统内存转储", Category::JunkFile, SubCategory::CrashDump, false});
    }

    // 缩略图缓存（通配）
    if (!local.isEmpty()) {
        out.push_back({local + "\\Microsoft\\Windows\\Explorer",
                       "thumbcache_*.db", "缩略图缓存", Category::JunkFile, SubCategory::Thumbnail, false});
    }

    // 回收站
    out.push_back({"C:\\$Recycle.Bin", {}, "回收站", Category::JunkFile, SubCategory::RecycleBin, true});
#endif
    return out;
}

QList<JunkTarget> browserCacheTargets()
{
    QList<JunkTarget> out;
#ifdef _WIN32
    const QString local = env("LOCALAPPDATA");
    out += browserProfileTargets(local + "\\Google\\Chrome\\User Data", "Chrome", SubCategory::BrowserChrome);
    out += browserProfileTargets(local + "\\Microsoft\\Edge\\User Data", "Edge", SubCategory::BrowserEdge);
#endif
    return out;
}

} // namespace dc::rules
