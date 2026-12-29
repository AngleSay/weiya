#pragma once
#include <QList>
#include <QString>

namespace dc {

// 一条可切换的系统优化项（HKCU 注册表，均可在系统设置中改回）。
struct Tweak {
    QString group;      // 分组：性能 / 隐私 / 外观
    QString title;
    QString desc;
    QString regPath;    // HKEY_CURRENT_USER 下注册表路径
    QString valueName;
    int     onValue = 1;   // 开关“应用优化”时写入的值
    int     offValue = 0;  // 关闭时写入的值
    bool    inverted = false; // true 表示 onValue 语义为“关闭某功能”

    bool isOn() const;
    void apply(bool on) const;
};

// 全部优化项，按分组排列。
QList<Tweak> tweaks();

} // namespace dc
