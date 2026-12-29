#pragma once
#include "resultitem.h"
#include <QList>
#include <QString>

namespace dc {

// 单个运行进程的明细（进程树视图 / 详情面板用）。
struct ProcInfo {
    quint64 pid = 0;
    quint64 parentPid = 0;
    QString  name;        // 镜像名（exe）
    QString  path;        // 镜像绝对路径
    QString  company;     // 版本信息公司名（空近似未签名）
    qint64   memBytes = 0;
    bool     is32Bit = false;
    bool     unsignedBuild = false;
    Advice   advice = Advice::Caution;
    int      score = 50;
    QString  reason;
};

// 已加载模块（DLL / exe）。
struct ProcModule {
    QString  name;
    quint64  base = 0;
    qint64   sizeBytes = 0;
};

// 线程。
struct ProcThread {
    quint64 tid = 0;
    QString state;
};

// 枚举全部运行进程明细（含系统关键进程，仅用于展示与树状组织）。
QList<ProcInfo> listProcesses();
// 枚举指定进程加载的模块（权限不足时返回空）。
QList<ProcModule> listProcessModules(quint64 pid);
// 枚举指定进程的线程。
QList<ProcThread> listProcessThreads(quint64 pid);

} // namespace dc
