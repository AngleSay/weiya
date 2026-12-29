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
                      const QStringList& extraRelDirs,
                      QList<ResultItem>& out)
{
    QDir d(root);
    if (!d.exists()) return;

    QStringList relDirs = cacheRelDirs;
    relDirs << extraRelDirs;

    const QFileInfoList accounts =
        d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& acc : accounts) {
        for (const QString& rel : relDirs) {
            const QString p = acc.absoluteFilePath() + "\\" + rel;
            if (!QFileInfo::exists(p)) continue;

            ResultItem item;
            item.category    = Category::JunkFile;
            item.subCategory = SubCategory::ChatCache;
            item.path        = p;
            item.isDirectory = true;
            item.sizeBytes   = fsutil::directorySize(p, 5, 15000);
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
    // 支持自定义数据目录（如 D:\wechatdata）：读取微信 4.x 配置 + Documents 兜底
    const QStringList roots = fsutil::weChatDataRoots();
    for (const QString& root : roots) {
        addAccountCaches(QDir(root).absoluteFilePath("xwechat_files"), "微信", {}, out);
        addAccountCaches(QDir(root).absoluteFilePath("WeChat Files"),   "微信", {}, out);
        addAccountCaches(QDir(root).absoluteFilePath("WXWork"),         "企业微信", {}, out);
    }
    addAccountCaches(QDir::homePath() + "/Documents/Tencent Files", "QQ", {}, out);

    // 企业微信：Global 缓存位于 WXWork 根目录而非账号子目录
    for (const QString& root : roots) {
        const QString wxGlobalCache = QDir(root).absoluteFilePath("WXWork/Global/Cache");
        if (QFileInfo::exists(wxGlobalCache)) {
            ResultItem item;
            item.category    = Category::JunkFile;
            item.subCategory = SubCategory::ChatCache;
            item.path        = wxGlobalCache;
            item.isDirectory = true;
            item.sizeBytes   = fsutil::directorySize(wxGlobalCache, 5, 15000);
            item.drive       = fsutil::driveOf(wxGlobalCache);
            item.description = "企业微信 聊天缓存（不含聊天记录）";
            out.push_back(item);
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
