#pragma once
#include "basescanner.h"

namespace dc {

// 个人资料（受保护数据）扫描器：枚举浏览器书签、密码库、Cookie、
// 聊天记录与工作文档。这些条目永不进入自动清理流程，仅在「个人资料」
// 面板中集中展示，供用户查看、定位、手动删除或导出。
class ProfileScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;

    // 工作文档最多收录条数（按最近修改时间降序）
    void setDocTopN(int n) { docTopN_ = n; }

private:
    int docTopN_ = 300;
};

} // namespace dc
