#pragma once
#include "netconfig.h"   // 复用 ApplyResult
#include <QList>
#include <QString>

namespace dc::treasure {

// 防火墙配置文件（域 / 专用 / 公用）状态
struct FirewallProfileInfo {
    QString profile;   // 内部标识：domain / private / public
    QString label;      // 友好名
    bool    enabled = false;
};

// 一条入站端口放行规则
struct PortRuleInfo {
    QString name;       // 规则显示名
    QString direction;  // Inbound / Outbound
    QString protocol;   // TCP / UDP
    QString ports;      // 本地端口（All / 3306 / 1000-2000）
    QString profile;    // Any / Domain / Private / Public
    bool    enabled = false;
};

// 远程桌面（RDP）被远程连接状态
struct RemoteAccessInfo {
    bool allowRdp = false;   // 允许本机被远程连接
    int  rdpPort  = 3389;    // RDP 监听端口
};

// ---- 读取（只读，无需管理员）----
ApplyResult readFirewallProfiles(QList<FirewallProfileInfo>& out);
ApplyResult readRemoteAccess(RemoteAccessInfo& out);
ApplyResult readPortRules(QList<PortRuleInfo>& out);

// ---- 写回（直跑；权限不足时 needAdmin 置位，调用方再走 *Elevated）----
// 防火墙配置文件总开关：profile 为 domain / private / public
ApplyResult setFirewallProfile(const QString& profile, bool enabled);
ApplyResult setFirewallProfileElevated(const QString& profile, bool enabled);

// 允许 / 拒绝本机被远程连接（写 fDenyTSConnections，需管理员）
ApplyResult setRemoteAccess(bool enabled);
ApplyResult setRemoteAccessElevated(bool enabled);

// 启用 / 禁用指定名称的防火墙规则（需管理员）
ApplyResult setRuleEnabled(const QString& ruleName, bool enabled);
ApplyResult setRuleEnabledElevated(const QString& ruleName, bool enabled);

// 新增一条入站端口放行规则（需管理员）
ApplyResult addPortRule(const QString& name, const QString& protocol, const QString& ports);
ApplyResult addPortRuleElevated(const QString& name, const QString& protocol, const QString& ports);

} // namespace dc::treasure
