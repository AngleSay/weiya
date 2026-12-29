#pragma once
#include <QWidget>
#include <QColor>
#include <QPixmap>

class QTimer;

namespace dc {

// 进度球状态：空闲 / 扫描中 / 完成（完成态按结果分级着色）
enum class RingStatus { Idle, Scanning, Done };

// 管家 / 360 风格的动态环形进度球：
// - 双层圆环：暗色底环 + 主题色渐变进度弧（圆角线帽）；
// - 中心主文本（百分比 / 状态）+ 副标题；
// - 扫描中（busy）外圈脉动呼吸光圈 + 弧端扫光旋转；空闲 / 完成时静态。
// 主题色由外部经 setAccentColor 注入，跟随外观设置联动。
class ProgressRing : public QWidget {
    Q_OBJECT
public:
    explicit ProgressRing(QWidget* parent = nullptr);

    // 进度 0..100（内部截断）
    void setValue(int value);
    // 是否处于扫描中：开启后驱动旋转扫光与脉动光圈动画
    void setBusy(bool busy);
    // 状态切换：完成态使用结果色着色弧与中心对勾
    void setStatus(RingStatus status);
    // 完成态结果色（绿 / 黄 / 红）；无效颜色回退主题色
    void setStatusColor(const QColor& color);
    // 中心主文本 / 副标题
    void setCenterText(const QString& text);
    void setSubText(const QString& text);
    // 中心图标（空闲态展示；设置文本后优先显示文本）
    void setIcon(const QPixmap& icon);
    void setAccentColor(const QColor& color);
    // 环带厚度（px）
    void setRingWidth(double width);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;
    void changeEvent(QEvent* e) override;

private slots:
    void advance();

private:
    bool isMinimized() const;
    void restartTimerIfNeeded();
public:
    // 页面切换后兜底刷新动画定时器（忙碌 + 可见即启动）。
    void refreshTimer() { restartTimerIfNeeded(); }

    QTimer* timer_ = nullptr;
    int value_ = 0;
    bool busy_ = false;
    bool running_ = false;
    qreal phase_ = 0.0;          // 动画相位（角度 0..360）
    QString centerText_;
    QString subText_;
    QPixmap icon_;
    RingStatus status_ = RingStatus::Idle;
    QColor statusColor_;
    QColor accent_ = QColor("#1296DB");
    double ringWidth_ = 16.0;
};

} // namespace dc
