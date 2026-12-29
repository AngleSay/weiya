#pragma once

#include <QList>

#include "junkrules.h"

namespace dc::rules {

// 展开路径中的 %VAR% 环境变量；变量未设置时保留原样。
QString expandEnv(const QString& path);

// 读取外置规则配置：可执行目录下 config/junk-rules.json。
// 文件缺失或解析失败时返回空列表（内置默认规则不受影响，作为兜底）。
// 配置中可选 "rulesUrl"：拉取远程规则 JSON 并写入本地缓存；离线/失败时回退本地缓存与内置规则。
QList<JunkTarget> loadExternalJunkTargets();

// 读取可选的远程规则地址（rulesUrl）；未配置返回空串。
QString remoteRulesUrl();

// 扫描阈值集合：大文件 / 重复文件 / 闲置分代 / 软件收录。
// 可在 junk-rules.json 的 "thresholds" 节中覆盖，缺项与整体缺失均回退默认值。
struct ScanThresholds {
    qint64 largeFileMinMB   = 200;
    int    largeFileTopN    = 100;
    qint64 duplicateMinMB   = 1;
    int    idleActiveDays   = 30;
    int    idleLowDays      = 90;
    int    idleOldDays      = 180;
    qint64 idleMinMB        = 10;
    int    idleTopN         = 200;
    int    installedAppTopN = 300;
};

ScanThresholds loadScanThresholds();

} // namespace dc::rules
