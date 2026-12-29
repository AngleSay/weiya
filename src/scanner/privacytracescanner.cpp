#include "privacytracescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QDirIterator>
#include <qglobal.h>

namespace dc {

#ifdef _WIN32
namespace {

QString env(const QString& key)
{
    return QString::fromLocal8Bit(qgetenv(key.toLocal8Bit()));
}

void addFile(const QFileInfo& fi, const QString& label, QList<ResultItem>& out)
{
    ResultItem item;
    item.category    = Category::JunkFile;
    item.subCategory = SubCategory::PrivacyTrace;
    item.path        = fi.absoluteFilePath();
    item.sizeBytes   = fi.size();
    item.drive       = fsutil::driveOf(fi.absoluteFilePath());
    item.lastUsed    = fi.lastModified();
    item.entryName   = fi.completeBaseName();
    item.advice      = Advice::Caution;
    item.description = label;
    out.push_back(item);
}

// 浏览器历史记录（History / History Provider Cache）；刻意排除 Cookies、Bookmarks、
// Login Data、Web Data 等账号与收藏数据，确保擦除痕迹不动账号/书签/密码。
const QStringList browserHistoryNames = { "History", "History Provider Cache", "Last Tabs", "Last Session" };

} // namespace
#endif

void PrivacyTraceScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QString appData = env("APPDATA");
    const QString localApp = env("LOCALAPPDATA");

    // 1) 最近打开的文档痕迹（Recent 快捷方式）
    QDir recent(appData + "\\Microsoft\\Windows\\Recent");
    if (recent.exists()) {
        const QFileInfoList links = recent.entryInfoList(QStringList{"*.lnk"}, QDir::Files);
        for (const QFileInfo& lnk : links) {
            addFile(lnk, "最近打开的文档痕迹（不含文档本身）", out);
        }
    }

    // 2) 跳转列表（最近 / 常用目的地记录）
    const QString jumpDir = localApp + "\\Microsoft\\Windows\\Recent\\AutomaticDestinations";
    QDirIterator jumpIt(jumpDir, QDir::Files, QDirIterator::NoIteratorFlags);
    while (jumpIt.hasNext()) {
        const QFileInfo fi(jumpIt.next());
        addFile(fi, "跳转列表痕迹（最近/常用记录）", out);
    }

    // 3) 浏览器历史记录：Chrome / Edge / Firefox 用户目录下的历史库；不碰 Cookies/书签/密码。
    const QStringList browserRoots = {
        appData + "\\Google\\Chrome\\User Data\\Default",
        localApp + "\\Microsoft\\Edge\\User Data\\Default",
        appData + "\\Mozilla\\Firefox\\Profiles"
    };
    for (const QString& root : browserRoots) {
        QDir d(root);
        if (!d.exists()) continue;
        if (d.dirName() == "Profiles") {
            // Firefox 按 profile 子目录展开
            const QFileInfoList profs = d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QFileInfo& prof : profs) {
                for (const QString& name : browserHistoryNames) {
                    const QFileInfo fi(prof.absoluteFilePath() + "/" + name);
                    if (fi.isFile()) addFile(fi, "浏览器历史记录（不含账号/书签/密码）", out);
                }
            }
        } else {
            for (const QString& name : browserHistoryNames) {
                const QFileInfo fi(root + "/" + name);
                if (fi.isFile()) addFile(fi, "浏览器历史记录（不含账号/书签/密码）", out);
            }
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
