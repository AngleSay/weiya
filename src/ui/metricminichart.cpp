#include "metricminichart.h"
#include "theme.h"

#include <QPainter>
#include <QPainterPath>

namespace dc {

MetricMiniChart::MetricMiniChart(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(40);
}

void MetricMiniChart::setColor(const QColor& line, const QColor& fill)
{
    lineColor_ = line;
    fillColor_ = fill;
    update();
}

void MetricMiniChart::setSamples(const QList<qreal>& values, qreal fixedMax)
{
    samples_ = values;
    fixedMax_ = fixedMax;
    update();
}

void MetricMiniChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRect r = rect().adjusted(2, 4, -2, -4);
    if (r.isEmpty()) return;
    const bool light = ThemeConfig::load().isLight();

    for (int i = 1; i <= 2; ++i) {
        const int y = r.top() + r.height() * i / 3;
        p.setPen(QPen(light ? QColor(15, 35, 55, 16) : QColor(255, 255, 255, 16), 1));
        p.drawLine(r.left(), y, r.right(), y);
    }

    const int n = samples_.size();
    if (n < 2) return;

    qreal max = fixedMax_ > 0 ? fixedMax_ : 1.0;
    if (fixedMax_ <= 0) {
        for (qreal v : samples_) max = qMax(max, v);
    }

    auto xAt = [&](int i) { return r.left() + r.width() * i / qMax(1, n - 1); };
    auto yAt = [&](qreal v) {
        const qreal ratio = qBound(0.0, v / max, 1.0);
        return r.bottom() - r.height() * ratio;
    };

    QPainterPath path;
    for (int i = 0; i < n; ++i) {
        const qreal x = xAt(i);
        const qreal y = yAt(samples_[i]);
        if (i == 0) path.moveTo(x, y);
        else path.lineTo(x, y);
    }

    QPainterPath area = path;
    area.lineTo(xAt(n - 1), r.bottom());
    area.lineTo(xAt(0), r.bottom());
    area.closeSubpath();
    QLinearGradient grad(r.left(), r.top(), r.left(), r.bottom());
    grad.setColorAt(0, fillColor_);
    grad.setColorAt(1, QColor(fillColor_.red(), fillColor_.green(), fillColor_.blue(), 0));
    p.fillPath(area, grad);
    p.setPen(QPen(lineColor_, 1.6));
    p.drawPath(path);
}

} // namespace dc
