#pragma once
#include <QList>
#include <QString>

namespace dc::treasure {

// 一条 hosts 映射记录（IP + 主机名）
struct HostEntry {
    QString ip;        // IPv4 或 IPv6 地址
    QString host;      // 主机名 / 域名（多个以空格分隔）
    bool enabled = true;
    QString comment;   // 行内注释（# 之后的内容）
};

// 一套 hosts 方案（本地编辑或远程 URL 拉取）
struct HostScheme {
    QString id;
    QString name;
    QString group;     // 分组名（空=未分组）
    bool remote = false;
    QString url;       // 远程方案地址（remote=true 时有效）
    bool enabled = false;
    bool autoRefresh = false;   // 远程方案是否定时自动刷新
    int refreshMinutes = 30;    // 定时刷新间隔（分钟）
    qint64 lastFetchedMs = 0;    // 上次拉取时间戳（毫秒）
    QList<HostEntry> entries;
};

// 系统 hosts 文件路径（Windows: C:\Windows\System32\drivers\etc\hosts）
QString systemHostsPath();

// 应用数据目录（方案配置、备份存放）
QString appDataDir();
// 方案集合配置文件路径
QString schemesConfigPath();

// 读取系统 hosts 原文；失败时置 err 并返回空串
QString readSystemHosts(QString* err);

// 解析 hosts 文本为条目（注释行以空 IP/主机名条目保留）
void parseHostsText(const QString& text, QList<HostEntry>& entries);

// 渲染单个方案为 hosts 文本片段
QString renderScheme(const HostScheme& scheme);

// 合并所有启用方案为写回系统 hosts 的完整文本（含说明头与分隔注释）
QString renderCombined(const QList<HostScheme>& schemes);

// 写入系统 hosts；写入前自动备份；失败置 err，返回是否成功
bool writeSystemHosts(const QString& content, QString* err);

// 备份当前系统 hosts 到备份目录，返回备份文件路径；失败置 err 并返回空串
QString backupSystemHosts(QString* err);

// 方案集合持久化：文件不存在时视为空方案列表（不报错）
bool loadSchemes(QList<HostScheme>& schemes, QString* err);
bool saveSchemes(const QList<HostScheme>& schemes, QString* err);

// 直接读取方案配置快照（不依赖界面组件，供托盘等独立入口使用）
QList<HostScheme> loadSchemeSnapshot(QString* err = nullptr);

// 地址 / 主机名合法性校验
bool isValidIp(const QString& s);
bool isValidHost(const QString& s);

// 生成方案唯一 id
QString generateSchemeId();

// 方案集合与 JSON 文本互转（供导入 / 导出落盘）
QString schemesToJson(const QList<HostScheme>& schemes);
bool schemesFromJson(const QString& json, QList<HostScheme>& schemes, QString* err);

} // namespace dc::treasure
