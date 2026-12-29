#pragma once

#include <QStringList>

namespace dc::automain {

// 定时空闲自动维护配置：仅清理 Safe 档可再生缓存，不触碰谨慎/受保护项。
struct Config {
    bool    enabled = false;       // 是否开启定时自动维护
    int     intervalMinutes = 360;  // 空闲触发间隔（分钟）
    QStringList whitelist;         // 白名单：命中条目名/路径不自动清理

    static Config load();
    void save() const;
    bool isWhitelisted(const QString& key) const;
};

} // namespace dc::automain
