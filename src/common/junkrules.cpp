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
        "Cache", "Code Cache", "GPUCache",
        "Service Worker\\CacheStorage", "Service Worker\\Database",
        "Local Storage", "IndexedDB", "File System"
    };

    // 站点数据类子目录单独归类（不含 Cookies / 密码 / 书签）
    const QStringList siteDataDirs = {
        "Service Worker\\Database", "Local Storage", "IndexedDB", "File System"
    };

    for (const QString& profile : profiles) {
        for (const QString& subDir : cacheSubDirs) {
            QString p = ud.absoluteFilePath(profile + "\\" + subDir);
            if (QFileInfo::exists(p)) {
                const SubCategory itemSub = siteDataDirs.contains(subDir)
                    ? SubCategory::SiteData : sub;
                out.push_back({p, {},
                               QString("%1 · %2 缓存").arg(browserName, profile),
                               Category::BrowserCache, itemSub, true});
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

    // Windows Update 下载缓存（已安装更新的安装包）
    out.push_back({winDir + "\\SoftwareDistribution\\Download", {},
                   "Windows Update 下载缓存", Category::JunkFile, SubCategory::UpdateCache, true});
#endif
    return out;
}

QList<JunkTarget> devCacheTargets()
{
    QList<JunkTarget> out;
#ifdef _WIN32
    const QString home = env("USERPROFILE");
    const QString local = env("LOCALAPPDATA");
    const QString appData = env("APPDATA");

    if (!appData.isEmpty()) {
        out.push_back({appData + "\\npm-cache", {}, "npm 包缓存", Category::JunkFile, SubCategory::DevCache, true});
    }
    if (!local.isEmpty()) {
        out.push_back({local + "\\pip\\Cache", {}, "pip 下载缓存", Category::JunkFile, SubCategory::DevCache, true});
        out.push_back({local + "\\go-build", {}, "Go 构建缓存", Category::JunkFile, SubCategory::DevCache, true});
    }
    if (!home.isEmpty()) {
        out.push_back({home + "\\.gradle\\caches", {}, "Gradle 依赖缓存", Category::JunkFile, SubCategory::DevCache, true});
        out.push_back({home + "\\.m2\\repository", {}, "Maven 本地仓库（清理后需重新下载依赖）",
                       Category::JunkFile, SubCategory::DevCache, true});
    }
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
