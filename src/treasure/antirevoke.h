#pragma once
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace dc::treasure {

// ============ 补丁目录（patch.json 的数据模型） ============

struct ReplacePattern {
    QByteArray search;    // 0x3F 为通配字节
    QByteArray replace;
    QString    category;  // 功能分类：防撤回 / 多开
    QString    tips;
};

struct CommonModifyInfo {
    QString startVersion;
    QString endVersion;   // 空 = 不限制
    QList<ReplacePattern> patterns;
};

struct ExactChange {
    qint64   offset = 0;
    QByteArray data;
};

struct ModifyInfo {       // 基于 SHA1 的精确补丁
    QString name;
    QString version;
    QString sha1Before;
    QString sha1After;
    QList<ExactChange> changes;
};

struct TargetInfo {
    QString name;
    QString relativePath; // 可含 {version} 占位（取子目录中版本号最大的目录）
    QString startVersion;
    QString endVersion;
};

struct AppPatchInfo {
    QString key;          // Wechat / Weixin / QQNT / ...
    QString name;
    QList<TargetInfo> targets;
    QHash<QString, QList<ModifyInfo>> exactInfos;      // fileName → 多版本精确补丁
    QHash<QString, QList<CommonModifyInfo>> commonInfos; // fileName → 版本范围特征补丁
};

struct PatchCatalog {
    QHash<QString, AppPatchInfo> apps;
    QString latestVersion;
    QString patchVersion; // 数据日期（如 20261109）
    QString notice;
    QString noticeUrl;
    bool isEmpty() const { return apps.isEmpty(); }
};

// 解析补丁信息 JSON；失败时 error 携带原因
PatchCatalog parsePatchCatalog(const QByteArray& json, QString* error);

// ============ 特征匹配 ============

// 通配字节（与 RevokeMsgPatcher 特征数据兼容）
inline unsigned char wildcardByte() { return 0x3F; }

// 在内容中查找所有匹配位置（0x3F 为通配）
QList<qint64> fuzzyMatchAll(const QByteArray& content, const QByteArray& pattern);

struct Change {
    qint64   offset = 0;
    QByteArray data;
};

enum class FindError {
    None,
    FileRead,             // 文件读取失败
    UnexpectedMatchCount, // 匹配数与期望不一致（版本过新 / 已被其他补丁修改）
    AlreadyInstalled,     // 所选功能已全部安装
    PartiallyInstalled    // 部分特征已被替换
};

struct FindResult {
    FindError   error = FindError::None;
    QString     message;
    QList<Change> changes;
    QStringList installedCategories; // 已安装的功能分类
    qint64      matchCount = 0;      // 特征命中总数（诊断用）
};

// 在文件中查找需要执行的替换；categories 过滤功能分类（空 = 全部）
FindResult findChanges(const QString& filePath,
                       const QList<ReplacePattern>& patterns,
                       const QStringList& categories);

// ============ 版本与校验 ============

// 四段式版本号比较：a<b → -1，a=b → 0，a>b → 1；任一段非数字按 0 处理
int  compareVersion(const QString& a, const QString& b);
// 文件版本资源（如 4.1.12.0）；取不到返回空串
QString fileVersion(const QString& path);
QString fileSha1(const QString& path);

// ============ 打补丁（原子写） ============

// 备份到 <file>.weiya.bak，并写 manifest（原 SHA1 / 版本 / 时间）
bool backupFile(const QString& filePath, QString* backupPath, QString* error);
// 原子应用变更：写临时文件 → 校验 → ReplaceFileW 替换
bool applyChangesAtomic(const QString& filePath, const QList<Change>& changes,
                        QString* error);
// 强校验：逐字节比对备份与当前文件，差异必须恰好等于变更集
// （防止通配符合并错误、越界写入或写入偏移错位）
bool verifyAgainstBackup(const QString& filePath, const QList<Change>& changes,
                         QString* error);
// 用备份还原；备份缺失或版本不一致时拒绝并给出原因
bool restoreBackup(const QString& filePath, QString* error);
QString backupPathFor(const QString& filePath);

// ============ 安装路径发现 ============

// 依据补丁目录中的应用配置自动发现安装路径（注册表 + 默认路径 + 版本子目录）
QString detectInstallPath(const AppPatchInfo& app);

// ============ 运行状态 ============

// 目标应用进程是否正在运行（微信 / QQ 任一实例）
bool isAnyProcessRunning(const QStringList& processNames);

// ============ 状态评估（UI 展示用） ============

enum class PatchStatus {
    FileMissing,        // 目标文件不存在
    Unsupported,        // 无任何版本范围匹配
    OutOfRange,         // 当前版本不在支持范围
    NotInstalled,       // 支持且未安装
    Installed,          // 所选功能已全部安装
    PartiallyInstalled  // 部分安装（异常状态）
};

struct FileEval {
    QString fileName;
    QString filePath;
    QString version;
    QString sha1;
    PatchStatus status = PatchStatus::Unsupported;
    QString matchedRange;          // 命中的版本范围（如 4.1.9.0 ~ 4.1.12.0）
    QStringList availableCategories;   // 特征命中、待安装的分类
    QStringList installedCategories;   // 已替换完成的分类
    QStringList unmatchedCategories;   // 特征未命中（版本过新 / 函数已变）的分类
    bool    aboveSupportedRange = false; // 版本高于目录官方实测上限，但仍有特征命中
    qint64 matchCount = 0;         // 特征匹配总数
    qint64 pendingCount = 0;       // 待写入变更数
};

struct AppEval {
    QString appKey;
    QString appName;
    QString installPath;
    QString version;               // 主文件版本
    bool    pathDetected = false;
    QList<FileEval> files;
};

AppEval evaluateApp(const AppPatchInfo& app, const QString& installPath,
                    const QStringList& wantCategories);

// 各应用用于「正在运行」检查的进程名
QStringList guardProcessesFor(const QString& appKey);

} // namespace dc::treasure
