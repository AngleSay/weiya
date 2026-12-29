#include "automainconfig.h"

#include <QSettings>
#include <QStringList>
#include <QSet>

namespace dc::automain {

Config Config::load()
{
    QSettings s("WeiYa", "WeiYa");
    Config c;
    c.enabled = s.value("automain/enabled", false).toBool();
    c.intervalMinutes = s.value("automain/interval", 360).toInt();
    c.whitelist = s.value("automain/whitelist").toStringList();
    if (c.intervalMinutes < 15) c.intervalMinutes = 15;
    return c;
}

void Config::save() const
{
    QSettings s("WeiYa", "WeiYa");
    s.setValue("automain/enabled", enabled);
    s.setValue("automain/interval", intervalMinutes);
    s.setValue("automain/whitelist", whitelist);
}

bool Config::isWhitelisted(const QString& key) const
{
    const QString k = key.toLower();
    for (const QString& w : whitelist) {
        if (k == w.toLower()) return true;
    }
    return false;
}

} // namespace dc::automain
