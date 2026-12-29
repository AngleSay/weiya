#include "largefilescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <vector>
#include <queue>
#include <algorithm>
#include <stack>

namespace dc {

void LargeFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::LargeFile)) { if (cb) cb(100); return; }

    struct Frame { QString dir; int depth; };
    // 小顶堆：只保留占用最大的 topN_ 条，避免全量收集后再排序。
    struct SizeCmp {
        bool operator()(const ResultItem& a, const ResultItem& b) const {
            return a.sizeBytes > b.sizeBytes;
        }
    };
    std::priority_queue<ResultItem, std::vector<ResultItem>, SizeCmp> heap;
    constexpr int kMaxDepth = 8;
    constexpr long long kMaxVisited = 200000;   // 遍历条目封顶，异常大目录及时退出
    long long visited = 0;

    for (const QString& root : roots_) {
        std::stack<Frame> st;
        st.push({root, 0});
        while (!st.empty()) {
            Frame f = st.top();
            st.pop();
            if (fsutil::isSystemProtectedDir(f.dir)) continue;
            if (fsutil::isDevDataDir(f.dir)) continue;

            QDir dir(f.dir);
            const QFileInfoList entries =
                dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QFileInfo& fi : entries) {
                if (fi.isDir()) {
                    if (f.depth < kMaxDepth &&
                        !fsutil::isSystemProtectedDir(fi.absoluteFilePath()) &&
                        !fsutil::isDevDataDir(fi.absoluteFilePath())) {
                        st.push({fi.absoluteFilePath(), f.depth + 1});
                    }
                } else if (fi.size() >= minBytes_) {
                    ResultItem item;
                    item.category    = Category::LargeFile;
                    item.subCategory = SubCategory::LargeFile;
                    item.path        = fi.absoluteFilePath();
                    item.sizeBytes   = fi.size();
                    item.description = "大文件";
                    item.isDirectory = false;

                    if (topN_ <= 0 || static_cast<int>(heap.size()) < topN_) {
                        heap.push(item);
                    } else if (item.sizeBytes > heap.top().sizeBytes) {
                        heap.pop();
                        heap.push(item);
                    }
                }
            }
            if (++visited >= kMaxVisited) break;
            if (visited % 200 == 0 && cb) cb(60);
        }
        if (cb) cb(60);
    }

    // 小顶堆弹出顺序从小到大，反转后按占用从大到小输出。
    std::vector<ResultItem> all;
    all.reserve(heap.size());
    while (!heap.empty()) {
        all.push_back(heap.top());
        heap.pop();
    }
    std::reverse(all.begin(), all.end());
    for (auto& e : all) out.push_back(std::move(e));
    if (cb) cb(100);
}

} // namespace dc
