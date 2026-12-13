#include "theme.h"

#include <QSettings>
#include <QMap>

namespace dc {

const QList<ThemePreset>& themePresets()
{
    static const QList<ThemePreset> presets = {
        {"blue",   "腾讯蓝", "#1296DB", "#1557A8"},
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

ThemeConfig ThemeConfig::load()
{
    QSettings s("weiya", "weiya");
    ThemeConfig c;
    c.preset  = s.value("preset", c.preset).toString();
    c.bgMode  = s.value("bgMode", c.bgMode).toString();
    c.bgColor = s.value("bgColor", c.bgColor).toString();
    c.bgImage = s.value("bgImage", c.bgImage).toString();
    return c;
}

void ThemeConfig::save() const
{
    QSettings s("weiya", "weiya");
    s.setValue("preset", preset);
    s.setValue("bgMode", bgMode);
    s.setValue("bgColor", bgColor);
    s.setValue("bgImage", bgImage);
}

} // namespace dc
