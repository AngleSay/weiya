#pragma once
#include <QStringList>
#include <QList>
#include <functional>
#include "resultitem.h"

namespace dc {

struct CleanReport {
    int       success = 0;
    int       failed  = 0;
    qint64    freedBytes = 0;
    QStringList failedPaths;
    QStringList failedReasons; // 与 failedPaths 一一对应的归因文案
};

// 清理进度回调：已处理条数 / 总数 / 当前处理路径（空串表示收尾）。
using CleanProgressCb = std::function<void(int done, int total, const QString& current)>;

// 执行清理：删除勾选的文件 / 目录；结束进程；禁用启动项。
class Cleaner {
public:
    CleanReport clean(const QList<ResultItem>& items, CleanProgressCb cb = nullptr);

    // 结束指定 PID 进程；成功返回 true（Windows 专属）
    bool killProcess(quint64 pid);

    // 结束指定 PID 及其整棵子进程树（先结束子孙再结束本体）；
    // 非 Windows 平台退化为单进程结束
    bool killProcessTree(quint64 pid);

    // 禁用勾选的启动项：注册表项移除值，启动文件夹项移入备份目录
    CleanReport disableStartups(const QList<ResultItem>& items);
};

} // namespace dc
