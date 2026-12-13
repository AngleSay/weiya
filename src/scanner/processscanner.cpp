#include "processscanner.h"
#include "processadvice.h"

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#endif

namespace dc {

void ProcessScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) {
        if (cb) cb(100);
        return;
    }

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (!Process32FirstW(snap, &pe)) {
        CloseHandle(snap);
        if (cb) cb(100);
        return;
    }

    do {
        const QString name = QString::fromWCharArray(pe.szExeFile);
        QString imagePath;
        qint64 mem = 0;

        // 受限信息查询权限更易打开受保护 / 服务进程，避免句柄直接为空。
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        if (h) {
            WCHAR buf[MAX_PATH];
            DWORD len = MAX_PATH;
            if (QueryFullProcessImageNameW(h, 0, buf, &len)) {
                imagePath = QString::fromWCharArray(buf);
            }
            PROCESS_MEMORY_COUNTERS_EX pmc;
            if (GetProcessMemoryInfo(h, reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&pmc), sizeof(pmc))) {
                mem = static_cast<qint64>(pmc.WorkingSetSize);
                if (mem <= 0) mem = static_cast<qint64>(pmc.PeakWorkingSetSize);
                if (mem <= 0) mem = static_cast<qint64>(pmc.PrivateUsage);
            }
            CloseHandle(h);
        }

        const Advice adv = advice::classify(name, imagePath);
        ResultItem item;
        item.category    = Category::RunningProcess;
        item.subCategory = (adv == Advice::Keep) ? SubCategory::ProcSystem
                          : (adv == Advice::Disable) ? SubCategory::ProcAgent
                          : SubCategory::ProcUser;
        if (!isEnabled(item.subCategory)) continue;
        item.pid         = pe.th32ProcessID;
        item.path        = imagePath;
        item.sizeBytes   = mem;
        item.source      = "运行中";
        item.advice      = adv;
        // 说明列只保留进程名；建议级别由“建议”列展示，避免重复。
        item.description = mem <= 0 ? QString("%1（内存信息受限）").arg(name) : name;
        out.push_back(item);
    } while (Process32NextW(snap, &pe));

    CloseHandle(snap);
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
