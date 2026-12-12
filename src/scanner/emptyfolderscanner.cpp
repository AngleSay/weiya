#include "emptyfolderscanner.h"
#include "filesystemutil.h"

#include <QDirIterator>
#include <QDir>

namespace dc {

void EmptyFolderScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::EmptyFolder)) { if (cb) cb(100); return; }

    // 先收集所有目录路径
    QStringList dirs;
    for (const QString& root : roots_) {
        QDirIterator it(root, QDir::AllDirs | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            dirs << it.filePath();
        }
    }

    const int total = dirs.size();
    for (int i = 0; i < total; ++i) {
        const QString& path = dirs[i];
        if (fsutil::isEmptyDirectory(path)) {
            ResultItem item;
            item.category   = Category::EmptyFolder;
            item.subCategory = SubCategory::EmptyFolder;
            item.path       = path;
            item.isDirectory = true;
            item.description = "空文件夹";
            out.push_back(item);
        }
        if (cb) cb(total ? int(i * 100.0 / total) : 100);
    }
    if (cb) cb(100);
}

} // namespace dc
