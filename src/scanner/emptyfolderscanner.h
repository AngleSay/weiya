#pragma once
#include "basescanner.h"

namespace dc {

// 扫描完全为空的文件夹
class EmptyFolderScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
