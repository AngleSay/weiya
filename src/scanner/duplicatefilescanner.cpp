#include "duplicatefilescanner.h"
#include "filehash.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <vector>

namespace dc {

void DuplicateFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::DuplicateFile)) { if (cb) cb(100); return; }

    struct FileEntry { QString path; qint64 size; };

    // 1) 枚举文件，按大小聚合（大小不同必然不重复）
    QHash<qint64, QVector<FileEntry>> bySize;
    for (const QString& root : roots_) {
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            QFileInfo fi = it.fileInfo();
            if (fi.size() >= minBytes_) {
                bySize[fi.size()].push_back({fi.absoluteFilePath(), fi.size()});
            }
        }
    }
    if (cb) cb(30);

    // 2) 对同大小组计算哈希，再按哈希聚合
    QHash<QString, QVector<FileEntry>> byHash;
    for (auto it = bySize.begin(); it != bySize.end(); ++it) {
        if (it.value().size() < 2) continue;
        for (const FileEntry& e : it.value()) {
            QString h = hash::fileSha256(e.path);
            if (!h.isEmpty()) byHash[h].push_back(e);
        }
    }
    if (cb) cb(80);

    // 3) 每组保留第一条作为原件，其余列为重复文件
    for (auto it = byHash.begin(); it != byHash.end(); ++it) {
        const QVector<FileEntry>& group = it.value();
        if (group.size() < 2) continue;
        for (int i = 1; i < group.size(); ++i) {
            ResultItem item;
            item.category    = Category::DuplicateFile;
            item.subCategory = SubCategory::DuplicateFile;
            item.path        = group[i].path;
            item.sizeBytes   = group[i].size;
            item.description = "重复文件";
            item.isDirectory = false;
            item.groupKey    = it.key();
            out.push_back(item);
        }
    }
    if (cb) cb(100);
}

} // namespace dc
