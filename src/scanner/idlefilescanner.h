#pragma once
#include "basescanner.h"

namespace dc {

// 类比 JVM 分代：按最近使用时间把文件划分为
// 活跃 / 低频 / 久未使用 / 长期闲置，辅助判断可清理项。
class IdleFileScanner : public BaseScanner {
public:
    // 分代阈值（天）：活跃 ≤ activeDays；低频 ≤ lowDays；久未 ≤ oldDays；其余长期闲置
    void setActiveDays(int d) { activeDays_ = d; }
    void setLowDays(int d)    { lowDays_ = d; }
    void setOldDays(int d)    { oldDays_ = d; }
    // 最小收录体积（默认 10MB，避免小文件碎片噪声）
    void setMinSizeMB(qint64 mb) { minBytes_ = mb * 1024LL * 1024; }
    void setTopN(int n) { topN_ = n; }

    void scan(QList<ResultItem>& out, ProgressCb cb) override;

private:
    int activeDays_ = 30;
    int lowDays_    = 90;
    int oldDays_    = 180;
    qint64 minBytes_ = 10LL * 1024 * 1024;
    int    topN_     = 200;
};

} // namespace dc
