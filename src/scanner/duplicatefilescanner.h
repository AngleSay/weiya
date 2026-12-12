#pragma once
#include "basescanner.h"

namespace dc {

// 按内容哈希查找重复文件
class DuplicateFileScanner : public BaseScanner {
public:
    void setMinSizeMB(qint64 mb) { minBytes_ = mb * 1024LL * 1024LL; }

    void scan(QList<ResultItem>& out, ProgressCb cb) override;

private:
    qint64 minBytes_ = 1024LL * 1024; // 默认跳过 1MB 以下小文件
};

} // namespace dc
