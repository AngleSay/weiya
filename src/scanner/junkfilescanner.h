#pragma once
#include "basescanner.h"

namespace dc {

// 扫描系统临时 / 缓存 / 日志 / 转储 / 浏览器缓存
class JunkFileScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
