#include "theme.h"

#include <QSettings>
#include <QMap>
#include <QGuiApplication>
#include <QPalette>

namespace dc {

const QList<ThemePreset>& themePresets()
{
    static const QList<ThemePreset> presets = {
        {"blue",   "晴空蓝", "#1296DB", "#1557A8"},
        {"orange", "暖橙",   "#E8632C", "#C74A1A"},
        {"green",  "墨绿",   "#2E7D5B", "#1B5E43"},
        {"violet", "紫金",   "#7A5CFF", "#5138C4"},
        {"slate",  "石墨青", "#37474F", "#263238"}
    };
    return presets;
}

const ThemePreset& ThemeConfig::currentPreset() const
{
    for (const ThemePreset& p : themePresets()) {
        if (p.key == preset) return p;
    }
    return themePresets().first();
}

QString ThemeConfig::primary() const { return currentPreset().primary; }
QString ThemeConfig::dark() const { return currentPreset().dark; }

bool ThemeConfig::isLight() const
{
    if (themeMode == QStringLiteral("light")) return true;
    if (themeMode == QStringLiteral("dark")) return false;
    // system：跟随系统窗口底色亮度
    return QGuiApplication::palette().window().color().lightness() > 160;
}

QString ThemeConfig::resolvedBgColor() const
{
    // 浅色模式下，若沿用的仍是暗色基底（默认值或旧的暗色自定义），回退到浅色基底，
    // 避免用户被深色底困住；用户主动选过浅色则保留。
    if (isLight()) {
        const QColor c(bgColor);
        if (!c.isValid() || c.lightness() < 128)
            return QStringLiteral("#F3F5F8");
    }
    return bgColor;
}

ThemeConfig ThemeConfig::load()
{
    QSettings s("WeiYa", "WeiYa");
    ThemeConfig c;
    c.preset    = s.value("preset", c.preset).toString();
    c.themeMode = s.value("themeMode", c.themeMode).toString();
    c.bgMode    = s.value("bgMode", c.bgMode).toString();
    c.bgColor   = s.value("bgColor", c.bgColor).toString();
    c.bgImage   = s.value("bgImage", c.bgImage).toString();
    return c;
}

void ThemeConfig::save() const
{
    QSettings s("WeiYa", "WeiYa");
    s.setValue("preset", preset);
    s.setValue("themeMode", themeMode);
    s.setValue("bgMode", bgMode);
    s.setValue("bgColor", bgColor);
    s.setValue("bgImage", bgImage);
}

} // namespace dc
