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
    HANDLE h = OpenProcess(PROCESS_TERMINAL, FALSE, static_cast<DWORD>(pid));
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
