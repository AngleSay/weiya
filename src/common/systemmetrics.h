#pragma once
#include <QString>
#include <QList>

namespace dc {

// 一次系统实时指标采样结果。所有体量单位为字节，占用率为 0..100。
struct SystemMetrics {
    double cpuPercent   = 0.0;   // CPU 总占用率（差分计算）
    qint64 memUsed      = 0;     // 物理内存已用
    qint64 memTotal     = 0;     // 物理内存总量
    qint64 diskUsed     = 0;     // 系统盘已用
    qint64 diskTotal    = 0;     // 系统盘总量
    qint64 netRxBps     = 0;     // 网络接收速率（字节/秒）
    qint64 netTxBps     = 0;     // 网络发送速率（字节/秒）

    double memPercent()  const { return memTotal  > 0 ? 100.0 * memUsed  / memTotal  : 0.0; }
    double diskPercent() const { return diskTotal > 0 ? 100.0 * diskUsed / diskTotal : 0.0; }
};

// 周期性采样 CPU / 内存 / 磁盘 / 网络速率；内部保留上一次采样用于差分。
// 非线程安全：固定在 UI 线程定时器里调用。
class MetricsSampler {
public:
    MetricsSampler();

    // 采集一次指标；intervalSec 为距上次采样的间隔（用于网络速率差分）。
    SystemMetrics sample(double intervalSec = 2.0);

private:
    bool    first_ = true;
    qint64  prevIdle_  = 0;
    qint64  prevTotal_ = 0;
    qint64  prevRx_ = 0;
    qint64  prevTx_ = 0;
};

// 把字节数格式化为紧凑可读文案（B/KB/MB/GB）。
QString formatBytes(qint64 bytes);

} // namespace dc
