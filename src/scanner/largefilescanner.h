#pragma once
#include "basescanner.h"

namespace dc {

// 扫描占用较大的文件（人工判断是否清理）
class LargeFileScanner : public BaseScanner {
public:
    void setMinSizeMB(qint64 mb) { minBytes_ = mb * 1024LL * 1024LL; }
    void setTopN(int n) { topN_ = n; }

    void scan(QList<ResultItem>& out, ProgressCb cb) override;

private:
    qint64 minBytes_ = 200LL * 1024 * 1024; // 默认 200MB
    int    topN_     = 100;
};

} // namespace dc
