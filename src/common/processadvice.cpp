#include "processadvice.h"

namespace dc::advice {

Advice classify(const QString& exeName, const QString& imagePath)
{
    const QString n = exeName.toLower();
    const QString p = imagePath.toLower();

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

    // agent / 更新代理 / 助手 / 托盘类：可禁用候选
    static const QStringList agentHints = {
        "agent", "updater", "update", "helper", "assistant", "tray", "buddy",
        "notifier", "notify", "sync", "crashpad", "observer", "daemon", "monitor"
    };
    for (const QString& a : agentHints) {
        if (n.contains(a) || p.contains(a)) return Advice::Disable;
    }

    return Advice::Caution;
}

} // namespace dc::advice
