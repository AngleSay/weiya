#include "systemmetrics.h"

#ifdef _WIN32
#include <windows.h>
#include <iphlpapi.h>
#include <psapi.h>
#endif

namespace dc {

QString formatBytes(qint64 bytes)
{
    if (bytes < 0) bytes = 0;
    const double b = static_cast<double>(bytes);
    if (b < 1024)      return QString("%1 B").arg(b, 0, 'f', 0);
    if (b < 1024.0*1024)        return QString("%1 KB").arg(b/1024.0, 0, 'f', 1);
    if (b < 1024.0*1024*1024)   return QString("%1 MB").arg(b/1024.0/1024.0, 0, 'f', 1);
    return QString("%1 GB").arg(b/1024.0/1024.0/1024.0, 0, 'f', 2);
}

#ifdef _WIN32
namespace {

qint64 fileTimeToU64(const FILETIME& ft)
{
    return (static_cast<qint64>(ft.dwHighDateTime) << 32) | ft.dwLowDateTime;
}

// 汇总所有接口的入/出八进制计数（忽略回环）。
void totalNetOctets(ULONGLONG& rx, ULONGLONG& tx)
{
    rx = 0;
    tx = 0;
    ULONG tableSize = 0;
    if (GetIfTable(nullptr, &tableSize, FALSE) != ERROR_INSUFFICIENT_BUFFER) return;
    QByteArray buf(tableSize, 0);
    auto* table = reinterpret_cast<MIB_IFTABLE*>(buf.data());
    if (GetIfTable(table, &tableSize, FALSE) != NO_ERROR) return;
    const DWORD n = table->dwNumEntries;
    for (DWORD i = 0; i < n; ++i) {
        const MIB_IFROW& row = table->table[i];
        if (row.dwType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        rx += row.dwInOctets;
        tx += row.dwOutOctets;
    }
}

} // namespace
#endif

MetricsSampler::MetricsSampler() = default;

SystemMetrics MetricsSampler::sample(double intervalSec)
{
    SystemMetrics m;
#ifdef _WIN32
    // ---- CPU 占用率（两次 GetSystemTimes 差分）----
    FILETIME ftIdle, ftKernel, ftUser;
    if (GetSystemTimes(&ftIdle, &ftKernel, &ftUser)) {
        const qint64 idle  = fileTimeToU64(ftIdle);
        const qint64 kernel = fileTimeToU64(ftKernel);
        const qint64 user  = fileTimeToU64(ftUser);
        const qint64 total  = kernel + user;   // kernel 已含 idle
        if (!first_) {
            const qint64 dTotal = total - prevTotal_;
            const qint64 dIdle  = idle  - prevIdle_;
            if (dTotal > 0) {
                const double busy = 1.0 - static_cast<double>(dIdle) / static_cast<double>(dTotal);
                m.cpuPercent = qBound(0.0, busy * 100.0, 100.0);
            }
        }
        prevIdle_  = idle;
        prevTotal_ = total;
    }

    // ---- 物理内存 ----
    MEMORYSTATUSEX mem;
    mem.dwLength = sizeof(mem);
    if (GlobalMemoryStatusEx(&mem)) {
        m.memTotal = static_cast<qint64>(mem.ullTotalPhys);
        m.memUsed  = static_cast<qint64>(mem.ullTotalPhys - mem.ullAvailPhys);
    }

    // ---- 系统盘占用 ----
    WCHAR sysRoot[MAX_PATH];
    if (GetSystemDirectoryW(sysRoot, MAX_PATH) > 0) {
        // 取盘符根目录（前 3 字符，如 C:\）
        sysRoot[2] = L'\\';
        sysRoot[3] = L'\0';
        ULARGE_INTEGER freeBytes, totalBytes, totalFree;
        if (GetDiskFreeSpaceExW(sysRoot, &freeBytes, &totalBytes, &totalFree)) {
            m.diskTotal = static_cast<qint64>(totalBytes.QuadPart);
            m.diskUsed  = static_cast<qint64>(totalBytes.QuadPart - totalFree.QuadPart);
        }
    }

    // ---- 网络速率（接口计数差分）----
    ULONGLONG rx = 0, tx = 0;
    totalNetOctets(rx, tx);
    if (!first_ && intervalSec > 0.01) {
        const double sec = intervalSec;
        m.netRxBps = static_cast<qint64>((rx - prevRx_) / sec);
        m.netTxBps = static_cast<qint64>((tx - prevTx_) / sec);
        if (m.netRxBps < 0) m.netRxBps = 0;
        if (m.netTxBps < 0) m.netTxBps = 0;
    }
    prevRx_ = static_cast<qint64>(rx);
    prevTx_ = static_cast<qint64>(tx);

    first_ = false;
#else
    Q_UNUSED(intervalSec);
#endif
    return m;
}

} // namespace dc
