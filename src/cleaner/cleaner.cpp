#include "cleaner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QRegularExpression>

#ifdef _WIN32
#include <windows.h>
#endif

namespace dc {

// 兜底保护：不允许删除系统关键位置 / 盘根目录
static bool isProtected(const QString& path)
{
    QFileInfo fi(path);
    const QString p = QDir::toNativeSeparators(fi.absoluteFilePath());

    // 盘根目录（形如盘符加反斜杠）
    static const QRegularExpression driveRoot(
        "^[A-Z]:\\\\$", QRegularExpression::CaseInsensitiveOption);
    if (driveRoot.match(p).hasMatch()) return true;

#ifdef _WIN32
    // 明确可再生的系统缓存：虽位于 Windows 目录下，但允许清理
    static const QStringList allowedUnderWindows = {
        "C:\\Windows\\Temp",
        "C:\\Windows\\SoftwareDistribution\\Download",
        "C:\\Windows\\Prefetch",
        "C:\\Windows\\Minidump",
        "C:\\Windows\\Logs\\CBS",
    };
    for (const QString& a : allowedUnderWindows) {
        if (p.compare(a, Qt::CaseInsensitive) == 0 ||
            p.startsWith(a + QDir::separator(), Qt::CaseInsensitive)) {
            return false;
        }
    }

    // 用户目录下的开发缓存：虽位于 home 下，但属于可再生缓存
    const QString home = QDir::toNativeSeparators(QDir::homePath());
    static const QStringList devUnderHome = {
        ".gradle\\caches",
        ".m2\\repository",
        ".npm",
        "AppData\\Local\\pip\\Cache",
        "AppData\\Local\\go-build",
        "AppData\\Roaming\\npm-cache",
        "AppData\\Local\\Yarn\\Cache"
    };
    for (const QString& rel : devUnderHome) {
        const QString full = home + QDir::separator() + rel;
        if (p.compare(full, Qt::CaseInsensitive) == 0 ||
            p.startsWith(full + QDir::separator(), Qt::CaseInsensitive)) {
            return false;
        }
    }

    // 用户桌面 / 开始菜单下的失效快捷方式：允许清理
    static const QStringList linkUnderHome = {
        "Desktop",
        "AppData\\Roaming\\Microsoft\\Windows\\Start Menu"
    };
    for (const QString& rel : linkUnderHome) {
        const QString full = home + QDir::separator() + rel;
        if (p.compare(full, Qt::CaseInsensitive) == 0 ||
            p.startsWith(full + QDir::separator(), Qt::CaseInsensitive)) {
            return false;
        }
    }

    // 聊天软件账号目录下的可再生缓存（消息库受 ProtectedData 层兜底保护）
    static const QStringList chatUnderHome = {
        "Documents\\WeChat Files",
        "Documents\\xwechat_files",
        "Documents\\Tencent Files"
    };
    for (const QString& rel : chatUnderHome) {
        const QString full = home + QDir::separator() + rel;
        if (p.compare(full, Qt::CaseInsensitive) == 0 ||
            p.startsWith(full + QDir::separator(), Qt::CaseInsensitive)) {
            return false;
        }
    }

    // 浏览器可再生缓存 / 站点数据，以及最近文档痕迹快捷方式
    static const QStringList browserRecentUnderHome = {
        "AppData\\Local\\Google\\Chrome\\User Data",
        "AppData\\Local\\Microsoft\\Edge\\User Data",
        "AppData\\Roaming\\Microsoft\\Windows\\Recent"
    };
    for (const QString& rel : browserRecentUnderHome) {
        const QString full = home + QDir::separator() + rel;
        if (p.compare(full, Qt::CaseInsensitive) == 0 ||
            p.startsWith(full + QDir::separator(), Qt::CaseInsensitive)) {
            return false;
        }
    }

    static const QStringList protectedPrefix = {
        "C:\\Windows",
        "C:\\Program Files",
        "C:\\Program Files (x86)",
        "C:\\ProgramData",
        QDir::homePath(),
    };
#else
    static const QStringList protectedPrefix = {
        "/", "/etc", "/usr", "/bin", "/sbin", "/home", "/root", "/var"
    };
#endif
    for (const QString& pre : protectedPrefix) {
        if (p.compare(pre, Qt::CaseInsensitive) == 0 ||
            p.startsWith(pre + QDir::separator(), Qt::CaseInsensitive)) {
            return true;
        }
    }
    return false;
}

CleanReport Cleaner::clean(const QList<ResultItem>& items)
{
    CleanReport report;

    for (const ResultItem& item : items) {
        if (!item.selected) continue;
        // 红线：个人资料（书签 / 密码库 / Cookie / 聊天记录 / 工作文档）永不自动删除
        if (item.category == Category::ProtectedData) {
            ++report.failed;
            report.failedPaths << item.path;
            continue;
        }
        if (isProtected(item.path)) {
            ++report.failed;
            report.failedPaths << item.path;
            continue;
        }

        bool ok = false;
        if (item.isDirectory) {
            ok = fsutil::removeDirectoryRecursive(item.path);
        } else {
            ok = fsutil::removeFile(item.path);
        }

        if (ok) {
            ++report.success;
            report.freedBytes += item.sizeBytes;
        } else {
            ++report.failed;
            report.failedPaths << item.path;
        }
    }
    return report;
}

bool Cleaner::killProcess(quint64 pid)
{
#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
    if (!h) return false;
    const BOOL ok = TerminateProcess(h, 0);
    CloseHandle(h);
    return ok != FALSE;
#else
    Q_UNUSED(pid);
    return false;
#endif
}

CleanReport Cleaner::disableStartups(const QList<ResultItem>& items)
{
    CleanReport report;
#ifdef _WIN32
    const QString backupDir =
        QDir::homePath() + "/AppData/Roaming/weiya/disabled-startup";
    QDir().mkpath(backupDir);
#endif

    for (const ResultItem& item : items) {
        if (!item.selected) continue;
        // 系统关键 / 安全软件不允许禁用
        if (item.advice == Advice::Keep) {
            ++report.failed;
            report.failedPaths << item.path;
            continue;
        }

        bool ok = false;
#ifdef _WIN32
        if (item.subCategory == SubCategory::StartupReg) {
            QSettings settings(item.source, QSettings::NativeFormat);
            settings.remove(item.entryName);
            ok = !settings.childKeys().contains(item.entryName);
        } else if (item.subCategory == SubCategory::StartupFolder &&
                   !item.linkPath.isEmpty()) {
            const QFileInfo fi(item.linkPath);
            const QString dest = QDir(backupDir).absoluteFilePath(fi.fileName());
            ok = QFile::rename(item.linkPath, dest);
        }
#endif
        if (ok) {
            ++report.success;
        } else {
            ++report.failed;
            report.failedPaths << item.path;
        }
    }
    return report;
}

} // namespace dc
