#pragma once
#include <QString>
#include <QStringList>

namespace dc {

// 主题色预设：主色用于主按钮、选中项、进度条与侧栏渐变；dark 为侧栏渐变下端。
struct ThemePreset {
    QString key;
    QString name;
    QString primary;
    QString dark;
};

const QList<ThemePreset>& themePresets();

// 外观配置：主题色 + 背景模式（纯色 / 图片）+ 背景色 / 背景图路径。
// 通过 QSettings 持久化，重启后自动恢复。
struct ThemeConfig {
    QString preset  = "blue";     // 主题色 key
    QString bgMode  = "color";    // color | image
    QString bgColor = "#161B24";  // 默认暗色中性深灰蓝（渐变深色端）
    QString bgImage;

    const ThemePreset& currentPreset() const;
    QString primary() const;
    QString dark() const;

    static ThemeConfig load();
    void save() const;
};

} // namespace dc
