#pragma once
#include <QList>
#include <QPoint>
#include <QWidget>
#include "resultmodel.h"

namespace dc {

// 矩形树图（treemap）：按体量把各切片布局为嵌套矩形块，面积正比于占用。
// 数据结构与饼图共用 PieSlice；点击块发射 clicked 信号，携带切片下标。
class TreemapWidget : public QWidget {
    Q_OBJECT
public:
    explicit TreemapWidget(QWidget* parent = nullptr);

    void setSlices(const QList<PieSlice>& slices);

signals:
    void clicked(int index);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    struct Rect { QRectF bounds; int sliceIndex; };
    QRectF rectadjusted() const;
    QList<PieSlice> slices_;
    QList<Rect>     rects_;
};

} // namespace dc
