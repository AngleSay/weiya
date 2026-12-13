#pragma once
#include "basescanner.h"

namespace dc {

// 扫描桌面 / 开始菜单中目标已不存在的失效快捷方式（.lnk）
class ShortcutScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
