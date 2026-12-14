#pragma once
#include "resultitem.h"

namespace dc::advice {

// 根据进程名 / 镜像路径 / 文件版本信息中的公司名称做启发式必要性判定：
// 系统关键 / 安全软件 → Keep；agent / 更新代理 / 助手类 → Disable；其余 → Caution。
Advice classify(const QString& exeName, const QString& imagePath,
                const QString& companyName = {});

} // namespace dc::advice
