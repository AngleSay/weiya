#include "startupscanner.h"
#include "processadvice.h"
#include "filesystemutil.h"

#include <QSettings>
#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QRegularExpression>
#include <QProcess>
#include <functional>
#include <qglobal.h>

#ifdef _WIN32
#ifndef _WIN32_DCOM
#define _WIN32_DCOM
#endif
// 让 taskschd.h 中 COM GUID 在本编译单元落地定义（CLSID_TaskScheduler 等）
#ifndef INITGUID
#define INITGUID
#endif
#include <windows.h>
#include <shlobj.h>
#include <objbase.h>
#include <comdef.h>
#include <taskschd.h>
#endif

namespace dc {

#ifdef _WIN32
namespace {

advice::ScoreResult scoreStartup(const QString& name, const QString& exe,
                                 const QString& sourceType, const QString& company = {})
{
    advice::ScoreInput si;
    si.exeName = name;
    si.imagePath = exe;
    si.companyName = company;
    si.sourceType = sourceType;
    si.signedKnown = !company.isEmpty();
    return advice::scoreNecessity(si);
}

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

// 读取 StartupApproved 状态：任务管理器对启动项的启停写在 Explorer 下的
// StartupApproved 存储中，首个字节 2 = 启用，其余为禁用。无记录时按启用处理。
bool startupApprovedDisabled(const QString& hiveKey, const QString& store,
                             const QString& valueName)
{
    QSettings s(hiveKey + "\\Explorer\\StartupApproved\\" + store, QSettings::NativeFormat);
    const QByteArray data = s.value(valueName).toByteArray();
    if (data.isEmpty()) return false;
    return static_cast<unsigned char>(data.at(0)) != 0x02;
}

} // namespace
#endif

void StartupScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    CoInitialize(nullptr);

    // 1) 注册表 Run / RunOnce 键（用户 / 全局 / WOW6432）
    struct RegStartup { const char* key; bool runOnce; const char* store; };
    static const RegStartup kRegStartups[] = {
        {"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run", false, "Run"},
        {"HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\Run", false, "Run"},
        {"HKEY_LOCAL_MACHINE\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Run", false, "Run"},
        {"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", true, "RunOnce"},
        {"HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion\\RunOnce", true, "RunOnce"},
        {"HKEY_LOCAL_MACHINE\\Software\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\RunOnce", true, "RunOnce"},
    };

    for (const RegStartup& rs : kRegStartups) {
        const QString key = QString::fromLatin1(rs.key);
        QSettings settings(key, QSettings::NativeFormat);
        const QStringList names = settings.childKeys();
        for (const QString& name : names) {
            const QString cmd = settings.value(name).toString();
            const QString exe = extractExe(cmd);
            QFileInfo fi(exe);
            const qint64 sz = fi.exists() ? fi.size() : 0;
            const advice::ScoreResult sr = scoreStartup(name, exe, "registry");

            ResultItem item;
            item.category    = Category::StartupEntry;
            item.subCategory = SubCategory::StartupReg;
            if (!isEnabled(item.subCategory)) continue;
            item.path        = exe;
            item.sizeBytes   = sz;
            item.drive       = fsutil::driveOf(exe);
            item.source      = key;
            item.entryName   = name;
            item.advice      = sr.advice;
            item.necessityScore = sr.score;
            item.riskReason  = sr.reason;
            item.description = QString("%1 · 注册表启动项%2")
                .arg(name, rs.runOnce ? "（RunOnce，仅运行一次）" : "");

            // StartupApproved 状态：已被任务管理器禁用的启动项单独标注
            const QString hive = key.startsWith("HKEY_CURRENT_USER")
                ? "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion"
                : "HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion";
            if (startupApprovedDisabled(hive, QString::fromLatin1(rs.store), name)) {
                item.description += "【任务管理器已禁用】";
            }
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
            const advice::ScoreResult sr = scoreStartup(exeName, target, "folder");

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
            item.advice      = sr.advice;
            item.necessityScore = sr.score;
            item.riskReason  = sr.reason;
            item.description = QString("%1 · 启动文件夹").arg(exeName);
            if (startupApprovedDisabled(
                    "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion",
                    "StartupFolder", lnk.fileName())) {
                item.description += "【任务管理器已禁用】";
            }
            out.push_back(item);
        }
    }

    // 3) 计划任务：经 Task Scheduler COM API 枚举（避免 schtasks 输出本地化差异），
    //    只收录「已启用触发器」的任务，禁用状态单独标注
    if (isEnabled(SubCategory::StartupTask)) {
        ITaskService* svc = nullptr;
        if (SUCCEEDED(CoCreateInstance(CLSID_TaskScheduler, nullptr, CLSCTX_INPROC_SERVER,
                                       IID_ITaskService, reinterpret_cast<void**>(&svc)))) {
            if (SUCCEEDED(svc->Connect(_variant_t(), _variant_t(), _variant_t(), _variant_t()))) {
                ITaskFolder* rootFolder = nullptr;
                if (SUCCEEDED(svc->GetFolder(const_cast<BSTR>(L"\\"), &rootFolder))) {
                    std::function<void(ITaskFolder*)> walk = [&](ITaskFolder* folder) {
                        IRegisteredTaskCollection* tasks = nullptr;
                        if (FAILED(folder->GetTasks(TASK_ENUM_HIDDEN, &tasks)) || !tasks) return;
                        LONG n = 0;
                        tasks->get_Count(&n);
                        for (LONG i = 1; i <= n; ++i) {
                            IRegisteredTask* t = nullptr;
                            if (FAILED(tasks->get_Item(_variant_t(i), &t)) || !t) continue;
                            BSTR bstrName = nullptr, bstrPath = nullptr;
                            t->get_Name(&bstrName);
                            t->get_Path(&bstrPath);
                            TASK_STATE state = TASK_STATE_UNKNOWN;
                            t->get_State(&state);

                            ITaskDefinition* def = nullptr;
                            bool hasEnabledTrigger = false;
                            QString exe;
                            if (SUCCEEDED(t->get_Definition(&def)) && def) {
                                ITriggerCollection* trig = nullptr;
                                if (SUCCEEDED(def->get_Triggers(&trig)) && trig) {
                                    LONG tn = 0;
                                    trig->get_Count(&tn);
                                    for (LONG k = 1; k <= tn; ++k) {
                                        ITrigger* one = nullptr;
                                        if (SUCCEEDED(trig->get_Item(k, &one)) && one) {
                                            VARIANT_BOOL enabled = VARIANT_FALSE;
                                            one->get_Enabled(&enabled);
                                            if (enabled == VARIANT_TRUE) hasEnabledTrigger = true;
                                            one->Release();
                                        }
                                    }
                                    trig->Release();
                                }
                                IActionCollection* acts = nullptr;
                                if (SUCCEEDED(def->get_Actions(&acts)) && acts) {
                                    LONG an = 0;
                                    acts->get_Count(&an);
                                    for (LONG k = 1; k <= an && k <= 1; ++k) {
                                        IAction* act = nullptr;
                                        if (SUCCEEDED(acts->get_Item(k, &act)) && act) {
                                            IExecAction* exec = nullptr;
                                            if (SUCCEEDED(act->QueryInterface(
                                                    IID_IExecAction, reinterpret_cast<void**>(&exec))) && exec) {
                                                BSTR bstrExe = nullptr;
                                                exec->get_Path(&bstrExe);
                                                if (bstrExe) exe = QString::fromWCharArray(bstrExe);
                                                exec->Release();
                                            }
                                            act->Release();
                                        }
                                    }
                                    acts->Release();
                                }
                                def->Release();
                            }

                            const QString name = bstrName ? QString::fromWCharArray(bstrName) : QString();
                            const QString taskPath = bstrPath ? QString::fromWCharArray(bstrPath) : QString();
                            if (bstrName) SysFreeString(bstrName);
                            if (bstrPath) SysFreeString(bstrPath);

                            if (!name.isEmpty() && hasEnabledTrigger) {
                                const QString fullExe = expandEnv(exe);
                                const advice::ScoreResult sr = scoreStartup(name, fullExe, "task");
                                ResultItem item;
                                item.category    = Category::StartupEntry;
                                item.subCategory = SubCategory::StartupTask;
                                item.path        = fullExe;
                                item.drive       = fsutil::driveOf(fullExe);
                                item.source      = taskPath;   // 完整任务路径，禁用用
                                item.entryName   = name;
                                item.advice      = sr.advice;
                                item.necessityScore = sr.score;
                                item.riskReason  = sr.reason;
                                item.description = QString("%1 · 计划任务%2")
                                    .arg(name, state == TASK_STATE_DISABLED ? "【已禁用】" : "");
                                out.push_back(item);
                            }
                            t->Release();
                        }
                        tasks->Release();

                        // 递归子文件夹
                        ITaskFolderCollection* sub = nullptr;
                        if (SUCCEEDED(folder->GetFolders(0, &sub)) && sub) {
                            LONG sn = 0;
                            sub->get_Count(&sn);
                            for (LONG i = 1; i <= sn; ++i) {
                                ITaskFolder* f = nullptr;
                                if (SUCCEEDED(sub->get_Item(_variant_t(i), &f)) && f) {
                                    walk(f);
                                    f->Release();
                                }
                            }
                            sub->Release();
                        }
                    };
                    walk(rootFolder);
                    rootFolder->Release();
                }
            }
            svc->Release();
        }
    }

    // 4) 系统服务：枚举自动启动（Start=2）的 Win32 服务（驱动不计）
    if (isEnabled(SubCategory::StartupService)) {
        const QString svcRoot = "HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Services";
        QSettings root(svcRoot, QSettings::NativeFormat);
        const QStringList services = root.childGroups();
        for (const QString& svc : services) {
            QSettings s(svcRoot + "\\" + svc, QSettings::NativeFormat);
            const int start  = s.value("Start", 3).toInt();
            const int type   = s.value("Type", 0).toInt();
            const bool win32 = (type & 0x30) != 0;   // SERVICE_WIN32_OWN/SHARE_PROCESS
            if (start != 2 || !win32) continue;

            const QString rawImage = s.value("ImagePath").toString();
            const QString exe = extractExe(expandEnv(rawImage));
            const advice::ScoreResult sr = scoreStartup(svc, exe, "service");

            ResultItem item;
            item.category    = Category::StartupEntry;
            item.subCategory = SubCategory::StartupService;
            item.path        = exe;
            item.drive       = fsutil::driveOf(exe);
            item.source      = svcRoot + "\\" + svc;  // 服务注册表键，禁用用
            item.entryName   = svc;
            item.advice      = sr.advice;
            item.necessityScore = sr.score;
            item.riskReason  = sr.reason;
            item.description = QString("%1 · 系统服务（自动启动）").arg(svc);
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
