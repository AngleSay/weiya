#pragma once
#include "basescanner.h"

namespace dc {

// 聊天软件可再生缓存扫描器：只收集微信 / QQ 账号目录下的缓存子目录，
// 不触碰消息库（Msg）等受保护聊天记录。
class ChatCacheScanner : public BaseScanner {
public:
    void scan(QList<ResultItem>& out, ProgressCb cb) override;
};

} // namespace dc
