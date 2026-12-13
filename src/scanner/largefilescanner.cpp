#include "largefilescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <vector>
#include <algorithm>
#include <stack>

namespace dc {

void LargeFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::LargeFile)) { if (cb) cb(100); return; }

    struct Frame { QString dir; int depth; };
    std::vector<ResultItem> all;
    constexpr int kMaxDepth = 8;
    long long visited = 0;

    for (const QString& root : roots_) {
        std::stack<Frame> st;
        st.push({root, 0});
        while (!st.empty()) {
            Frame f = st.top();
            st.pop();
            if (fsutil::isSystemProtectedDir(f.dir)) continue;

            QDir dir(f.dir);
            const QFileInfoList entries =
                dir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
            for (const QFileInfo& fi : entries) {
                if (fi.isDir()) {
                    if (f.depth < kMaxDepth &&
                        !fsutil::isSystemProtectedDir(fi.absoluteFilePath())) {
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
                    all.push_back(item);
                }
            }
            if (++visited % 200 == 0 && cb) cb(60);
        }
        if (cb) cb(60);
    }

    std::sort(all.begin(), all.end(), [](const ResultItem& a, const ResultItem& b) {
        return a.sizeBytes > b.sizeBytes;
    });

    const int n = std::min<int>(topN_, all.size());
    for (int i = 0; i < n; ++i) out.push_back(all[i]);
    if (cb) cb(100);
}

} // namespace dc
