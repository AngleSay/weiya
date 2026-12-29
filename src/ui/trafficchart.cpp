#include "trafficchart.h"
#include "theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QtMath>

namespace dc {

TrafficChart::TrafficChart(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(56);
}

void TrafficChart::setSamples(const QList<treasure::TrafficSample>& samples)
{
    samples_ = samples;
    max_ = 1;
    for (const auto& s : samples_) {
        max_ = qMax(max_, s.txBps);
        max_ = qMax(max_, s.rxBps);
    }
    update();
}

void TrafficChart::setSingleSeries(bool tx)
{
    singleMode_ = true;
    singleTx_ = tx;
    update();
}

void TrafficChart::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    const QRect r = rect().adjusted(2, 4, -2, -4);
    if (r.isEmpty()) return;
    const bool light = ThemeConfig::load().isLight();

    // 背景网格线
    p.setPen(QPen(light ? QColor(15, 35, 55, 18) : QColor(255, 255, 255, 18), 1));
    for (int i = 1; i <= 3; ++i) {
        const int y = r.top() + r.height() * i / 4;
        p.drawLine(r.left(), y, r.right(), y);
    }

    const int n = samples_.size();
    if (n < 2) {
        p.setPen(light ? QColor("#5A6B7B") : QColor(126, 144, 162));
        p.drawText(r, Qt::AlignCenter, QStringLiteral("暂无数据"));
        return;
    }

    auto xAt = [&](int i) { return r.left() + r.width() * i / qMax(1, n - 1); };
    auto yAt = [&](qint64 v) {
        const double ratio = static_cast<double>(v) / static_cast<double>(max_);
        return r.bottom() - r.height() * qBound(0.0, ratio, 1.0);
    };

    auto drawSeries = [&](bool tx, const QColor& line, const QColor& fill) {
        QPainterPath path;
        for (int i = 0; i < n; ++i) {
            const qint64 v = tx ? samples_[i].txBps : samples_[i].rxBps;
            const qreal x = xAt(i);
            const qreal y = yAt(v);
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
        p.setPen(QPen(line, 1.6));
        p.drawPath(path);
    };

    if (singleMode_) {
        drawSeries(singleTx_, singleTx_ ? QColor(90, 160, 255) : QColor(64, 200, 130),
                   singleTx_ ? QColor(90, 160, 255, 70) : QColor(64, 200, 130, 70));
    } else {
        drawSeries(true,  QColor(90, 160, 255),  QColor(90, 160, 255, 60));
        drawSeries(false, QColor(64, 200, 130),  QColor(64, 200, 130, 60));
    }
}

} // namespace dc
