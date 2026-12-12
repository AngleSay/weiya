#pragma once
#include <QStringList>
#include <QList>
#include "resultitem.h"

namespace dc {

struct CleanReport {
    int       success = 0;
    int       failed  = 0;
    qint64    freedBytes = 0;
    QStringList failedPaths;
};

// 执行清理：删除勾选的文件 / 目录；结束进程；禁用启动项。
class Cleaner {
public:
    CleanReport clean(const QList<ResultItem>& items);

    // 结束指定 PID 进程；成功返回 true（Windows 专属）
    bool killProcess(quint64 pid);

    // 禁用勾选的启动项：注册表项移除值，启动文件夹项移入备份目录
    CleanReport disableStartups(const QList<ResultItem>& items);
};

} // namespace dc
