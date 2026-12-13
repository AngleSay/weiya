#pragma once
#include "basescanner.h"

namespace dc {

// 隐私痕迹扫描器：枚举最近打开的文档 / 访问记录快捷方式，列出供人工勾选清理。
// 仅痕迹线索，不自动删除；受保护的聊天记录、工作文档不在此列。
class PrivacyTraceScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
