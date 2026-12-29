#pragma once
#include <QList>
#include <QString>

namespace dc {

// 一条本地网络连接条目。
struct NetConn {
    QString  protocol;      // TCP / UDP
    QString  localAddr;
    QString  remoteAddr;
    QString  state;        // TCP 状态（UDP 为空）
    quint64  pid = 0;
    QString  processName;
};

// 枚举本地 TCP / UDP 连接并关联占用进程名（只读）。
QList<NetConn> listConnections();

} // namespace dc
