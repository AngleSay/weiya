#pragma once
#include <QColor>
#include <QMessageBox>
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

// 统一构造一个暗色主题、中文按钮的消息框；parent 可为空。
// type: information / question / warning / critical
// buttons: 要显示的按钮组合（Yes|No / Ok / Ok|Cancel 等），默认 Yes|No。
// 返回 QMessageBox::StandardButton，需 exec() 后取结果。
QMessageBox* makeMessageBox(const char* type, QWidget* parent,
                            const QString& title, const QString& text,
                            QMessageBox::StandardButtons buttons = QMessageBox::Yes | QMessageBox::No,
                            QMessageBox::StandardButton def = QMessageBox::No);

} // namespace dc
