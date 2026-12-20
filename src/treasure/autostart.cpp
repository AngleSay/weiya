#include "autostart.h"

#include <QCoreApplication>
#include <QSettings>

namespace dc::treasure {

namespace {
const QString kRunKey =
    QStringLiteral("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run");
const QString kEntryName = QStringLiteral("WeiYa");
} // namespace

bool isAutoStart()
{
    QSettings reg(kRunKey, QSettings::NativeFormat);
    return reg.contains(kEntryName);
}

void setAutoStart(bool on)
{
    QSettings reg(kRunKey, QSettings::NativeFormat);
    if (on) {
        reg.setValue(kEntryName, QCoreApplication::applicationFilePath());
    } else {
        reg.remove(kEntryName);
    }
}

} // namespace dc::treasure
