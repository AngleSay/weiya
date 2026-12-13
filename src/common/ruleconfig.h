#pragma once

#include <QList>

#include "junkrules.h"

namespace dc::rules {

// 展开路径中的 %VAR% 环境变量；变量未设置时保留原样。
QString expandEnv(const QString& path);

// 读取外置规则配置：可执行目录下 config/junk-rules.json。
// 文件缺失或解析失败时返回空列表（内置默认规则不受影响，作为兜底）。
QList<JunkTarget> loadExternalJunkTargets();

} // namespace dc::rules
