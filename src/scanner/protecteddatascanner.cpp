#include "protecteddatascanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFileInfoList>
#include <algorithm>
#include <qglobal.h>

namespace dc {

#ifdef _WIN32
namespace {

QString env(const QString& key)
{
    return QString::fromLocal8Bit(qgetenv(key.toLocal8Bit()));
}

// 浏览器各 Profile 下的书签 / 密码库 / Cookie 文件（只登记，不参与清理）
void addBrowserProfile(const QString& userDataDir, const QString& browser,
                       QList<ResultItem>& out)
{
    QDir ud(userDataDir);
    if (!ud.exists()) return;

    const QStringList profiles =
        ud.entryList(QStringList{"Default", "Profile *"}, QDir::Dirs);

    struct ProfileFile {
        QString fileName;
        SubCategory sub;
        QString label;
    };
    const QList<ProfileFile> files = {
        {"Bookmarks",  SubCategory::ProfileBookmark, "书签"},
        {"Login Data", SubCategory::ProfilePassword, "保存密码"},
        {"Cookies",    SubCategory::ProfileCookie,   "Cookie"},
    };

    for (const QString& profile : profiles) {
        for (const ProfileFile& f : files) {
            const QString p = QDir::cleanPath(ud.absoluteFilePath(profile + "/" + f.fileName));
            QFileInfo fi(p);
            if (!fi.exists()) continue;

            ResultItem item;
            item.category    = Category::ProtectedData;
            item.subCategory = f.sub;
            item.path        = p;
            item.sizeBytes   = fi.size();
            item.drive       = fsutil::driveOf(p);
            item.lastUsed    = fi.lastModified();
            item.description = QString("%1 · %2 (%3)").arg(browser, f.label, profile);
            item.entryName   = fi.fileName();
            out.push_back(item);
        }
    }
}

// 聊天软件账号目录（消息库集中在 Msg 子目录；不存在时兜底登记账号目录）
void addChatAccounts(const QString& root, const QString& appName,
                     QList<ResultItem>& out)
{
    QDir d(root);
    if (!d.exists()) return;

    const QFileInfoList accounts =
        d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& acc : accounts) {
        QString msgDir = QDir::cleanPath(acc.absoluteFilePath() + "/Msg");
        if (!QDir(msgDir).exists()) msgDir = acc.absoluteFilePath();

        ResultItem item;
        item.category    = Category::ProtectedData;
        item.subCategory = SubCategory::ProfileChat;
        item.path        = msgDir;
        item.isDirectory = true;
        item.sizeBytes   = fsutil::directorySize(msgDir);
        item.drive       = fsutil::driveOf(msgDir);
        item.lastUsed    = acc.lastModified();
        item.description = QString("%1 聊天记录 (%2)").arg(appName, acc.fileName());
        item.entryName   = acc.fileName();
        out.push_back(item);
    }
}

// 工作文档：文档 / 下载目录下的常见办公文档，按最近修改时间取前 N 条
void addDocs(const QStringList& roots, int topN, QList<ResultItem>& out)
{
    static const QStringList docExts = {
        "doc", "docx", "xls", "xlsx", "ppt", "pptx", "pdf",
        "txt", "md", "csv", "rtf", "odt", "ods"
    };
    // 聊天软件账号目录位于 Documents 下，其临时 / 缓存文件不计入工作文档。
    static const QStringList chatSegments = {
        "tencent files", "wechat files", "xwechat_files"
    };

    QFileInfoList all;
    for (const QString& root : roots) {
        if (!QDir(root).exists()) continue;
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            const QFileInfo fi = it.fileInfo();
            const QString lc = fi.absoluteFilePath().toLower();
            bool inChatDir = false;
            for (const QString& seg : chatSegments) {
                if (lc.contains(seg)) { inChatDir = true; break; }
            }
            if (inChatDir) continue;
            if (docExts.contains(fi.suffix().toLower())) all << fi;
        }
    }

    std::sort(all.begin(), all.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() > b.lastModified();
    });

    for (int i = 0; i < all.size() && i < topN; ++i) {
        const QFileInfo& fi = all[i];
        ResultItem item;
        item.category    = Category::ProtectedData;
        item.subCategory = SubCategory::ProfileDoc;
        item.path        = fi.absoluteFilePath();
        item.sizeBytes   = fi.size();
        item.drive       = fsutil::driveOf(item.path);
        item.lastUsed    = fi.lastModified();
        item.description = "工作文档";
        item.entryName   = fi.fileName();
        out.push_back(item);
    }
}

} // namespace
#endif // _WIN32

void ProfileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QString local = env("LOCALAPPDATA");
    const QString home  = env("USERPROFILE");

    // 浏览器书签 / 密码库 / Cookie
    addBrowserProfile(local + "\\Google\\Chrome\\User Data", "Chrome", out);
    addBrowserProfile(local + "\\Microsoft\\Edge\\User Data", "Edge", out);

    // 聊天记录：微信（旧版 / 4.0，支持自定义数据目录）、QQ
    for (const QString& root : fsutil::weChatDataRoots()) {
        addChatAccounts(QDir(root).absoluteFilePath("WeChat Files"),  "微信", out);
        addChatAccounts(QDir(root).absoluteFilePath("xwechat_files"), "微信", out);
        addChatAccounts(QDir(root).absoluteFilePath("Tencent Files"), "QQ",   out);
    }

    // 工作文档
    addDocs({home + "\\Documents", home + "\\Downloads"}, docTopN_, out);
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
