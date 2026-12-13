#include "piechartwidget.h"
#include "filesystemutil.h"

#include <QPainter>
#include <QPaintEvent>
#include <algorithm>

namespace dc {

PieChartWidget::PieChartWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumWidth(300);
    setAttribute(Qt::WA_TranslucentBackground, true);
}

void PieChartWidget::setSlices(const QList<PieSlice>& slices, qint64 totalSize)
{
    slices_ = slices;
    total_ = totalSize;
    update();
}

void PieChartWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRect r = rect().adjusted(8, 8, -8, -8);

    const bool hasZero = std::any_of(slices_.begin(), slices_.end(),
        [](const PieSlice& s) { return s.sizeBytes == 0; });

    if (slices_.isEmpty() || (total_ <= 0 && !hasZero)) {
        painter.setPen(QColor("#9E9E9E"));
        QFont f = painter.font();
        f.setPointSize(11);
        painter.setFont(f);
        painter.drawText(r, Qt::AlignCenter, "扫描后在此显示各类占用分布");
        return;
    }

    QList<PieSlice> active, zero;
    for (const auto& s : slices_) (s.sizeBytes > 0 ? active : zero).push_back(s);

    // ---- 布局：环形饼图居中于卡片上部，图例纵向排列于饼图下方 ----
    const int pieDiameter = qBound(120,
        qMin(r.width() - 24, static_cast<int>(r.height() * 0.52)), 210);
    const QRect pieRect(r.center().x() - pieDiameter / 2, r.top() + 6,
                        pieDiameter, pieDiameter);

    // ---- 扇区（仅画有占用项） ----
    const qreal deg16 = 16.0;
    qreal startAngle = 90.0 * deg16;
    for (const PieSlice& s : active) {
        qreal sweep = 360.0 * deg16 * s.sizeBytes / total_;
        painter.setBrush(s.color);
        painter.setPen(Qt::white);
        painter.drawPie(pieRect, startAngle - sweep, sweep);
        startAngle -= sweep;
    }

    // ---- 环形内圈留白 ----
    const QPointF center = pieRect.center();
    const qreal innerRadius = pieRect.width() * 0.28;
    painter.setBrush(QColor("#FFFFFF"));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(center, innerRadius, innerRadius);

    painter.setPen(QColor("#333333"));
    QFont big = painter.font();
    big.setPointSize(12);
    big.setBold(true);
    painter.setFont(big);
    painter.drawText(QRectF(center.x() - innerRadius, center.y() - 16,
                            innerRadius * 2, 20), Qt::AlignCenter,
                     fsutil::formatSize(total_));
    QFont small = painter.font();
    small.setPointSize(8);
    small.setBold(false);
    painter.setFont(small);
    painter.setPen(QColor("#888888"));
    painter.drawText(QRectF(center.x() - innerRadius, center.y() + 4,
                            innerRadius * 2, 16), Qt::AlignCenter,
                     "可清理总量");

    // ---- 图例：饼图下方纵向排列，左对齐 ----
    const int legendX = r.left() + 16;
    const int legendW = r.width() - 32;
    const int rowH = 22;
    int legendY = pieRect.bottom() + 14;

    auto drawRow = [&](const PieSlice& s, bool isZero) {
        painter.setBrush(isZero ? QColor("#BDBDBD") : s.color);
        painter.setPen(Qt::NoPen);
        painter.drawRect(legendX, legendY + 5, 12, 12);

        QString text;
        if (isZero) {
            text = QString("%1  0 B（%2 项）").arg(s.label).arg(s.count);
        } else {
            const qreal pct = total_ > 0 ? 100.0 * s.sizeBytes / total_ : 0.0;
            text = QString("%1  %2（%3%）")
                .arg(s.label)
                .arg(fsutil::formatSize(s.sizeBytes))
                .arg(pct, 0, 'f', 1);
        }

        painter.setPen(QColor("#333333"));
        QFont f = painter.font();
        f.setPointSize(10);
        painter.setFont(f);
        painter.drawText(QRect(legendX + 20, legendY, legendW - 24, rowH),
                         Qt::AlignVCenter | Qt::AlignLeft, text);
        legendY += rowH;
    };

    for (const PieSlice& s : active) drawRow(s, false);

    if (!zero.isEmpty()) {
        painter.setPen(QColor("#999999"));
        QFont f = painter.font();
        f.setPointSize(9);
        f.setBold(true);
        painter.setFont(f);
        painter.drawText(QRect(legendX, legendY, legendW - 24, rowH),
                         Qt::AlignVCenter, "无占用（0 B）");
        legendY += rowH;
        for (const PieSlice& s : zero) drawRow(s, true);
    }
}

} // namespace dc
