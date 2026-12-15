#pragma once
#include <QColor>
#include <QSize>
#include <QString>

class QApplication;
class QPixmap;

namespace dc {

struct ThemeConfig;

// 根据外观配置生成完整样式表（主题色 + 背景）。
QString buildStyleSheet(const ThemeConfig& cfg);

// 把外观配置应用到整个应用。
void applyTheme(QApplication& app, const ThemeConfig& cfg);

// 读取 qrc 中的白色描边 SVG，替换为指定颜色后渲染为位图
// （导航图标、空态徽章、功能卡片图标共用）。
QPixmap tintedSvgIcon(const QString& resPath, const QColor& color, const QSize& size);

} // namespace dc
