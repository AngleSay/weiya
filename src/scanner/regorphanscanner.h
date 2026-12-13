#pragma once
#include "basescanner.h"

namespace dc {

// 注册表孤儿卸载项扫描器：枚举 Uninstall 键，判断登记的程序文件是否已不存在，
// 列出残留的卸载项线索。仅扫描展示，不自动删除。
class RegOrphanScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
