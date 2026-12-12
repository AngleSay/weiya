#pragma once
#include "basescanner.h"

namespace dc {

// 枚举当前正在运行的进程，记录 PID、镜像路径、内存占用与必要性建议。
class ProcessScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
