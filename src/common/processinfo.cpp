#include "processinfo.h"
#include "processadvice.h"

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#endif

namespace dc {

#ifdef _WIN32
namespace {

QString companyNameOf(const QString& imagePath)
{
    if (imagePath.isEmpty()) return {};
    const DWORD size = GetFileVersionInfoSizeW(
        reinterpret_cast<LPCWSTR>(imagePath.utf16()), nullptr);
    if (size == 0) return {};
    QByteArray buf(static_cast<int>(size), 0);
    if (!GetFileVersionInfoW(reinterpret_cast<LPCWSTR>(imagePath.utf16()),
                             0, size, buf.data())) {
        return {};
    }
    void* trans = nullptr;
    UINT transLen = 0;
    if (!VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation",
                        &trans, &transLen) || transLen < 4) {
        return {};
    }
    const auto* lang = static_cast<const WORD*>(trans);
    const QString subKey = QString("\\StringFileInfo\\%1%2\\CompanyName")
        .arg(lang[0], 4, 16, QLatin1Char('0'))
        .arg(lang[1], 4, 16, QLatin1Char('0'));
    void* val = nullptr;
    UINT valLen = 0;
    if (!VerQueryValueW(buf.data(),
                        reinterpret_cast<LPCWSTR>(subKey.utf16()), &val, &valLen)) {
        return {};
    }
    return QString::fromWCharArray(static_cast<const WCHAR*>(val));
}

} // namespace
#endif

QList<ProcInfo> listProcesses()
{
    QList<ProcInfo> out;
#ifdef _WIN32
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return out;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (!Process32FirstW(snap, &pe)) { CloseHandle(snap); return out; }

    do {
        ProcInfo info;
        info.pid       = pe.th32ProcessID;
        info.parentPid = pe.th32ParentProcessID;
        info.name      = QString::fromWCharArray(pe.szExeFile);

        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        if (h) {
            WCHAR buf[MAX_PATH];
            DWORD len = MAX_PATH;
            if (QueryFullProcessImageNameW(h, 0, buf, &len)) {
                info.path = QString::fromWCharArray(buf);
            }
            BOOL wow64 = FALSE;
            IsWow64Process(h, &wow64);
            info.is32Bit = wow64;

            PROCESS_MEMORY_COUNTERS_EX pmc;
            if (GetProcessMemoryInfo(h, reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&pmc), sizeof(pmc))) {
                info.memBytes = static_cast<qint64>(pmc.WorkingSetSize);
                if (info.memBytes <= 0) info.memBytes = static_cast<qint64>(pmc.PeakWorkingSetSize);
            }
            CloseHandle(h);
        }

        info.company = companyNameOf(info.path);
        info.unsignedBuild = info.company.isEmpty();

        advice::ScoreInput si;
        si.exeName = info.name;
        si.imagePath = info.path;
        si.companyName = info.company;
        si.sourceType = "running";
        si.workingSetBytes = info.memBytes;
        si.signedKnown = !info.company.isEmpty();
        const advice::ScoreResult sr = advice::scoreNecessity(si);
        info.advice = sr.advice;
        info.score  = sr.score;
        info.reason = sr.reason;

        out.push_back(info);
    } while (Process32NextW(snap, &pe));

    CloseHandle(snap);
#endif
    return out;
}

QList<ProcModule> listProcessModules(quint64 pid)
{
    QList<ProcModule> out;
#ifdef _WIN32
    HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, static_cast<DWORD>(pid));
    if (!h) return out;

    HMODULE mods[1024];
    DWORD needed = 0;
    if (EnumProcessModules(h, mods, sizeof(mods), &needed)) {
        const int count = static_cast<int>(needed / sizeof(HMODULE));
        for (int i = 0; i < count && i < 1024; ++i) {
            ProcModule m;
            WCHAR name[MAX_PATH];
            if (GetModuleBaseNameW(h, mods[i], name, MAX_PATH)) {
                m.name = QString::fromWCharArray(name);
            }
            MODULEINFO mi;
            if (GetModuleInformation(h, mods[i], &mi, sizeof(mi))) {
                m.base = reinterpret_cast<quint64>(mi.lpBaseOfDll);
                m.sizeBytes = static_cast<qint64>(mi.SizeOfImage);
            }
            out.push_back(m);
        }
    }
    CloseHandle(h);
#endif
    return out;
}

QList<ProcThread> listProcessThreads(quint64 pid)
{
    QList<ProcThread> out;
#ifdef _WIN32
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snap == INVALID_HANDLE_VALUE) return out;

    THREADENTRY32 te;
    te.dwSize = sizeof(te);
    if (Thread32First(snap, &te)) {
        do {
            if (te.th32OwnerProcessID == static_cast<DWORD>(pid)) {
                ProcThread t;
                t.tid = te.th32ThreadID;
                t.state = "运行";
                out.push_back(t);
            }
        } while (Thread32Next(snap, &te));
    }
    CloseHandle(snap);
#endif
    return out;
}

} // namespace dc
