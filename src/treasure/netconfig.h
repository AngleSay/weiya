#pragma once
#include <QList>
#include <QString>

namespace dc::treasure {

// 一套可复用的网卡 / DNS 配置（配置库条目）
struct NetProfile {
    QString id;
    QString name;
    bool    dhcp = true;      // true=DHCP 自动获取；false=固定 IP
    QString ip;               // 静态 IP
    QString mask;             // 子网掩码
    QString gateway;          // 默认网关（可空）
    QString dns1;             // 首选 DNS（可空）
    QString dns2;             // 备用 DNS（可空）
    bool    dnsOnly = false;  // true=仅修改 DNS，不动 IP / 网关
};

// 配置库文件目录与路径
QString netConfigDir();
QString netProfilesPath();

// 读取 / 保存配置库（文件不存在视为空列表，不报错）
bool loadProfiles(QList<NetProfile>& profiles, QString* err = nullptr);
bool saveProfiles(const QList<NetProfile>& profiles, QString* err = nullptr);

// 生成唯一配置 id
QString generateProfileId();

// 校验 IPv4 地址 / 掩码 / 网关 / DNS 合法性
bool isValidIpv4(const QString& s);
bool isValidMask(const QString& mask);

// 当前进程是否具备管理员权限
bool isRunAsAdmin();

// 写回结果
struct ApplyResult {
    bool    ok = false;
    bool    needAdmin = false;  // 失败原因为权限不足，需要按需提权
    QString message;
};

// 把配置套用到指定网卡（按友好名匹配）。
// dhcp=true：恢复自动获取；dnsOnly=true：仅改 DNS；否则按静态 IP + 网关 + DNS 写回。
ApplyResult applyProfile(const QString& adapterName, const NetProfile& profile);

// 以提权方式（runas）重新执行一组 netsh 命令（UAC 由系统弹出）。
// commands 为已拼装好的 netsh 子命令（不含 netsh.exe）。返回是否已发起提权调用。
ApplyResult applyProfileElevated(const QString& adapterName, const NetProfile& profile);

// 启用 / 禁用指定网卡（netsh interface set interface admin=enabled|disabled）。
// 权限不足时 needAdmin 置位，调用方再走提权版本。
ApplyResult setInterfaceEnabled(const QString& adapter, bool enabled);
ApplyResult setInterfaceEnabledElevated(const QString& adapter, bool enabled);

} // namespace dc::treasure
