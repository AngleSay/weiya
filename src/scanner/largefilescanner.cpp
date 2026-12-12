#include "largefilescanner.h"

#include <QDirIterator>
#include <QFileInfo>
#include <vector>
#include <algorithm>

namespace dc {

void LargeFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::LargeFile)) { if (cb) cb(100); return; }

    std::vector<ResultItem> all;

    for (const QString& root : roots_) {
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            QFileInfo fi = it.fileInfo();
            if (fi.size() >= minBytes_) {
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
