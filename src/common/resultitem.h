#pragma once
#include <QString>
#include <QStringList>
#include <QColor>
#include <QDateTime>
#include <cstdint>

namespace dc {

// 扫描结果大类
enum class Category {
    EmptyFolder,    // 空文件夹
    JunkFile,       // 系统临时 / 缓存 / 日志 / 崩溃转储
    BrowserCache,   // 浏览器可再生缓存
    LargeFile,      // 占用较大的文件（人工判断）
    DuplicateFile,  // 重复文件（内容哈希相同）
    IdleFile,       // 久未使用 / 低频使用文件（按时间分代）
    InstalledApp,   // 已安装软件（使用线索）
    RunningProcess, // 正在运行的进程
    StartupEntry,   // 开机自启项
    ProtectedData   // 个人资料（受保护，永不参与自动清理）
};

// 细分类（用于单独勾选与分布图分组）
enum class SubCategory {
    EmptyFolder,
    TempFile,        // 用户/系统临时文件
    Prefetch,        // 预读取缓存
    LogFile,         // 系统日志
    CrashDump,       // 崩溃转储
    Thumbnail,       // 缩略图缓存
    RecycleBin,      // 回收站
    BrowserChrome,   // Chrome 缓存
    BrowserEdge,     // Edge 缓存
    BrowserFirefox,  // Firefox 缓存
    UpdateCache,     // Windows Update 下载缓存
    DevCache,        // 开发工具缓存（npm/pip/gradle/maven 等）
    BrokenShortcut,  // 失效快捷方式
    ChatCache,       // 聊天软件可再生缓存（不含聊天记录）
    SiteData,        // 浏览器可再生站点数据（不含 Cookies/密码/书签）
    RegOrphan,       // 注册表孤儿卸载项
    PrivacyTrace,    // 隐私痕迹（最近文档 / 访问记录等）
    LargeFile,       // 大文件
    DuplicateFile,   // 重复文件
    SimilarImage,    // 感知哈希近似的相似图片（不同码率/压缩/裁剪）
    IdleActive,      // 活跃：近 30 天内使用
    IdleLow,         // 低频：30–90 天未使用
    IdleOld,         // 久未使用：90–180 天
    IdleStale,       // 长期闲置：180 天以上
    InstalledApp,    // 已安装软件（线索）
    ProcSystem,      // 系统关键进程（不建议结束）
    ProcAgent,       // agent / 更新代理 / 助手类（可禁用候选）
    ProcUser,        // 普通用户进程
    StartupReg,      // 注册表开机启动项
    StartupFolder,   // 启动文件夹项
    StartupTask,     // 计划任务自启项
    StartupService,  // 系统服务自启项
    ProfileBookmark, // 浏览器书签
    ProfilePassword, // 保存密码库
    ProfileCookie,   // Cookie
    ProfileChat,     // 聊天记录
    ProfileDoc       // 工作文档
};

// 对是否必要启动的启发式建议级别
enum class Advice {
    Keep,     // 系统关键 / 安全软件，不建议结束
    Disable,  // agent / 更新代理等，可禁用候选
    Caution   // 未知 / 普通进程，由人工判断
};

// 风险档位：决定是否默认勾选、可否勾选以及列表标签
enum class RiskLevel {
    Safe,      // 可再生缓存 / 失效快捷方式等，删除后自动重建，可默认清理
    Caution,   // 需人工确认：闲置文件、大文件、重复文件、可禁用代理等
    Locked     // 红线：个人资料 / 系统关键，不参与自动清理，不可勾选
};

// 清理失败归因（供结果文案给出对应建议）
enum class FailReason {
    None = 0,
    InUse,       // 文件被进程占用
    Permission,  // 权限不足，需管理员
    Missing,     // 已不存在
    Protected,   // 被规则保护
    Unknown
};

// 单条扫描结果
struct ResultItem {
    Category    category   = Category::JunkFile;
    SubCategory subCategory = SubCategory::TempFile;
    QString  path;          // 文件/目录/进程镜像的绝对路径
    qint64   sizeBytes = 0; // 目录递归占用大小；进程为工作集内存
    QString  description;   // 归属 / 说明
    bool     isDirectory = false;
    bool     selected = false;
    QString  groupKey;       // 重复文件分组标识（内容哈希）
    QString  drive;         // 所在盘符 / 卷（如 C:、D:）
    QDateTime lastUsed;     // 最近使用时间（访问时间优先，退回修改时间）
    quint64  pid = 0;       // 进程 PID（仅进程条目）
    QStringList allPids;    // 同名进程聚合后的全部 PID
    QString  source;        // 启动来源：注册表键 / 启动文件夹 / 运行中
    QString  entryName;     // 注册表值名 / 启动项程序名
    QString  linkPath;      // 启动文件夹 .lnk 完整路径（注册表项为空）
    QString  version;       // 软件版本号（已安装软件）
    QString  publisher;      // 软件发布者（已安装软件）
    QString  cachePath;     // 日志 / 缓存目录线索（已安装软件）
    QString  uninstallCmd;   // 官方卸载命令（UninstallString）
    QString  quietUninstallCmd; // 静默卸载命令（QuietUninstallString，可空）
    QString  regKey;         // 卸载注册表完整键路径（残留清理定位用）
    QStringList residualDirs; // 卸载后可能残留的缓存 / 配置目录
    Advice   advice = Advice::Caution; // 建议级别
    RiskLevel risk = RiskLevel::Caution; // 风险档位（扫描归一时计算）
    QString  riskReason;     // 一句话风险理由，展示在说明/悬浮提示
    int      necessityScore = 50; // 必要性评分 0–100：越高越不建议结束/禁用（多维加权）
    bool     is32Bit = false;     // 进程为 32 位（WOW64）
    bool     unsignedBuild = false; // 缺少数字签名 / 发布者信息
    quint64  parentPid = 0;      // 父进程 PID（进程树用）
    FailReason failReason = FailReason::None; // 清理失败归因（cleaner 回填）
};

QString categoryName(Category category);
QString subCategoryName(SubCategory sub);
QColor  subCategoryColor(SubCategory sub);
QString adviceName(Advice advice);

QString riskName(RiskLevel level);
QColor   riskColor(RiskLevel level);
QString failReasonText(FailReason reason);

} // namespace dc
