#include "progressring.h"
#include "theme.h"

#include <QTimer>
#include <QPainter>
#include <QPainterPath>
#include <QConicalGradient>
#include <QRadialGradient>
#include <QSizePolicy>
#include <QPaintEvent>
#include <QFontMetrics>
#include <QShowEvent>
#include <QHideEvent>
#include <QEvent>
#include <QtMath>

namespace dc {

ProgressRing::ProgressRing(QWidget* parent) : QWidget(parent)
{
    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &ProgressRing::advance);
    setMinimumSize(168, 168);
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
}

void ProgressRing::setValue(int value)
{
    value_ = qBound(0, value, 100);
    update();
}

void ProgressRing::setBusy(bool busy)
{
    busy_ = busy;
    restartTimerIfNeeded();
    update();
}

void ProgressRing::setCenterText(const QString& text)
{
    centerText_ = text;
    update();
}

void ProgressRing::setSubText(const QString& text)
{
    subText_ = text;
    update();
}

void ProgressRing::setIcon(const QPixmap& icon)
{
    icon_ = icon;
    update();
}

void ProgressRing::setAccentColor(const QColor& color)
{
    accent_ = color;
    update();
}

void ProgressRing::setStatus(RingStatus status)
{
    status_ = status;
    update();
}

void ProgressRing::setStatusColor(const QColor& color)
{
    statusColor_ = color;
    update();
}

void ProgressRing::setRingWidth(double width)
{
    ringWidth_ = qMax(6.0, width);
    update();
}

QSize ProgressRing::sizeHint() const
{
    return QSize(208, 208);
}

void ProgressRing::advance()
{
    phase_ = std::fmod(phase_ + 3.0, 360.0);
    update();
}

void ProgressRing::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    restartTimerIfNeeded();
}

void ProgressRing::hideEvent(QHideEvent* e)
{
    QWidget::hideEvent(e);
    // 仅在忙碌态停止动画；running_ 标记一并复位，保证切回时 showEvent 能重新启动。
    if (timer_) timer_->stop();
    running_ = false;
}

void ProgressRing::changeEvent(QEvent* e)
{
    QWidget::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange) restartTimerIfNeeded();
}

bool ProgressRing::isMinimized() const
{
    return windowState() & Qt::WindowMinimized;
}

void ProgressRing::restartTimerIfNeeded()
{
    if (!timer_) return;
    const bool want = busy_ && isVisible() && !isMinimized();
    // 显式对齐 running_：want 已满足时即便定时器此前因 hideEvent 被停、running_ 仍为
    // true，也要重启；want 不满足时无条件停止。避免切页隐藏 / 切回显示的时序下动画停转。
    if (want && !running_) {
        timer_->start(30);
        running_ = true;
    } else if (!want && running_) {
        timer_->stop();
        running_ = false;
    } else if (want && running_ && !timer_->isActive()) {
        timer_->start(30);  // 兜底：定时器被意外停掉但状态标记仍在
    }
}

void ProgressRing::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    const bool light = ThemeConfig::load().isLight();

    const QRectF r = rect();
    const qreal side = qMin(r.width(), r.height());
    const qreal m = side * 0.09;                 // 留给外圈脉动光圈的边距
    const QRectF ringRect(m, m, side - 2 * m, side - 2 * m);
    const QPointF c = ringRect.center();

    // 1) 扫描中：外圈呼吸脉动光圈；完成态：结果色静态淡光环
    if (busy_) {
        const qreal breath = 0.5 + 0.5 * qSin(qDegreesToRadians(phase_) * 2.0);
        const qreal glowR = ringRect.width() / 2.0 + 4.0 + breath * 7.0;
        QRadialGradient glow(c, glowR);
        glow.setColorAt(0.0, QColor(accent_.red(), accent_.green(), accent_.blue(), 0));
        glow.setColorAt(0.75, QColor(accent_.red(), accent_.green(), accent_.blue(), 0));
        glow.setColorAt(1.0, QColor(accent_.red(), accent_.green(), accent_.blue(),
                                     static_cast<int>(18 + 16 * breath)));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(c, glowR, glowR);
    } else if (status_ == RingStatus::Done && statusColor_.isValid()) {
        const qreal glowR = ringRect.width() / 2.0 + 5.0;
        QRadialGradient glow(c, glowR);
        glow.setColorAt(0.0, QColor(statusColor_.red(), statusColor_.green(), statusColor_.blue(), 0));
        glow.setColorAt(0.8, QColor(statusColor_.red(), statusColor_.green(), statusColor_.blue(), 0));
        glow.setColorAt(1.0, QColor(statusColor_.red(), statusColor_.green(), statusColor_.blue(), 30));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(c, glowR, glowR);
    }

    // 2) 底环：暗色半透明圆环
    QPen basePen(light ? QColor(15, 35, 55, 26) : QColor(255, 255, 255, 26));
    basePen.setWidthF(ringWidth_);
    basePen.setCapStyle(Qt::RoundCap);
    p.setPen(basePen);
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(ringRect);

    // 3) 进度弧：12 点方向起顺时针，完成态用结果色，否则主题色
    const QColor arcColor = (status_ == RingStatus::Done && statusColor_.isValid())
        ? statusColor_ : accent_;
    if (value_ > 0) {
        const qreal span = -value_ / 100.0 * 360.0;   // 顺时针
        QRectF arcRect = ringRect.adjusted(ringWidth_ / 2.0, ringWidth_ / 2.0,
                                           -ringWidth_ / 2.0, -ringWidth_ / 2.0);
        QConicalGradient cone(c, 90.0);
        cone.setColorAt(0.0, arcColor.lighter(125));
        cone.setColorAt(1.0, arcColor);
        QPen arcPen(QBrush(cone), ringWidth_);
        arcPen.setCapStyle(Qt::RoundCap);
        p.setPen(arcPen);
        p.drawArc(arcRect, 90 * 16, static_cast<int>(span * 16));

        // 弧端高光圆点，强化进度落点
        const qreal endAngle = qDegreesToRadians(90.0 + span);
        const qreal dotR = arcRect.width() / 2.0;
        const QPointF dot(c.x() + dotR * qCos(endAngle),
                          c.y() - dotR * qSin(endAngle));
        p.setPen(Qt::NoPen);
        p.setBrush(arcColor.lighter(140));
        p.drawEllipse(dot, ringWidth_ * 0.28, ringWidth_ * 0.28);
    }

    // 4) 扫描中：沿外圈旋转的扫光短弧
    if (busy_) {
        QRectF sweepRect = ringRect.adjusted(ringWidth_ / 2.0, ringWidth_ / 2.0,
                                             -ringWidth_ / 2.0, -ringWidth_ / 2.0);
        const qreal sweepStart = phase_;
        QPen sweepPen(QColor(accent_.red(), accent_.green(), accent_.blue(), 150));
        sweepPen.setWidthF(ringWidth_ * 0.55);
        sweepPen.setCapStyle(Qt::RoundCap);
        p.setPen(sweepPen);
        p.drawArc(sweepRect, static_cast<int>(sweepStart * 16), 28 * 16);
    }

    // 5) 中心主文本 / 图标 + 副标题
    p.setPen(Qt::NoPen);
    p.setBrush(Qt::NoBrush);
    if (!centerText_.isEmpty()) {
        QFont f = p.font();
        f.setBold(true);
        f.setPointSize(22);
        p.setFont(f);
        const QColor centerColor = (status_ == RingStatus::Done && statusColor_.isValid())
            ? statusColor_ : (light ? QColor("#1B242E") : QColor("#EDF3F8"));
        p.setPen(centerColor);
        QRectF centerBox(ringRect.left(), ringRect.top() + ringRect.height() * 0.28,
                         ringRect.width(), ringRect.height() * 0.34);
        p.drawText(centerBox, Qt::AlignCenter, centerText_);
    } else if (!icon_.isNull()) {
        const qreal isz = ringRect.width() * 0.30;
        QRectF iconBox(ringRect.center().x() - isz / 2,
                       ringRect.top() + ringRect.height() * 0.26, isz, isz);
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawPixmap(iconBox.toRect(), icon_);
    }
    if (!subText_.isEmpty()) {
        QFont f = p.font();
        f.setBold(false);
        f.setPointSize(10);
        p.setFont(f);
        p.setPen(light ? QColor("#5A6B7B") : QColor("#8A9BA9"));
        QRectF subBox(ringRect.left(), ringRect.top() + ringRect.height() * 0.62,
                      ringRect.width(), ringRect.height() * 0.22);
        p.drawText(subBox, Qt::AlignCenter, subText_);
    }
}

} // namespace dc
