#include "uninstaller.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QProcess>
#include <QRegularExpression>
#include <QStringList>

namespace dc {

namespace {

// 从显示名提取用于匹配目录 / 快捷方式的关键词（去版本号、括号，长度 ≥ 3）。
QStringList nameTokens(const QString& displayName)
{
    QString s = displayName.toLower();
    s.remove(QRegularExpression("[\\(\\)\\[\\]]"));
    s.remove(QRegularExpression("\\b\\d+(\\.\\d+)*\\b")); // 去版本号数字
    QStringList out;
    const QStringList parts = s.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
    for (const QString& p : parts) {
        if (p.length() >= 3 && !out.contains(p)) out << p;
    }
    return out;
}

bool nameMatches(const QString& displayName, const QString& fileName)
{
    const QStringList tokens = nameTokens(displayName);
    if (tokens.isEmpty()) return false;
    const QString leaf = fileName.toLower();
    for (const QString& t : tokens) {
        if (leaf.contains(t)) return true;
    }
    return false;
}

QStringList shellMenuDirs()
{
    const QString home = QDir::homePath();
    return {
        "C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs",
        home + "/AppData/Roaming/Microsoft/Windows/Start Menu/Programs"
    };
}

QStringList startupDirs()
{
    const QString home = QDir::homePath();
    return {
        "C:\\ProgramData\\Microsoft\\Windows\\Start Menu\\Programs\\Startup",
        home + "/AppData/Roaming/Microsoft/Windows/Start Menu/Programs/Startup"
    };
}

// 递归列出目录下所有 .lnk 快捷方式。
QStringList listShortcuts(const QString& root)
{
    QStringList out;
    QDir dir(root);
    if (!dir.exists()) return out;
    const QFileInfoList stack = dir.entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot);
    for (const QFileInfo& fi : stack) {
        if (fi.isDir()) {
            out << listShortcuts(fi.absoluteFilePath());
        } else if (fi.suffix().compare("lnk", Qt::CaseInsensitive) == 0) {
            out << fi.absoluteFilePath();
        }
    }
    return out;
}

} // namespace

bool Uninstaller::runOfficialUninstall(const ResultItem& app)
{
    // 优先使用静默卸载串（QuietUninstallString）：无弹窗完成后再回退交互式向导。
    // 经 cmd /C 解析带引号与参数的卸载命令，分离进程由官方卸载器接管。
    if (!app.quietUninstallCmd.trimmed().isEmpty()) {
        if (QProcess::startDetached("cmd.exe",
                QStringList{"/C", app.quietUninstallCmd.trimmed()})) {
            return true;
        }
    }
    if (app.uninstallCmd.trimmed().isEmpty()) return false;
    return QProcess::startDetached("cmd.exe", QStringList{"/C", app.uninstallCmd});
}

bool Uninstaller::isCleanableResidual(const QString& path, const ResultItem& app)
{
    QFileInfo fi(path);
    if (!fi.exists()) return false;
    const QString p = QDir::toNativeSeparators(fi.absoluteFilePath());
    const QString home = QDir::toNativeSeparators(QDir::homePath());

    // 拒绝盘根与 Windows 系统目录
    if (p.endsWith(":\\")) return false;
    if (p.startsWith("C:\\Windows\\", Qt::CaseInsensitive)) return false;

    // 拒绝用户个人壳目录（文档 / 桌面 / 下载 / 图片等）
    static const QStringList shell = {
        "Desktop", "Documents", "Downloads", "Pictures", "Music", "Videos",
        "Favorites", "Links", "Saved Games", "Contacts", "Searches", "OneDrive"
    };
    for (const QString& s : shell) {
        const QString base = home + "\\" + s;
        if (p.compare(base, Qt::CaseInsensitive) == 0 ||
            p.startsWith(base + "\\", Qt::CaseInsensitive)) {
            return false;
        }
    }

    // 安装目录内的残留允许清理；AppData 下需文件名与软件名匹配。
    if (!app.path.isEmpty() &&
        p.startsWith(QDir::toNativeSeparators(app.path), Qt::CaseInsensitive)) {
        return true;
    }

    const bool inAppData =
        p.contains("\\AppData\\Local\\", Qt::CaseInsensitive) ||
        p.contains("\\AppData\\Roaming\\", Qt::CaseInsensitive) ||
        p.contains("\\AppData\\LocalLow\\", Qt::CaseInsensitive);
    return inAppData && nameMatches(app.entryName, fi.fileName());
}

QStringList Uninstaller::findShortcuts(const QString& displayName) const
{
    QStringList matched;
    for (const QString& root : shellMenuDirs()) {
        const QStringList links = listShortcuts(root);
        for (const QString& lnk : links) {
            if (nameMatches(displayName, QFileInfo(lnk).fileName())) matched << lnk;
        }
    }
    return matched;
}

void Uninstaller::removeStartupEntries(const ResultItem& app, CleanReport& report)
{
#ifdef _WIN32
    const QStringList runKeys = {
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        "HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        "HKEY_LOCAL_MACHINE\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run"
    };

    for (const QString& key : runKeys) {
        QSettings settings(key, QSettings::NativeFormat);
        const QStringList names = settings.childKeys();
        for (const QString& name : names) {
            const QString data = settings.value(name).toString();
            const bool hit = nameMatches(app.entryName, name) ||
                             (!app.path.isEmpty() && data.contains(app.path, Qt::CaseInsensitive)) ||
                             nameMatches(app.entryName, data);
            if (hit) {
                settings.remove(name);
                ++report.success;
            }
        }
        settings.sync();
    }

    // 启动文件夹快捷方式
    for (const QString& dir : startupDirs()) {
        const QStringList links = listShortcuts(dir);
        for (const QString& lnk : links) {
            if (nameMatches(app.entryName, QFileInfo(lnk).fileName())) {
                if (fsutil::removeFile(lnk)) ++report.success;
                else { ++report.failed; report.failedPaths << lnk; }
            }
        }
    }
#else
    Q_UNUSED(app);
    Q_UNUSED(report);
#endif
}

CleanReport Uninstaller::purgeResidual(const ResultItem& app)
{
    CleanReport report;

    // 1) 移除注册表卸载项
    if (!app.regKey.isEmpty()) {
        QSettings reg(app.regKey, QSettings::NativeFormat);
        reg.remove("");
        reg.sync();
        ++report.success;
    }

    // 2) 清理残留缓存 / 配置目录（限定安全范围）
    for (const QString& dir : app.residualDirs) {
        if (!isCleanableResidual(dir, app)) continue;
        const qint64 size = fsutil::directorySize(dir);
        if (fsutil::removeDirectoryRecursive(dir)) {
            ++report.success;
            report.freedBytes += size > 0 ? size : 0;
        } else {
            ++report.failed;
            report.failedPaths << dir;
        }
    }

    // 3) 安装目录残留：仅当已被卸载器清空为空目录时删除，避免误删程序文件。
    if (!app.path.isEmpty() && QFileInfo::exists(app.path)) {
        if (fsutil::isEmptyDirectory(app.path)) {
            if (fsutil::removeDirectoryRecursive(app.path)) ++report.success;
            else { ++report.failed; report.failedPaths << app.path; }
        }
    }

    // 4) 开始菜单快捷方式
    const QStringList shortcuts = findShortcuts(app.entryName);
    for (const QString& lnk : shortcuts) {
        if (fsutil::removeFile(lnk)) ++report.success;
        else { ++report.failed; report.failedPaths << lnk; }
    }

    // 5) 开机启动项
    removeStartupEntries(app, report);

    return report;
}

} // namespace dc
