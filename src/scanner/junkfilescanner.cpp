#include "junkfilescanner.h"
#include "filesystemutil.h"
#include "junkrules.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFileInfoList>

namespace dc {

void JunkFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    QList<rules::JunkTarget> targets = rules::systemJunkTargets();
    targets += rules::browserCacheTargets();

    const int total = targets.size();
    for (int i = 0; i < total; ++i) {
        const rules::JunkTarget& t = targets[i];
        if (!isEnabled(t.sub)) {
            if (cb) cb(total ? int(i * 100.0 / total) : 100);
            continue;
        }
        QFileInfo fi(t.path);

        if (fi.isFile()) {
            ResultItem item;
            item.category   = t.category;
            item.subCategory = t.sub;
            item.path       = t.path;
            item.sizeBytes  = fi.size();
            item.description = t.description;
            item.isDirectory = false;
            out.push_back(item);
        } else if (fi.isDir()) {
            if (!t.nameFilter.isEmpty()) {
                // 通配文件（如缩略图缓存）：逐条列出
                QDir dir(t.path);
                const QFileInfoList files =
                    dir.entryInfoList(QStringList{t.nameFilter}, QDir::Files);
                for (const QFileInfo& f : files) {
                    ResultItem item;
                    item.category   = t.category;
                    item.subCategory = t.sub;
                    item.path       = f.absoluteFilePath();
                    item.sizeBytes  = f.size();
                    item.description = t.description;
                    out.push_back(item);
                }
            } else {
                // 目录型垃圾：整目录聚合为一条，清理时整目录删除
                ResultItem item;
                item.category    = t.category;
                item.subCategory = t.sub;
                item.path        = t.path;
                item.sizeBytes   = fsutil::directorySize(t.path);
                item.description = t.description;
                item.isDirectory = true;
                out.push_back(item);
            }
        }

        if (cb) cb(total ? int(i * 100.0 / total) : 100);
    }
    if (cb) cb(100);
}

} // namespace dc
