#pragma once
#include "resultitem.h"

namespace dc {

// 风险分级判定：按大类 / 子类 / 建议级别为每条扫描结果计算 RiskLevel 与理由。
// 规则确定性判定，不依赖模型；后续可在此叠加更多特征与加权评分。
RiskLevel assessRisk(const ResultItem& item, QString* reasonOut = nullptr);

// 扫描归一时批量打标：回填 risk / riskReason，并按档位设置默认勾选状态。
void applyRiskAssessment(QList<ResultItem>& items);

} // namespace dc
