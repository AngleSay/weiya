#pragma once
#include "basescanner.h"

namespace dc {

// 枚举本机已安装软件线索（安装目录 / 用户目录下的程序目录）。
// 说明：本地文件系统不记录软件启动次数，使用活跃度以目录最近修改时间为参考。
class InstalledAppScanner : public BaseScanner {
public:
    void setTopN(int n) { topN_ = n; }
    void scan(QList<ResultItem>& out, ProgressCb cb) override;

private:
    int topN_ = 300;
};

} // namespace dc
