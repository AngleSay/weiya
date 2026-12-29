#include "cleaner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QProcess>
#include <QDateTime>
#include <QMap>
#include <QQueue>
#include <QSet>
#include <QRegularExpression>

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <shlobj.h>
#include <QFileInfo>
#include <QFile>
#include <QDir>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#endif

namespace dc {

namespace {
// 依据失败表现做归因：区分占用 / 权限 / 不存在 / 保护
FailReason diagnose(const QString& path, bool existedBefore)
{
    if (!existedBefore) return FailReason::Missing;
    QFileInfo fi(path);
    if (!fi.exists()) return FailReason::Missing;
    const QFile::Permissions p = fi.permissions();
    if (!(p & QFile::WriteUser)) return FailReason::Permission;
    // 其余占用/锁定类失败归为占用
    return FailReason::InUse;
}
} // namespace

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
    WCHAR winBuf[MAX_PATH];
    const QString winDir = GetWindowsDirectoryW(winBuf, _countof(winBuf))
        ? QString::fromWCharArray(winBuf)
        : QString("C:\\Windows");
    static const QStringList allowedWinRel = {
        "\\Temp",
        "\\SoftwareDistribution\\Download",
        "\\Prefetch",
        "\\Minidump",
        "\\Logs\\CBS",
    };
    for (const QString& rel : allowedWinRel) {
        const QString a = winDir + rel;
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
        ".cargo\\registry",
        ".nuget\\packages",
        ".cache\\huggingface",
        "AppData\\Local\\pip\\Cache",
        "AppData\\Local\\go-build",
        "AppData\\Local\\uv\\cache",
        "AppData\\Local\\pnpm\\store",
        "AppData\\Local\\pnpm-cache",
        "AppData\\Local\\bun\\install\\cache",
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
        "Documents\\Tencent Files",
        "Documents\\WXWork"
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
        "AppData\\Local\\Mozilla\\Firefox\\Profiles",
        "AppData\\Local\\BraveSoftware",
        "AppData\\Local\\Vivaldi",
        "AppData\\Local\\360Chrome",
        "AppData\\Local\\Tencent\\QQBrowser",
        "AppData\\Roaming\\Opera Software",
        "AppData\\Roaming\\Microsoft\\Windows\\Recent"
    };
    for (const QString& rel : browserRecentUnderHome) {
        const QString full = home + QDir::separator() + rel;
        if (p.compare(full, Qt::CaseInsensitive) == 0 ||
            p.startsWith(full + QDir::separator(), Qt::CaseInsensitive)) {
            return false;
        }
    }

    // 系统关键目录：按本机实际位置解析（Windows 目录、Program Files、ProgramData
    // 未必位于 C 盘，不能用盘符硬编码）
    QStringList protectedPrefix;
    protectedPrefix << winDir;
    static const KNOWNFOLDERID kFolderIds[] = {
        FOLDERID_ProgramFiles, FOLDERID_ProgramFilesX86, FOLDERID_ProgramData,
    };
    for (const KNOWNFOLDERID& id : kFolderIds) {
        PWSTR pw = nullptr;
        if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &pw)) && pw) {
            protectedPrefix << QDir::toNativeSeparators(QString::fromWCharArray(pw));
            CoTaskMemFree(pw);
        }
    }
    protectedPrefix << QDir::homePath();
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

CleanReport Cleaner::clean(const QList<ResultItem>& items, CleanProgressCb cb)
{
    CleanReport report;

#ifdef _WIN32
    // 注册表残留项备份目录：删除前逐条导出 .reg，失败则不删除，保证可恢复
    QString regBackupDir;
#endif

    const int total = items.size();
    int done = 0;
    for (const ResultItem& item : items) {
        if (!item.selected) continue;
        if (cb) cb(done, total, item.path);
        ++done;
        // 红线：个人资料（书签 / 密码库 / Cookie / 聊天记录 / 工作文档）永不自动删除
        if (item.category == Category::ProtectedData) {
            ++report.failed;
            report.failedPaths << item.path;
            continue;
        }

#ifdef _WIN32
        // 注册表孤儿卸载项：导出 .reg 备份成功后删除整个键
        if (item.subCategory == SubCategory::RegOrphan) {
            if (regBackupDir.isEmpty()) {
                regBackupDir = QDir::homePath() + "/AppData/Roaming/WeiYa/reg-backup/"
                             + QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
                QDir().mkpath(regBackupDir);
            }
            const QString backupFile = regBackupDir + "/" + item.entryName + ".reg";
            const int rc = QProcess::execute(
                "reg.exe", QStringList{"export", item.path, backupFile, "/y"});
            if (rc == 0) {
                QSettings reg(item.path, QSettings::NativeFormat);
                reg.remove("");
                if (!reg.childKeys().isEmpty() || !reg.childGroups().isEmpty()) {
                    ++report.failed;
                    report.failedPaths << item.path;
                } else {
                    ++report.success;
                }
            } else {
                ++report.failed;
                report.failedPaths << item.path + "（备份失败，未删除）";
            }
            continue;
        }
#endif

        if (isProtected(item.path)) {
            ++report.failed;
            report.failedPaths << item.path;
            report.failedReasons << failReasonText(FailReason::Protected);
            continue;
        }

        bool ok = false;
        if (item.subCategory == SubCategory::RecycleBin) {
            // 回收站条目本身就是回收站内容，直接删除
            ok = item.isDirectory ? fsutil::removeDirectoryRecursive(item.path)
                                  : fsutil::removeFile(item.path);
        } else {
            // 其余条目优先移入回收站（可撤销），失败再退回永久删除
            ok = fsutil::moveToRecycleBin(item.path);
            if (!ok) {
                ok = item.isDirectory ? fsutil::removeDirectoryRecursive(item.path)
                                      : fsutil::removeFile(item.path);
            }
        }

        if (ok) {
            ++report.success;
            report.freedBytes += item.sizeBytes;
        } else {
            ++report.failed;
            const FailReason reason = diagnose(item.path, true);
            report.failedPaths << item.path;
            report.failedReasons << failReasonText(reason);
        }
    }
    if (cb) cb(total, total, QString());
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

bool Cleaner::killProcessTree(quint64 pid)
{
#ifdef _WIN32
    // 快照全部进程，建立 pid → ppid 映射后收集目标进程的全部子孙
    QMap<quint64, quint64> ppidOf;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return killProcess(pid);
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            ppidOf.insert(pe.th32ProcessID, pe.th32ParentProcessID);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    // BFS 收集子孙（父先于子入列），终止时倒序执行：先杀子孙再杀本体，
    // 避免父进程先退出后子孙被托管续命
    QList<quint64> order;
    QQueue<quint64> queue;
    QSet<quint64> seen;
    queue.enqueue(static_cast<quint64>(pid));
    seen.insert(static_cast<quint64>(pid));
    while (!queue.isEmpty()) {
        const quint64 cur = queue.dequeue();
        order.append(cur);
        for (auto it = ppidOf.constBegin(); it != ppidOf.constEnd(); ++it) {
            if (it.value() == cur && !seen.contains(it.key())) {
                seen.insert(it.key());
                queue.enqueue(it.key());
            }
        }
    }

    bool ok = true;
    for (auto it = order.crbegin(); it != order.crend(); ++it) {
        if (!killProcess(*it)) ok = false;
    }
    return ok;
#else
    return killProcess(pid);
#endif
}

CleanReport Cleaner::disableStartups(const QList<ResultItem>& items)
{
    CleanReport report;
#ifdef _WIN32
    const QString backupDir =
        QDir::homePath() + "/AppData/Roaming/WeiYa/disabled-startup";
    QDir().mkpath(backupDir);

    // 服务禁用：把原始 Start 值写入备份 ini，恢复时按此还原（3=手动，2=自动）
    const QString svcBackupFile = backupDir + "/services.ini";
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
        if (item.subCategory == SubCategory::StartupReg ||
            item.subCategory == SubCategory::StartupFolder) {
            if (item.subCategory == SubCategory::StartupReg) {
                QSettings settings(item.source, QSettings::NativeFormat);
                settings.remove(item.entryName);
                ok = !settings.childKeys().contains(item.entryName);
            } else if (!item.linkPath.isEmpty()) {
                const QFileInfo fi(item.linkPath);
                const QString dest = QDir(backupDir).absoluteFilePath(fi.fileName());
                ok = QFile::rename(item.linkPath, dest);
            }
        } else if (item.subCategory == SubCategory::StartupTask) {
            // 计划任务：schtasks 禁用（任务定义保留，可随时重新启用）
            const int rc = QProcess::execute("schtasks.exe",
                QStringList{"/Change", "/TN", item.source, "/DISABLE"});
            ok = rc == 0;
        } else if (item.subCategory == SubCategory::StartupService) {
            // 系统服务：Start 4 = 禁用；原值落盘备份
            const int origStart = QSettings(item.source, QSettings::NativeFormat)
                                      .value("Start", 3).toInt();
            QSettings backup(svcBackupFile, QSettings::IniFormat);
            backup.setValue(item.entryName + "/start", origStart);
            backup.setValue(item.entryName + "/key", item.source);
            backup.sync();

            QSettings svc(item.source, QSettings::NativeFormat);
            svc.setValue("Start", 4);
            svc.sync();
            ok = svc.value("Start").toInt() == 4;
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
