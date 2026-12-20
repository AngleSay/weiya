#pragma once
#include <QList>
#include <QWidget>
#include "treasure/nettraffic.h"

namespace dc {

// 近 60 秒上传 / 下载速率双系列趋势曲线（自绘）。
class TrafficChart : public QWidget {
    Q_OBJECT
public:
    explicit TrafficChart(QWidget* parent = nullptr);

    void setSamples(const QList<treasure::TrafficSample>& samples);
    // 单条曲线模式（上传或下载），用于流量监控卡内的小曲线
    void setSingleSeries(bool tx);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<treasure::TrafficSample> samples_;
    qint64 max_ = 1;
    bool singleTx_ = false;
    bool singleMode_ = false;
};

} // namespace dc
