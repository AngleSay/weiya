#include "startupscanner.h"
#include "processadvice.h"
#include "filesystemutil.h"

#include <QSettings>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QRegularExpression>
#include <qglobal.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#endif

namespace dc {

#ifdef _WIN32
namespace {

// 展开命令行中的 %VAR% 环境变量（如 %windir%）
QString expandEnv(const QString& src)
{
    if (!src.contains(QLatin1Char('%'))) return src;
    WCHAR out[32768];
    DWORD n = ExpandEnvironmentStringsW(reinterpret_cast<LPCWSTR>(src.utf16()),
                                        out, _countof(out));
    return n > 0 ? QString::fromWCharArray(out) : src;
}

// 从启动命令行中提取可执行文件路径：先去引号，无引号时按可执行扩展名
// 定位结束位置，避免把含空格的路径（如 C:\Program Files\...）截断成 C:\Program。
QString extractExe(const QString& cmd)
{
    QString c = expandEnv(cmd.trimmed());
    if (c.startsWith(QLatin1Char('"'))) {
        const int end = c.indexOf(QLatin1Char('"'), 1);
        return end > 1 ? c.mid(1, end - 1) : c.mid(1);
    }
    static const QRegularExpression re(
        "\\.(exe|com|bat|cmd|lnk|msi|scr)\\b",
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch m = re.match(c);
    if (m.hasMatch()) {
        return c.left(m.capturedEnd());
    }
    return c.section(QLatin1Char(' '), 0, 0);
}

// 解析 .lnk 快捷方式的目标路径
QString resolveLnk(const QString& lnkPath)
{
    QString target;
    IShellLinkW* sl = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_IShellLinkW, reinterpret_cast<void**>(&sl)))) {
        IPersistFile* pf = nullptr;
        if (SUCCEEDED(sl->QueryInterface(IID_IPersistFile, reinterpret_cast<void**>(&pf)))) {
            if (SUCCEEDED(pf->Load(reinterpret_cast<LPCWSTR>(lnkPath.utf16()), 0))) {
                WCHAR buf[MAX_PATH];
                WIN32_FIND_DATAW findData{};
                if (SUCCEEDED(sl->GetPath(buf, MAX_PATH, &findData, SLGP_SHORTPATH))) {
                    target = QString::fromWCharArray(buf);
                }
            }
            pf->Release();
        }
        sl->Release();
    }
    return target;
}

} // namespace
#endif

void StartupScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    CoInitialize(nullptr);

    // 1) 注册表 Run 键（用户 / 全局 / WOW6432）
    const QStringList regKeys = {
        "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        "HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
        "HKEY_LOCAL_MACHINE\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run"
    };

    for (const QString& key : regKeys) {
        QSettings settings(key, QSettings::NativeFormat);
        const QStringList names = settings.childKeys();
        for (const QString& name : names) {
            const QString cmd = settings.value(name).toString();
            const QString exe = extractExe(cmd);
            QFileInfo fi(exe);
            const qint64 sz = fi.exists() ? fi.size() : 0;
            const Advice adv = advice::classify(name, exe);

            ResultItem item;
            item.category    = Category::StartupEntry;
            item.subCategory = SubCategory::StartupReg;
            if (!isEnabled(item.subCategory)) continue;
            item.path        = exe;
            item.sizeBytes   = sz;
            item.drive       = fsutil::driveOf(exe);
            item.source      = key;
            item.entryName   = name;
            item.advice      = adv;
            item.description = QString("%1 · 注册表启动项").arg(name);
            out.push_back(item);
        }
    }

    // 2) 启动文件夹（用户 / 全局）
    const QString appData = QString::fromLocal8Bit(qgetenv("APPDATA"));
    const QString programData = QString::fromLocal8Bit(qgetenv("ProgramData"));
    const QStringList folders = {
        appData + "\\Microsoft\\Windows\\Start Menu\\Programs\\Startup",
        programData + "\\Microsoft\\Windows\\Start Menu\\Programs\\Startup"
    };

    for (const QString& dir : folders) {
        QDir d(dir);
        if (!d.exists()) continue;
        const QFileInfoList links = d.entryInfoList(QStringList{"*.lnk"}, QDir::Files);
        for (const QFileInfo& lnk : links) {
            const QString target = resolveLnk(lnk.absoluteFilePath());
            const QString exeName = lnk.completeBaseName();
            QFileInfo fi(target);
            const qint64 sz = fi.exists() ? fi.size() : 0;
            const Advice adv = advice::classify(exeName, target);

            ResultItem item;
            item.category    = Category::StartupEntry;
            item.subCategory = SubCategory::StartupFolder;
            if (!isEnabled(item.subCategory)) continue;
            item.path        = target;
            item.sizeBytes   = sz;
            item.drive       = fsutil::driveOf(target);
            item.source      = "启动文件夹";
            item.entryName   = exeName;
            item.linkPath    = lnk.absoluteFilePath();
            item.advice      = adv;
            item.description = QString("%1 · 启动文件夹").arg(exeName);
            out.push_back(item);
        }
    }

    CoUninitialize();
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
