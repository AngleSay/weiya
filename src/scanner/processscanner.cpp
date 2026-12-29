#include "processscanner.h"
#include "processadvice.h"

#include <QMap>
#include <QStringList>

#ifdef _WIN32
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#endif

namespace dc {

#ifdef _WIN32
namespace {

// 读取文件版本信息中的公司名称（CompanyName），取不到返回空串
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

void ProcessScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    // 单次进程快照枚举；进度按已处理条目数估算，避免再开一次统计快照。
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

    // 先收集原始进程快照
    QList<ResultItem> raw;
    int done = 0;
    do {
        const QString name = QString::fromWCharArray(pe.szExeFile);
        QString imagePath;
        qint64 mem = 0;

        // 受限信息查询权限更易打开受保护 / 服务进程，避免句柄直接为空。
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pe.th32ProcessID);
        BOOL wow64 = FALSE;
        if (h) {
            WCHAR buf[MAX_PATH];
            DWORD len = MAX_PATH;
            if (QueryFullProcessImageNameW(h, 0, buf, &len)) {
                imagePath = QString::fromWCharArray(buf);
            }
            IsWow64Process(h, &wow64);
            PROCESS_MEMORY_COUNTERS_EX pmc;
            if (GetProcessMemoryInfo(h, reinterpret_cast<PPROCESS_MEMORY_COUNTERS>(&pmc), sizeof(pmc))) {
                mem = static_cast<qint64>(pmc.WorkingSetSize);
                if (mem <= 0) mem = static_cast<qint64>(pmc.PeakWorkingSetSize);
                if (mem <= 0) mem = static_cast<qint64>(pmc.PrivateUsage);
            }
            CloseHandle(h);
        }

        const QString company = companyNameOf(imagePath);
        advice::ScoreInput si;
        si.exeName = name;
        si.imagePath = imagePath;
        si.companyName = company;
        si.sourceType = "running";
        si.workingSetBytes = mem;
        si.signedKnown = !company.isEmpty();
        const advice::ScoreResult sr = advice::scoreNecessity(si);
        const Advice adv = sr.advice;
        ResultItem item;
        item.category    = Category::RunningProcess;
        item.subCategory = (adv == Advice::Keep) ? SubCategory::ProcSystem
                          : (adv == Advice::Disable) ? SubCategory::ProcAgent
                          : SubCategory::ProcUser;
        if (!isEnabled(item.subCategory)) continue;
        item.pid         = pe.th32ProcessID;
        item.parentPid   = pe.th32ParentProcessID;
        item.is32Bit     = wow64;
        item.unsignedBuild = company.isEmpty();
        item.path        = imagePath;
        item.sizeBytes   = mem;
        item.source      = "运行中";
        item.advice      = adv;
        item.necessityScore = sr.score;
        item.riskReason  = sr.reason;
        item.entryName   = name;
        item.publisher   = company;
        // 说明列只保留进程名；建议级别由“建议”列展示，避免重复。
        item.description = mem <= 0 ? QString("%1（内存信息受限）").arg(name) : name;
        item.allPids     = QStringList{ QString::number(pe.th32ProcessID) };
        raw.push_back(item);
        ++done;
        if (cb) cb(qBound(0, done, 99));
    } while (Process32NextW(snap, &pe));

    CloseHandle(snap);

    // 按镜像名（小写）聚合同名多实例：汇总内存、记录实例数与全部 PID。
    QMap<QString, ResultItem> agg;
    QMap<QString, int> counts;
    for (const ResultItem& it : raw) {
        const QString key = it.entryName.toLower();
        if (!agg.contains(key)) {
            agg[key] = it;
            counts[key] = 1;
        } else {
            ResultItem& a = agg[key];
            a.sizeBytes += it.sizeBytes;
            a.allPids   << QString::number(it.pid);
            a.is32Bit    = a.is32Bit || it.is32Bit;
            a.unsignedBuild = a.unsignedBuild && it.unsignedBuild;
            ++counts[key];
            // 首实例路径可能因权限受限取不到，用组内首个有效路径回填。
            if (a.path.isEmpty() && !it.path.isEmpty()) a.path = it.path;
            // 建议级别取组内最严格：任一实例受保护则整组受保护。
            if (it.advice == Advice::Keep) a.advice = Advice::Keep;
        }
    }

    for (auto it = agg.begin(); it != agg.end(); ++it) {
        ResultItem& a = it.value();
        const int n = counts[it.key()];
        const QString baseName = a.entryName;
        a.description = n > 1 ? QString("%1（%2 个实例）").arg(baseName).arg(n) : baseName;
        a.source = QString("%1 个实例").arg(n);
        out.push_back(a);
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
