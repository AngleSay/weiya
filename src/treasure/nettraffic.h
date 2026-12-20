#pragma once
#include <QList>

namespace dc::treasure {

struct TrafficSample {
    qint64 txBps = 0;
    qint64 rxBps = 0;
};

// 近 N 个采样点的速率环形缓冲（默认 60 秒），供趋势曲线绘制。
class TrafficHistory {
public:
    explicit TrafficHistory(int capacity = 60) : capacity_(capacity) {}

    void push(qint64 txBps, qint64 rxBps)
    {
        samples_.append({txBps, rxBps});
        while (samples_.size() > capacity_) samples_.removeFirst();
    }

    void reset() { samples_.clear(); }
    const QList<TrafficSample>& samples() const { return samples_; }
    int capacity() const { return capacity_; }

    qint64 maxRate() const
    {
        qint64 m = 1;
        for (const auto& s : samples_) {
            m = qMax(m, s.txBps);
            m = qMax(m, s.rxBps);
        }
        return m;
    }

private:
    int capacity_;
    QList<TrafficSample> samples_;
};

} // namespace dc::treasure
