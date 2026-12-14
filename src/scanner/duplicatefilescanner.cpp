#include "duplicatefilescanner.h"
#include "filehash.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <vector>
#include <stack>

namespace dc {

void DuplicateFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::DuplicateFile)) { if (cb) cb(100); return; }

    struct FileEntry { QString path; qint64 size; };
    struct Frame { QString dir; int depth; };

    constexpr int kMaxDepth = 8;
    long long visited = 0;

    // 1) 枚举文件，按大小聚合（大小不同必然不重复）
    QHash<qint64, QVector<FileEntry>> bySize;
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
                    continue;
                }
                if (fi.size() >= minBytes_) {
                    bySize[fi.size()].push_back({fi.absoluteFilePath(), fi.size()});
                }
            }
            if (++visited % 200 == 0 && cb) cb(30);
        }
    }
    if (cb) cb(30);

    // 2) 同大小组先算头部哈希（64KB）预筛，头部不同必然不重复，
    //    仅剩的候选再做全量 SHA-256，避免大文件整盘读两遍。
    constexpr qint64 kHeadBytes = 64 * 1024;
    QHash<QString, QVector<FileEntry>> byHead;
    for (auto it = bySize.begin(); it != bySize.end(); ++it) {
        if (it.value().size() < 2) continue;
        for (const FileEntry& e : it.value()) {
            const QString h = hash::fileSha256Head(e.path, kHeadBytes);
            if (!h.isEmpty()) byHead[QString::number(e.size) + "|" + h].push_back(e);
        }
    }
    if (cb) cb(60);

    QHash<QString, QVector<FileEntry>> byHash;
    for (auto it = byHead.begin(); it != byHead.end(); ++it) {
        if (it.value().size() < 2) continue;
        for (const FileEntry& e : it.value()) {
            QString h = hash::fileSha256(e.path);
            if (!h.isEmpty()) byHash[QString::number(e.size) + "|" + h].push_back(e);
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
