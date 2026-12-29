#pragma once
#include <QColor>
#include <QList>
#include <QWidget>

namespace dc {

// 单序列迷你趋势曲线（自绘），供首页 CPU / 内存 / 磁盘 / 网络状态卡使用。
// 数值归一化：fixedMax > 0 时按该上限归一化，否则取序列最大值。
class MetricMiniChart : public QWidget {
    Q_OBJECT
public:
    explicit MetricMiniChart(QWidget* parent = nullptr);

    void setColor(const QColor& line, const QColor& fill);
    void setSamples(const QList<qreal>& values, qreal fixedMax = 0.0);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<qreal> samples_;
    QColor lineColor_  = QColor(90, 160, 255);
    QColor fillColor_  = QColor(90, 160, 255, 70);
    qreal  fixedMax_   = 0.0;
};

} // namespace dc
