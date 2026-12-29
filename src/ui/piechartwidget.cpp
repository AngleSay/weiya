#include "piechartwidget.h"
#include "filesystemutil.h"
#include "theme.h"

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

void PieChartWidget::setAccentColor(const QColor& color)
{
    accent_ = color;
    update();
}

void PieChartWidget::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    const QRect r = rect().adjusted(8, 8, -8, -8);
    const bool light = ThemeConfig::load().isLight();
    const QColor ringColor  = light ? QColor("#FFFFFF") : QColor("#171F29");
    const QColor textColor  = light ? QColor("#1B242E") : QColor("#F2F6FA");
    const QColor subColor   = light ? QColor("#5A6B7B") : QColor("#A6B6C4");

    const bool hasZero = std::any_of(slices_.begin(), slices_.end(),
        [](const PieSlice& s) { return s.sizeBytes == 0; });

    if (slices_.isEmpty() || (total_ <= 0 && !hasZero)) {
        // 双层空态：主标题 + 引导说明
        painter.setPen(light ? QColor("#5A6B7B") : QColor("#9AA9B8"));
        QFont title = painter.font();
        title.setPointSize(13);
        title.setBold(true);
        painter.setFont(title);
        painter.drawText(QRectF(r).translated(0, -12), Qt::AlignCenter, "暂无数据");
        painter.setPen(light ? QColor("#72869A") : QColor("#B7C3CE"));
        QFont hint = painter.font();
        hint.setPointSize(9);
        hint.setBold(false);
        painter.setFont(hint);
        painter.drawText(QRectF(r).translated(0, 12), Qt::AlignCenter,
                         "完成扫描后在此展示占用分布");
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
    painter.setBrush(ringColor);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(center, innerRadius, innerRadius);

    painter.setPen(accent_);
    QFont big = painter.font();
    big.setPointSize(20);
    big.setBold(true);
    painter.setFont(big);
    painter.drawText(QRectF(center.x() - innerRadius, center.y() - 26,
                            innerRadius * 2, 28), Qt::AlignCenter,
                     fsutil::formatSize(total_));
    QFont small = painter.font();
    small.setPointSize(9);
    small.setBold(false);
    painter.setFont(small);
    painter.setPen(subColor);
    painter.drawText(QRectF(center.x() - innerRadius, center.y() + 4,
                            innerRadius * 2, 16), Qt::AlignCenter,
                     "可清理总量");

    // ---- 图例：饼图下方纵向排列，左对齐 ----
    const int legendX = r.left() + 16;
    const int legendW = r.width() - 32;
    const int rowH = 24;
    int legendY = pieRect.bottom() + 16;

    auto drawRow = [&](const PieSlice& s, bool isZero) {
        painter.setBrush(isZero ? QColor("#BDBDBD") : s.color);
        painter.setPen(Qt::NoPen);
        painter.drawRoundedRect(legendX, legendY + 6, 12, 12, 3, 3);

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

        painter.setPen(textColor);
        QFont f = painter.font();
        f.setPointSize(10);
        painter.setFont(f);
        painter.drawText(QRect(legendX + 20, legendY, legendW - 24, rowH),
                         Qt::AlignVCenter | Qt::AlignLeft, text);
        legendY += rowH;
    };

    for (const PieSlice& s : active) drawRow(s, false);

    if (!zero.isEmpty()) {
        painter.setPen(subColor);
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
