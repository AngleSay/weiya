#pragma once
#include <QString>

class QApplication;

namespace dc {

struct ThemeConfig;

// 根据外观配置生成完整样式表（主题色 + 背景）。
QString buildStyleSheet(const ThemeConfig& cfg);

// 把外观配置应用到整个应用。
void applyTheme(QApplication& app, const ThemeConfig& cfg);

} // namespace dc
