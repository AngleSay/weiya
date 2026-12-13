#include "animatedprogressbar.h"

#include <QPropertyAnimation>
#include <QEasingCurve>

namespace dc {

AnimatedProgressBar::AnimatedProgressBar(QWidget* parent)
    : QProgressBar(parent)
{
    anim_ = new QPropertyAnimation(this, "value", this);
    anim_->setDuration(220);
    anim_->setEasingCurve(QEasingCurve::OutCubic);
}

void AnimatedProgressBar::setValue(int value)
{
    anim_->stop();
    anim_->setStartValue(QProgressBar::value());
    anim_->setEndValue(value);
    anim_->start();
}

} // namespace dc
