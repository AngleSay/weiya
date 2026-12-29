#include "emptyfolderscanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <stack>

namespace dc {

void EmptyFolderScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::EmptyFolder)) { if (cb) cb(100); return; }

    constexpr int kMaxDepth = 6;
    constexpr long long kMaxVisited = 200000;   // 遍历条目封顶，全盘目录数量异常时及时退出
    struct Frame { QString dir; int depth; };
    long long visited = 0;

    for (const QString& root : roots_) {
        std::stack<Frame> st;
        st.push({root, 0});
        while (!st.empty()) {
            Frame f = st.top();
            st.pop();
            if (fsutil::isSystemProtectedDir(f.dir)) continue;
            if (fsutil::isKnownShellDir(f.dir)) continue;
            if (fsutil::isDevDataDir(f.dir)) continue;

            QDir dir(f.dir);
            const QFileInfoList entries =
                dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);

            if (entries.isEmpty()) {
                ResultItem item;
                item.category    = Category::EmptyFolder;
                item.subCategory = SubCategory::EmptyFolder;
                item.path        = f.dir;
                item.isDirectory = true;
                item.description = "空文件夹";
                out.push_back(item);
            } else if (f.depth < kMaxDepth) {
                for (const QFileInfo& fi : entries) {
                    if (fi.isDir() && !fsutil::isSystemProtectedDir(fi.absoluteFilePath())
                        && !fsutil::isKnownShellDir(fi.absoluteFilePath())
                        && !fsutil::isDevDataDir(fi.absoluteFilePath())) {
                        st.push({fi.absoluteFilePath(), f.depth + 1});
                    }
                }
            }
            if (++visited >= kMaxVisited) break;
            if (visited % 200 == 0 && cb) cb(100);
        }
    }
    if (cb) cb(100);
}

} // namespace dc
