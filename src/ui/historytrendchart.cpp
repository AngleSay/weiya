#include "historytrendchart.h"
#include "theme.h"

#include <QPainter>
#include <QPainterPath>

namespace dc {

HistoryTrendChart::HistoryTrendChart(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(120);
}

void HistoryTrendChart::setPoints(const QList<TrendPoint>& points)
{
    points_ = points;
    update();
}

void HistoryTrendChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRect r = rect().adjusted(4, 8, -4, -8);
    if (r.isEmpty()) return;
    const bool light = ThemeConfig::load().isLight();

    // 背景网格
    p.setPen(QPen(light ? QColor(15, 35, 55, 18) : QColor(255, 255, 255, 18), 1));
    for (int i = 1; i <= 3; ++i) {
        const int y = r.top() + r.height() * i / 4;
        p.drawLine(r.left(), y, r.right(), y);
    }

    const int n = points_.size();
    if (n < 2) {
        p.setPen(light ? QColor("#5A6B7B") : QColor(126, 144, 162));
        p.drawText(r, Qt::AlignCenter, QStringLiteral("暂无可绘制的趋势数据"));
        return;
    }

    qint64 maxV = 1;
    for (const auto& pt : points_) maxV = qMax(maxV, pt.freedBytes);

    auto xAt = [&](int i) { return r.left() + r.width() * i / qMax(1, n - 1); };
    auto yAt = [&](qint64 v) {
        const double ratio = static_cast<double>(v) / static_cast<double>(maxV);
        return r.bottom() - r.height() * qBound(0.0, ratio, 1.0);
    };

    const QColor line(64, 200, 130);
    const QColor fill(64, 200, 130, 60);

    QPainterPath path;
    for (int i = 0; i < n; ++i) {
        const qreal x = xAt(i);
        const qreal y = yAt(points_[i].freedBytes);
        if (i == 0) path.moveTo(x, y);
        else path.lineTo(x, y);
    }

    QPainterPath area = path;
    area.lineTo(xAt(n - 1), r.bottom());
    area.lineTo(xAt(0), r.bottom());
    area.closeSubpath();
    QLinearGradient grad(r.left(), r.top(), r.left(), r.bottom());
    grad.setColorAt(0, fill);
    grad.setColorAt(1, QColor(fill.red(), fill.green(), fill.blue(), 0));
    p.fillPath(area, grad);

    p.setPen(QPen(line, 1.8));
    p.drawPath(path);

    // 数据点
    p.setBrush(line);
    p.setPen(Qt::NoPen);
    for (int i = 0; i < n; ++i) {
        p.drawEllipse(QPointF(xAt(i), yAt(points_[i].freedBytes)), 2.6, 2.6);
    }

    // 首尾时间标签
    p.setPen(light ? QColor("#5A6B7B") : QColor(126, 144, 162));
    p.setFont(font());
    const QString first = points_.first().time.toString("MM-dd HH:mm");
    const QString last  = points_.last().time.toString("MM-dd HH:mm");
    p.drawText(r.left(), r.bottom() + 2, first);
    p.drawText(r.right() - p.fontMetrics().horizontalAdvance(last), r.bottom() + 2, last);
}

} // namespace dc
