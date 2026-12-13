#include "shortcutscanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFileInfoList>
#include <qglobal.h>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#endif

namespace dc {

#ifdef _WIN32
namespace {

// 解析 .lnk 快捷方式的目标路径（与启动项扫描器复用同一套 COM 逻辑）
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

QString env(const QString& key, const QString& fallback = {})
{
    const QByteArray v = qgetenv(key.toLocal8Bit());
    return v.isEmpty() ? fallback : QString::fromLocal8Bit(v);
}

} // namespace
#endif

void ShortcutScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    CoInitialize(nullptr);

    const QStringList roots = {
        env("USERPROFILE") + "\\Desktop",
        env("PUBLIC") + "\\Desktop",
        env("APPDATA") + "\\Microsoft\\Windows\\Start Menu\\Programs",
        env("ProgramData") + "\\Microsoft\\Windows\\Start Menu\\Programs"
    };

    for (const QString& root : roots) {
        QDir d(root);
        if (!d.exists()) continue;

        QDirIterator it(root, QStringList{"*.lnk"}, QDir::Files,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            const QFileInfo lnk = it.fileInfo();
            const QString target = resolveLnk(lnk.absoluteFilePath());

            // 目标为空，或目标已不存在，判定为失效快捷方式
            const bool broken = target.isEmpty() || !QFileInfo::exists(target);
            if (!broken) continue;

            ResultItem item;
            item.category    = Category::JunkFile;
            item.subCategory = SubCategory::BrokenShortcut;
            item.path        = lnk.absoluteFilePath();
            item.linkPath    = lnk.absoluteFilePath();
            item.sizeBytes   = lnk.size();
            item.drive       = fsutil::driveOf(lnk.absoluteFilePath());
            item.entryName   = lnk.completeBaseName();
            item.description = target.isEmpty()
                ? QString("失效快捷方式 · 无法解析目标")
                : QString("失效快捷方式 · 目标不存在：%1").arg(target);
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
