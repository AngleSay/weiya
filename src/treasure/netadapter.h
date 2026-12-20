#pragma once
#include <QList>
#include <QString>
#include <QStringList>

namespace dc::treasure {

// 单条单播地址（IPv4 或 IPv6）
struct IpAddress {
    QString address;       // 地址文本
    QString prefix;        // IPv4：子网掩码；IPv6：前缀长度（如 /64）
    int prefixLength = 0;  // 前缀位数
};

// 一块网卡（物理 / 虚拟）的快照信息
struct AdapterInfo {
    QString guid;          // 网卡 GUID（netsh / WMI 操作句柄）
    QString name;          // 友好名（如「有线连接」）
    QString description;   // 设备描述（如 Realtek ...）
    QString mac;
    bool    up = false;          // OperStatus == Up
    QString linkSpeed;           // 链路速率文本（2.5 Gbps / 100 Mbps …）
    qint64  bytesSent = 0;       // 累计发送字节（IP Helper 计数器）
    qint64  bytesRecv = 0;       // 累计接收字节
    bool    dhcp4 = false;       // IPv4 是否由 DHCP 下发
    QList<IpAddress> v4;
    QList<IpAddress> v6;
    QString gateway4;
    QString gateway6;
    QStringList dns4;
    QStringList dns6;
};

// 通过 IP Helper 枚举全部网卡（含物理 / 虚拟 / 回环外的活动与禁用）。
// 失败时返回空列表，错误信息经 err 带出。
QList<AdapterInfo> enumerateAdapters(QString* err = nullptr);

// 前缀长度（IPv4）转子网掩码文本，如 24 -> 255.255.255.0
QString prefixLengthToMask(int prefix);

// 速率文本格式化（LinkSpeed 单位 100ns）
QString formatLinkSpeed(quint64 speed100ns);

// 字节数格式化为速率/总量文本（B/s、KB/s、MB …）
QString formatRate(qint64 bytesPerSec);
QString formatBytes(qint64 bytes);

} // namespace dc::treasure
