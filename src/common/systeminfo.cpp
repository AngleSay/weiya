#include "systeminfo.h"

#include <QSettings>
#include <QSysInfo>
#include <qglobal.h>

namespace dc::sysinfo {

QString classifyVendor(const QString& manufacturer, const QString& model)
{
    const QString t = (manufacturer + " " + model).toLower();

    if (t.contains("redmi") || t.contains("xiaomi")) return "小米/红米";
    if (t.contains("lenovo") || t.contains("thinkpad") || t.contains("thinkbook") ||
        t.contains("yoga") || t.contains("legion")) return "联想";
    if (t.contains("huawei") || t.contains("honor") || t.contains("matebook")) return "华为/荣耀";
    if (t.contains("dell")) return "戴尔";
    if (t.contains("hewlett") || t.contains("hp inc")) return "惠普";
    if (t.contains("asus") || t.contains("rog") || t.contains("zenbook")) return "华硕";
    if (t.contains("acer")) return "宏碁";
    if (t.contains("apple")) return "苹果";
    if (t.contains("msi") || t.contains("micro-star")) return "微星";
    if (t.contains("hasee") || t.contains("神舟")) return "神舟";
    return "其他/未知";
}

SysInfo collect()
{
    SysInfo s;
    s.arch = QSysInfo::currentCpuArchitecture();

#ifdef _WIN32
    QSettings os("HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
                 QSettings::NativeFormat);
    const QString product = os.value("ProductName").toString();
    const QString ver     = os.value("DisplayVersion").toString();
    const QString build   = os.value("CurrentBuild").toString();
    const QString ubr     = os.value("UBR").toString();

    if (!ver.isEmpty()) {
        s.osCaption = QString("%1 %2 (Build %3.%4)").arg(product, ver, build, ubr);
    } else if (!build.isEmpty()) {
        s.osCaption = QString("%1 (Build %2)").arg(product, build);
    } else {
        s.osCaption = QSysInfo::prettyProductName();
    }
    s.osBuild = build;

    QSettings bios("HKEY_LOCAL_MACHINE\\HARDWARE\\DESCRIPTION\\System\\BIOS",
                   QSettings::NativeFormat);
    s.manufacturer = bios.value("SystemManufacturer").toString();
    s.model        = bios.value("SystemProductName").toString();
#else
    s.osCaption = QSysInfo::prettyProductName();
    s.osBuild   = QSysInfo::kernelVersion();
#endif

    s.vendor = classifyVendor(s.manufacturer, s.model);
    return s;
}

} // namespace dc::sysinfo
