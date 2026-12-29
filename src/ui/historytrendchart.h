#pragma once
#include <QList>
#include <QWidget>
#include <QDateTime>

namespace dc {

// 清理历史趋势：按时间顺序展示每次释放空间（字节）的单曲线 + 面积填充。
// 数据由旧到新传入，横轴自左向右；纵轴按序列最大值归一化。
struct TrendPoint {
    QDateTime time;
    qint64    freedBytes = 0;
};

class HistoryTrendChart : public QWidget {
    Q_OBJECT
public:
    explicit HistoryTrendChart(QWidget* parent = nullptr);

    void setPoints(const QList<TrendPoint>& points);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<TrendPoint> points_;
};

} // namespace dc
