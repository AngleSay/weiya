#include "treemapwidget.h"

#include <QPainter>
#include <QMouseEvent>
#include <QtMath>

namespace dc {

TreemapWidget::TreemapWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(260);
    setMouseTracking(true);
}

void TreemapWidget::setSlices(const QList<PieSlice>& slices)
{
    slices_ = slices;
    rects_.clear();

    QRectF area = rectadjusted();
    if (area.isEmpty() || slices_.isEmpty()) { update(); return; }

    // 按体量降序后做递归二分 treemap：竖切/横切依剩余区域宽高，面积精确。
    QList<int> order;
    for (int i = 0; i < slices_.size(); ++i) order << i;
    std::sort(order.begin(), order.end(), [&](int a, int b) {
        return slices_[a].sizeBytes > slices_[b].sizeBytes;
    });

    auto layout = [&](auto&& self, const QList<int>& items, const QRectF& r) -> void {
        if (items.isEmpty()) return;
        if (items.size() == 1) {
            rects_ << Rect{r, items.first()};
            return;
        }
        qint64 total = 0;
        for (int i : items) total += slices_[i].sizeBytes;
        if (total <= 0) total = 1;

        qint64 acc = 0;
        int cut = 1;
        for (int i = 0; i < items.size() - 1; ++i) {
            acc += slices_[items[i]].sizeBytes;
            if (acc >= total / 2) { cut = i + 1; break; }
        }
        QList<int> left = items.mid(0, cut);
        QList<int> right = items.mid(cut);
        qint64 lSum = 0;
        for (int i : left) lSum += slices_[i].sizeBytes;
        const double ratio = static_cast<double>(lSum) / total;

        if (r.width() >= r.height()) {
            const qreal w = r.width() * ratio;
            self(self, left,  QRectF(r.left(), r.top(), w, r.height()));
            self(self, right, QRectF(r.left() + w, r.top(), r.width() - w, r.height()));
        } else {
            const qreal h = r.height() * ratio;
            self(self, left,  QRectF(r.left(), r.top(), r.width(), h));
            self(self, right, QRectF(r.left(), r.top() + h, r.width(), r.height() - h));
        }
    };
    layout(layout, order, area);
    update();
}

QRectF TreemapWidget::rectadjusted() const
{
    return QRectF(4, 4, width() - 8, height() - 8);
}

void TreemapWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QColor border(20, 24, 28, 180);

    for (const Rect& r : rects_) {
        const PieSlice& s = slices_[r.sliceIndex];
        p.fillRect(r.bounds, QColor(s.color.red(), s.color.green(), s.color.blue(), 210));
        p.setPen(QPen(border, 1));
        p.drawRect(r.bounds);

        if (r.bounds.width() > 60 && r.bounds.height() > 34) {
            p.setPen(QColor(255, 255, 255, 235));
            const QRectF textRect = r.bounds.adjusted(6, 6, -6, -6);
            p.drawText(textRect, Qt::AlignTop | Qt::AlignLeft, s.label);
            p.setPen(QColor(255, 255, 255, 180));
            const QString size = s.sizeBytes >= 0
                ? QString::number(s.sizeBytes / (1024.0 * 1024.0), 'f', 1) + " MB" : QString();
            p.drawText(textRect, Qt::AlignBottom | Qt::AlignLeft, size);
        }
    }
}

void TreemapWidget::mousePressEvent(QMouseEvent* ev)
{
    const QPointF pos = ev->position();
    for (int i = 0; i < rects_.size(); ++i) {
        if (rects_[i].bounds.contains(pos)) {
            emit clicked(rects_[i].sliceIndex);
            return;
        }
    }
}

} // namespace dc
