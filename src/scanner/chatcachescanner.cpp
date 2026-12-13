#include "chatcachescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <qglobal.h>

#ifdef _WIN32
#include <shlobj.h>
#endif

namespace dc {

#ifdef _WIN32
namespace {

QString env(const QString& key)
{
    return QString::fromLocal8Bit(qgetenv(key.toLocal8Bit()));
}

// 账号目录下明确名为缓存 / CDN / 缩略图的可再生子目录（不含接收的文件与消息库）
const QStringList cacheRelDirs = {
    "FileStorage\\Cache",
    "FileStorage\\CDNFile",
    "FileStorage\\Image\\Thumb",
    "Image\\Cache",
    "Video\\Cache",
    "File\\Cache"
};

void addAccountCaches(const QString& root, const QString& appName,
                      QList<ResultItem>& out)
{
    QDir d(root);
    if (!d.exists()) return;

    const QFileInfoList accounts =
        d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& acc : accounts) {
        for (const QString& rel : cacheRelDirs) {
            const QString p = acc.absoluteFilePath() + "\\" + rel;
            if (!QFileInfo::exists(p)) continue;

            ResultItem item;
            item.category    = Category::JunkFile;
            item.subCategory = SubCategory::ChatCache;
            item.path        = p;
            item.isDirectory = true;
            item.sizeBytes   = fsutil::directorySize(p);
            item.drive       = fsutil::driveOf(p);
            item.entryName   = acc.fileName();
            item.description = QString("%1 聊天缓存（不含聊天记录）").arg(appName);
            out.push_back(item);
        }
    }
}

} // namespace
#endif

void ChatCacheScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QString home = env("USERPROFILE");

    addAccountCaches(home + "\\Documents\\WeChat Files",   "微信", out);
    addAccountCaches(home + "\\Documents\\xwechat_files", "微信", out);
    addAccountCaches(home + "\\Documents\\Tencent Files",  "QQ",   out);
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
