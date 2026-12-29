#pragma once
#include "basescanner.h"

namespace dc {

// 感知哈希（pHash）近似图片检测：识别不同压缩 / 码率 / 轻裁剪 / 缩放的近似图片组。
// 仅在候选集（图片文件）内计算 32×32 灰度 DCT 低频指纹，汉明距离 ≤ 阈值视为相似。
class SimilarImageScanner : public BaseScanner {
public:
    void setTopN(int n) { topN_ = n; }
    void setMinBytes(qint64 bytes) { minBytes_ = bytes; }

    void scan(QList<ResultItem>& out, ProgressCb cb) override;

private:
    int topN_ = 300;
    qint64 minBytes_ = 20 * 1024; // 跳过 20KB 以下小图标/占位图，降低 pHash 误判
};

} // namespace dc
