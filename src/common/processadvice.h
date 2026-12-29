#pragma once
#include "resultitem.h"

namespace dc::advice {

// 必要性多维评分入参；缺失维度按中性处理，规则只做加权，模型为远期可选项。
struct ScoreInput {
    QString exeName;      // 镜像名（小写不敏感）
    QString imagePath;    // 镜像绝对路径
    QString companyName;  // 版本信息公司名
    QString sourceType;   // 启动来源：service / task / registry / folder / running
    qint64  workingSetBytes = 0; // 进程工作集内存（字节）
    bool    signedKnown = false; // 已能读取到厂商/签名发布者（当前由公司名非空近似）
};

// 多维必要性评分：返回 0–100，越高越应保留；同时给出建议级别与评分理由。
struct ScoreResult {
    Advice advice = Advice::Caution;
    int    score = 50;
    QString reason;
};

ScoreResult scoreNecessity(const ScoreInput& in);

// 兼容旧调用：按名/路径/公司做启发式必要性判定。
Advice classify(const QString& exeName, const QString& imagePath,
                const QString& companyName = {});

} // namespace dc::advice
