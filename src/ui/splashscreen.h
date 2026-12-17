#pragma once
#include <QWidget>
#include <QImage>

class QLabel;
class QProgressBar;
class QTimer;
class QElapsedTimer;
class QPropertyAnimation;

namespace dc {

// 启动闪屏：照片背景 cover 铺满，叠加半透明压暗层保证文字可读，
// 中央显示品牌名与加载进度；支持淡入 / 淡出动画。
class SplashScreen : public QWidget {
    Q_OBJECT
public:
    explicit SplashScreen(QWidget* parent = nullptr);

    // 更新加载进度（0..100）与提示文案
    void setProgress(int value, const QString& message = QString());

    // 淡出结束后发出 finished()
    void fadeOut();

private:
    void doFadeOut();

signals:
    void finished();

protected:
    void paintEvent(QPaintEvent* ev) override;

private:
    QImage       bg_;
    QLabel*      title_    = nullptr;
    QLabel*      message_  = nullptr;
    QProgressBar* bar_     = nullptr;
    QPropertyAnimation* fadeIn_  = nullptr;
    QPropertyAnimation* fadeOut_ = nullptr;
    QTimer*      holdTimer_ = nullptr;
    QElapsedTimer* clock_   = nullptr;
    int          progress_ = 0;
    QString      messageText_;
};

} // namespace dc
