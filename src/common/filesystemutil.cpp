#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QRegularExpression>
#include <QSet>
#include <QStorageInfo>
#include <stack>

#ifdef _WIN32
#ifndef _WIN32_DCOM
#define _WIN32_DCOM
#endif
#include <windows.h>
#include <shlobj.h>
#include <shobjidl.h>
#endif

namespace dc::fsutil {

QString formatSize(qint64 bytes)
{
    if (bytes < 0) return "0 B";
    constexpr double KB = 1024.0;
    double v = static_cast<double>(bytes);
    QStringList units = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (v >= KB && u < units.size() - 1) {
        v /= KB;
        ++u;
    }
    return QString("%1 %2").arg(v, 0, 'f', u == 0 ? 0 : 1).arg(units[u]);
}

QString driveRoot(const QString& path)
{
    const QString d = driveOf(path);
    if (d.isEmpty()) return {};
    return d + QLatin1Char('/');
}

qint64 freeBytes(const QString& driveRoot)
{
    if (driveRoot.isEmpty()) return -1;
    QStorageInfo si(driveRoot);
    if (!si.isValid()) return -1;
    return si.bytesAvailable();
}

qint64 directorySize(const QString& path, int maxDepth, int maxEntries)
{
    QFileInfo fi(path);
    if (!fi.exists()) return -1;
    if (fi.isFile()) return fi.size();

    // 深度受限的显式栈遍历：与 QDirIterator::Subdirectories 相比可在达到条目上限 /
    // 深度上限时及时停止，避免临时目录、回收站、聊天缓存等海量小文件把扫描长时间卡死。
    struct Frame { QString dir; int depth; };
    std::stack<Frame> st;
    st.push({path, 0});
    qint64 total = 0;
    long long visited = 0;
    while (!st.empty()) {
        Frame f = st.top();
        st.pop();
        QDir dir(f.dir);
        const QFileInfoList entries =
            dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& e : entries) {
            if (e.isDir()) {
                if (f.depth < maxDepth) st.push({e.absoluteFilePath(), f.depth + 1});
            } else {
                total += e.size();
                if (maxEntries > 0 && ++visited >= maxEntries) return total;
            }
        }
    }
    return total;
}

bool isEmptyDirectory(const QString& path)
{
    QDir dir(path);
    if (!dir.exists()) return false;
    return dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty();
}

bool removeDirectoryRecursive(const QString& path)
{
    QDir dir(path);
    if (!dir.exists()) return true;
    return dir.removeRecursively();
}

bool removeFile(const QString& path)
{
    return QFile::remove(path);
}

bool moveToRecycleBin(const QString& path)
{
#ifdef _WIN32
    const QString abs = QFileInfo(path).absoluteFilePath();
    IShellItem* item = nullptr;
    if (FAILED(SHCreateItemFromParsingName(
            reinterpret_cast<LPCWSTR>(abs.utf16()), nullptr,
            IID_IShellItem, reinterpret_cast<void**>(&item))) || !item) {
        return false;
    }
    IFileOperation* op = nullptr;
    HRESULT hr = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_ALL,
                                  IID_IFileOperation, reinterpret_cast<void**>(&op));
    if (FAILED(hr) || !op) {
        item->Release();
        return false;
    }
    // FOF_ALLOWUNDO：移入回收站保留撤销机会；静默执行不弹系统确认框
    op->SetOperationFlags(FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT |
                          FOF_NOERRORUI | FOFX_ADDUNDORECORD);
    hr = op->DeleteItem(item, nullptr);
    item->Release();
    if (SUCCEEDED(hr)) hr = op->PerformOperations();
    BOOL aborted = FALSE;
    op->GetAnyOperationsAborted(&aborted);
    op->Release();
    return SUCCEEDED(hr) && aborted == FALSE;
#else
    Q_UNUSED(path);
    return false;
#endif
}

bool existsReadable(const QString& path)
{
    QFileInfo fi(path);
    return fi.exists() && fi.isReadable();
}

QString driveOf(const QString& path)
{
#ifdef _WIN32
    if (path.size() >= 2 && path.at(1) == QLatin1Char(':')) {
        return path.left(2).toUpper();
    }
    return "其他";
#else
    Q_UNUSED(path);
    return "/";
#endif
}

QStringList listScannableRoots()
{
    QStringList roots;
#ifdef _WIN32
    for (char c = 'A'; c <= 'Z'; ++c) {
        QString drive = QString("%1:/").arg(c);
        if (QFileInfo::exists(drive)) {
            roots << drive;
        }
    }
#else
    roots << "/";
#endif
    return roots;
}

QStringList listUserScanRoots()
{
    QStringList roots;
#ifdef _WIN32
    const QDir home = QDir::home();
    const QString homePath = home.absolutePath();
    // 用户主目录下常见可写目录：文档、下载、桌面、图片、视频、音乐，以及 AppData 缓存根
    const QStringList subDirs = {
        "Documents", "Downloads", "Desktop", "Pictures", "Videos", "Music",
        "AppData/Local", "AppData/Roaming", "AppData/LocalLow"
    };
    for (const QString& sub : subDirs) {
        const QString p = QDir::cleanPath(homePath + "/" + sub);
        if (QFileInfo::exists(p)) roots << p;
    }
#else
    roots << homePath;
#endif
    return roots;
}

bool isSystemProtectedDir(const QString& path)
{
#ifdef _WIN32
    const QString p = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toUpper();

    // 系统关键目录按本机实际位置解析（系统盘、Program Files、ProgramData 未必在 C:）
    static const QStringList sysPrefixes = [] {
        QStringList out;
        WCHAR buf[MAX_PATH];
        if (GetWindowsDirectoryW(buf, _countof(buf))) {
            out << QString::fromWCharArray(buf).toUpper();
        }
        static const KNOWNFOLDERID kIds[] = {
            FOLDERID_ProgramFiles, FOLDERID_ProgramFilesX86, FOLDERID_ProgramData,
        };
        for (const KNOWNFOLDERID& id : kIds) {
            PWSTR pw = nullptr;
            if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &pw)) && pw) {
                out << QString::fromWCharArray(pw).toUpper();
                CoTaskMemFree(pw);
            }
        }
        return out;
    }();
    for (const QString& pre : sysPrefixes) {
        if (p == pre || p.startsWith(pre + QDir::separator())) return true;
    }

    // 任意卷根下的系统元数据目录：回收站索引、系统卷信息
    static const QRegularExpression volMeta(
        "^[A-Z]:\\\\(\\$RECYCLE\\.BIN|SYSTEM VOLUME INFORMATION)(\\\\|$)",
        QRegularExpression::CaseInsensitiveOption);
    if (volMeta.match(p).hasMatch()) return true;
#endif
    Q_UNUSED(path);
    return false;
}

bool isKnownShellDir(const QString& path)
{
#ifdef _WIN32
    const QString p = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
    const QStringList parts = p.split(QDir::separator(), Qt::SkipEmptyParts);
    if (parts.size() < 2) return false;

    bool underUsers = false;
    for (const QString& seg : parts) {
        if (seg.compare("Users", Qt::CaseInsensitive) == 0) { underUsers = true; break; }
    }
    const bool underPublic =
        p.contains("\\Public\\", Qt::CaseInsensitive) ||
        p.endsWith("\\Public", Qt::CaseInsensitive);
    if (!underUsers && !underPublic) return false;

    static const QStringList shellNames = {
        "desktop", "documents", "downloads", "pictures", "music", "videos",
        "favorites", "links", "saved games", "contacts", "searches",
        "3d objects", "onedrive"
    };
    const QString leaf = parts.last().toLower();
    return shellNames.contains(leaf);
#else
    Q_UNUSED(path);
    return false;
#endif
}

bool isDevDataDir(const QString& path)
{
#ifdef _WIN32
    const QString p = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toLower();
    const QStringList parts = p.split(QDir::separator(), Qt::SkipEmptyParts);
    if (parts.isEmpty()) return false;
    const QString leaf = parts.last();

    // 依赖目录：前端 / 打包工具的海量依赖树，清理价值低
    static const QStringList depNames = {
        "node_modules", ".nuxt", ".next", "vendor", "target", "build", "dist",
        ".gradle", ".m2", ".cargo", ".rustup", ".vscode", ".idea",
        "weappforeignpkgs", "pars_data", "gecko_cache", "globalstorage",
        "webruntime"
    };
    if (depNames.contains(leaf)) return true;

    // 插件 / 插件自更新缓存 / 编辑器与 WebView 运行时自带扩展与索引
    static const QStringList pluginPrefixes = {
        "plugins", "extensions", "languagepacks", "webview", "widevinecdm",
        "crashpad", "gpu cache", "code cache", "local storage", "session storage",
        "indexeddb", "service worker", "localstate", "sharedprotobuf"
    };
    for (const QString& pre : pluginPrefixes) {
        if (leaf.startsWith(pre)) return true;
    }
    return false;
#else
    Q_UNUSED(path);
    return false;
#endif
}

QStringList weChatDataRoots()
{
#ifdef _WIN32
    static const QStringList roots = [] {
        QSet<QString> out;
        const QString appData = QString::fromLocal8Bit(qgetenv("APPDATA"));
        const QDir cfgDir(appData + QStringLiteral("\\Tencent\\xwechat\\config"));
        if (cfgDir.exists()) {
            const QFileInfoList inis = cfgDir.entryInfoList(
                QStringList{QStringLiteral("*.ini")}, QDir::Files);
            for (const QFileInfo& fi : inis) {
                QFile f(fi.absoluteFilePath());
                if (!f.open(QIODevice::ReadOnly)) continue;
                // 文件内容即微信数据根路径（可能带尾部空字节）
                QString path = QString::fromLocal8Bit(f.readAll());
                path.remove(QLatin1Char('\0'));
                path = path.trimmed();
                if (path.contains(QLatin1Char('\\')) && QDir(path).exists()) out << path;
            }
        }
        const QString docs = QDir::homePath() + QStringLiteral("/Documents");
        if (QDir(docs).exists()) out << docs;
        return out.values();
    }();
    return roots;
#else
    return {};
#endif
}

} // namespace dc::fsutil
