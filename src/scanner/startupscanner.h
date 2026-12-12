#pragma once
#include "basescanner.h"

namespace dc {

// 枚举开机自启项：注册表 Run 键与启动文件夹，并给出必要性建议。
class StartupScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
