#include "regorphanscanner.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStringList>
#include <qglobal.h>

namespace dc {

#ifdef _WIN32
namespace {

// 从命令行 / 图标路径中提取可执行文件路径（处理引号与 ",0" 序号）
QString extractExe(const QString& raw)
{
    QString s = raw.trimmed();
    if (s.startsWith(QLatin1Char('"'))) {
        const int end = s.indexOf(QLatin1Char('"'), 1);
        s = end > 1 ? s.mid(1, end - 1) : s.mid(1);
    } else {
        s = s.section(QLatin1Char(' '), 0, 0);
    }
    const int comma = s.lastIndexOf(QLatin1Char(','));
    if (comma > 0) s = s.left(comma);
    return s;
}

bool pathExistsAny(const QStringList& candidates)
{
    for (const QString& p : candidates) {
        if (p.isEmpty()) continue;
        if (QFileInfo::exists(p)) return true;
    }
    return false;
}

} // namespace
#endif

void RegOrphanScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QStringList uninstallKeys = {
        "HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_LOCAL_MACHINE\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
    };

    for (const QString& rootKey : uninstallKeys) {
        QSettings root(rootKey, QSettings::NativeFormat);
        const QStringList groups = root.childGroups();

        for (const QString& group : groups) {
            const QString key = rootKey + "\\" + group;
            QSettings reg(key, QSettings::NativeFormat);

            const QString displayName = reg.value("DisplayName").toString();
            const QString installLoc  = reg.value("InstallLocation").toString();
            const QString icon        = reg.value("DisplayIcon").toString();
            const QString uninstall    = reg.value("UninstallString").toString();

            const QString exeFromIcon = extractExe(icon);
            const QString exeFromUninstall = extractExe(uninstall);

            QStringList candidates;
            if (!installLoc.isEmpty()) candidates << installLoc;
            candidates << exeFromIcon << exeFromUninstall;

            // 没有任何可判定的路径信息，跳过
            bool hasPath = false;
            for (const QString& c : candidates) {
                if (!c.isEmpty()) { hasPath = true; break; }
            }
            if (!hasPath) continue;

            if (pathExistsAny(candidates)) continue; // 程序仍在，非孤儿

            ResultItem item;
            item.category    = Category::JunkFile;
            item.subCategory = SubCategory::RegOrphan;
            item.path        = key;
            item.source      = key;
            item.entryName   = displayName.isEmpty() ? group : displayName;
            item.advice      = Advice::Caution;
            item.description = "注册表卸载项残留（登记的程序文件已不存在）";
            out.push_back(item);
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
