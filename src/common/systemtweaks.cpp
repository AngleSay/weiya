#include "systemtweaks.h"

#include <QSettings>

namespace dc {

namespace {
constexpr const char* kHkcu = "HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion";
}

bool Tweak::isOn() const
{
    QSettings s(regPath, QSettings::NativeFormat);
    const int v = s.value(valueName).toInt();
    return inverted ? (v != onValue) : (v == onValue);
}

void Tweak::apply(bool on) const
{
    QSettings s(regPath, QSettings::NativeFormat);
    s.setValue(valueName, on ? onValue : offValue);
}

QList<Tweak> tweaks()
{
    return {
        // 性能
        { "性能", "关闭后台应用", "禁止 UWP / 后台应用在后台驻留运行，减少后台占用。",
          QString(kHkcu) + "\\BackgroundAccessApplications", "GlobalUserDisabled", 1, 0 },
        { "性能", "最佳性能视觉效果", "关闭动画 / 阴影等装饰特效，优先响应速度；可在系统外观设置改回。",
          QString(kHkcu) + "\\Explorer\\VisualEffects", "VisualFXSetting", 2, 0 },
        // 隐私
        { "隐私", "关闭广告 ID", "关闭用于跨应用追踪的广告标识符，不影响账号与登录。",
          QString(kHkcu) + "\\AdvertisingInfo", "Enabled", 0, 1, true },
        { "隐私", "关闭最近使用记录", "不在开始菜单 / 任务栏展示最近打开的程序与文件记录。",
          QString(kHkcu) + "\\Explorer\\Advanced", "Start_TrackProgs", 0, 1, true },
        // 外观
        { "外观", "关闭透明效果", "关闭窗口与任务栏亚克力透明，降低合成开销；可随时改回。",
          QString(kHkcu) + "\\Themes\\Personalize", "EnableTransparency", 0, 1, true },
    };
}

} // namespace dc
