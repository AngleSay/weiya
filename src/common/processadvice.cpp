#include "processadvice.h"

#include <QRegularExpression>

namespace dc::advice {

Advice classify(const QString& exeName, const QString& imagePath,
                const QString& companyName)
{
    const QString n = exeName.toLower();
    const QString p = imagePath.toLower();
    const QString c = companyName.toLower();

    // 系统关键进程与安全软件：不建议结束
    static const QStringList keepNames = {
        "system", "system idle process", "idle", "registry", "smss", "csrss",
        "wininit", "winlogon", "services", "lsass", "svchost", "explorer", "dwm",
        "taskhostw", "runtimebroker", "searchhost", "startmenuexperiencehost",
        "shellexperiencehost", "conhost", "fontdrvhost", "spoolsv", "sihost",
        "securityhealthservice", "msmpeng", "mpeng", "defender", "antimalware",
        "securityhealth", "360", "huorong", "hipstray", "rstray", "qqpc", "ksafe",
        "kxetray", "kwatch", "wsctrl"
    };
    for (const QString& k : keepNames) {
        if (n.contains(k)) return Advice::Keep;
    }
    // 微软出品且位于系统目录的进程视为系统关键
    static const QRegularExpression winSysDir(
        "^(\\\\windows\\\\|[a-z]:\\\\windows\\\\)");
    if (c.contains("microsoft") && winSysDir.match(p).hasMatch()) {
        return Advice::Keep;
    }

    // 厂商自家配套进程（驱动 / 控温 / 键鼠 / 控制中心）：默认谨慎，不自动结束
    static const QStringList vendorHints = {
        "xiaomi", "redmi", "lenovo", "thinkpad", "thinkbook", "yoga", "legion",
        "huawei", "honor", "matebook", "dell", "hewlett", "hp", "asus", "rog",
        "acer", "msi", "micro-star", "hasee"
    };
    bool vendorMatched = false;
    for (const QString& v : vendorHints) {
        if (n.contains(v) || p.contains(v) || c.contains(v)) { vendorMatched = true; break; }
    }

    // agent / 更新代理 / 助手 / 托盘类：可禁用候选
    static const QStringList agentHints = {
        "agent", "updater", "update", "helper", "assistant", "tray", "buddy",
        "notifier", "notify", "sync", "crashpad", "observer", "daemon", "monitor"
    };
    bool disableMatched = false;
    for (const QString& a : agentHints) {
        if (n.contains(a) || p.contains(a)) { disableMatched = true; break; }
    }

    // 厂商配套且不属于可禁用代理：谨慎判断，避免误杀驱动 / 控制中心
    if (vendorMatched && !disableMatched) return Advice::Caution;
    if (disableMatched) return Advice::Disable;

    return Advice::Caution;
}

} // namespace dc::advice
