#pragma once
#include <QWidget>
#include <QColor>
#include <QPixmap>

class QTimer;

namespace dc {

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

    QTimer* timer_ = nullptr;
    int value_ = 0;
    bool busy_ = false;
    bool running_ = false;
    qreal phase_ = 0.0;          // 动画相位（角度 0..360）
    QString centerText_;
    QString subText_;
    QPixmap icon_;
    QColor accent_ = QColor("#1296DB");
    double ringWidth_ = 16.0;
};

} // namespace dc
