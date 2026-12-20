#include "rainbowtitlelabel.h"

#include <QTimer>
#include <QPainter>
#include <QLinearGradient>
#include <QPaintEvent>
#include <QFontMetrics>
#include <QShowEvent>
#include <QHideEvent>
#include <QWidget>

namespace dc {

namespace {

// 七彩：红、橙、黄、绿、青、蓝、紫
const QColor kRainbow[7] = {
    QColor("#FF3B30"), QColor("#FF9500"), QColor("#FFD60A"),
    QColor("#34C759"), QColor("#5AC8FA"), QColor("#0A84FF"),
    QColor("#BF5AF2"),
};

} // namespace

RainbowTitleLabel::RainbowTitleLabel(QWidget* parent) : QLabel(parent)
{
    timer_ = new QTimer(this);
    connect(timer_, &QTimer::timeout, this, &RainbowTitleLabel::advance);
    timer_->start(33);  // ~30fps 流光
}

RainbowTitleLabel::RainbowTitleLabel(const QString& text, QWidget* parent)
    : RainbowTitleLabel(parent)
{
    setText(text);
}

void RainbowTitleLabel::advance()
{
    phase_ = (phase_ + 4) % 256;
    update();
}

void RainbowTitleLabel::showEvent(QShowEvent* e)
{
    QLabel::showEvent(e);
    if (timer_ && !isMinimized()) timer_->start(33);
}

void RainbowTitleLabel::hideEvent(QHideEvent* e)
{
    QLabel::hideEvent(e);
    if (timer_) timer_->stop();
}

void RainbowTitleLabel::changeEvent(QEvent* e)
{
    QLabel::changeEvent(e);
    if (e->type() == QEvent::WindowStateChange) {
        if (timer_) {
            if (isMinimized()) timer_->stop();
            else if (isVisible()) timer_->start(33);
        }
    }
}

bool RainbowTitleLabel::isMinimized() const
{
    return windowState() & Qt::WindowMinimized;
}

void RainbowTitleLabel::paintEvent(QPaintEvent* ev)
{
    Q_UNUSED(ev)
    const QString text = this->text();
    if (text.isEmpty()) return;

    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);

    QFont f = font();
    f.setBold(true);
    p.setFont(f);

    const QFontMetrics fm(f);
    const QRect r = contentsRect();
    const int tx = r.left() + (r.width() - fm.horizontalAdvance(text)) / 2;
    const int ty = r.top() + (r.height() + fm.ascent() - fm.descent()) / 2;

    // 3D 浮雕：多层右下偏移深色阴影（由浅到深叠加）
    const int layers = 3;
    for (int i = layers; i >= 1; --i) {
        p.setPen(QColor(0, 0, 0, 28 * i));
        p.drawText(tx + i, ty + i, text);
    }

    // 七彩流光：渐变宽度取文字两倍，随相位整体平移，形成连续流动
    const int w = fm.horizontalAdvance(text);
    const qint64 total = w * 2;
    const qint64 offset = (static_cast<qreal>(phase_) / 256.0) * total;
    QLinearGradient grad(offset, 0, offset + w, 0);
    for (int i = 0; i < 7; ++i) {
        grad.setColorAt(static_cast<qreal>(i) / 6.0, kRainbow[i]);
    }
    p.setPen(QPen(grad, 1));
    p.drawText(tx, ty, text);

    // 顶部高光：细白线偏移叠加，增强立体反光
    p.setPen(QColor(255, 255, 255, 90));
    p.drawText(tx, ty - 1, text);
}

} // namespace dc
