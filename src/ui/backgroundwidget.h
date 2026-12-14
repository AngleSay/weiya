#pragma once
#include <QWidget>
#include "theme.h"

class QPixmap;

namespace dc {

// 底层背景容器：绘制主题纯色基底；配置为图片模式且图片存在时，
// 按 cover 方式居中裁剪铺满。子控件背景透明，透出该背景。
class BackgroundWidget : public QWidget {
    Q_OBJECT
public:
    explicit BackgroundWidget(QWidget* parent = nullptr);

    // 更新外观配置并重绘（主题色 / 背景色 / 背景图）
    void setTheme(const ThemeConfig& cfg);

protected:
    void paintEvent(QPaintEvent* ev) override;

private:
    void loadPixmap();

    ThemeConfig cfg_;
    QPixmap* bgPix_ = nullptr;
};

} // namespace dc
