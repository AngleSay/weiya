#pragma once
#include <QProgressBar>

class QPropertyAnimation;

namespace dc {

// 平滑过渡进度条：数值变化时经 QPropertyAnimation 缓动到目标值，
// 配合渐变 chunk 视觉上更连贯，避免生硬跳变。
class AnimatedProgressBar : public QProgressBar {
    Q_OBJECT
public:
    explicit AnimatedProgressBar(QWidget* parent = nullptr);

    void setValue(int value) override;

private:
    QPropertyAnimation* anim_ = nullptr;
};

} // namespace dc
