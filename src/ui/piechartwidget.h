#pragma once
#include <QWidget>
#include "resultmodel.h"

namespace dc {

// 占用分布图：按大类 / 子类 / 盘符聚合的环形饼图 + 图例。
// 0 字节条目（如空目录）单独分组标注，不参与扇区绘制。
class PieChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit PieChartWidget(QWidget* parent = nullptr);

    void setSlices(const QList<PieSlice>& slices, qint64 totalSize);

    // 中心总量数字使用主题色（由外观设置注入）
    void setAccentColor(const QColor& color);

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    QList<PieSlice> slices_;
    qint64 total_ = 0;
    QColor accent_ = QColor("#1296DB");
};

} // namespace dc
