#pragma once
#include <QList>
#include <QString>

namespace dc {

// 占用某文件 / 目录的进程。
struct LockProcess {
    QString  name;
    quint64  pid = 0;
};

// 用 Restart Manager 定位占用指定路径的进程（只读，不结束进程）。
// 路径为空或无结果时返回空列表。
QList<LockProcess> whoLocks(const QString& path);

} // namespace dc
