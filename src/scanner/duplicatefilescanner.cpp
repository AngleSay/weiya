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

    // 2) 按大小组逐组处理：先算头部哈希（64KB）预筛，仅剩候选再做全量 SHA-256；
    //    每组处理完即释放组内哈希，避免三层全局哈希同时驻留抬高峰值内存。
    constexpr qint64 kHeadBytes = 64 * 1024;
    for (auto it = bySize.begin(); it != bySize.end(); ++it) {
        QVector<FileEntry>& group = it.value();
        if (group.size() < 2) continue;

        QHash<QString, QVector<FileEntry>> byHead;
        for (const FileEntry& e : group) {
            const QString h = hash::fileSha256Head(e.path, kHeadBytes);
            if (!h.isEmpty()) byHead[QString::number(e.size) + "|" + h].push_back(e);
        }
        group.clear();  // 组内头部预筛完成，释放文件路径列表

        for (auto hh = byHead.begin(); hh != byHead.end(); ++hh) {
            QVector<FileEntry>& headGroup = hh.value();
            if (headGroup.size() < 2) continue;

            QHash<QString, QVector<FileEntry>> byHash;
            for (const FileEntry& e : headGroup) {
                QString h = hash::fileSha256(e.path);
                if (!h.isEmpty()) byHash[QString::number(e.size) + "|" + h].push_back(e);
            }
            headGroup.clear();

            // 每组保留第一条作为原件，其余列为重复文件
            for (auto ht = byHash.begin(); ht != byHash.end(); ++ht) {
                const QVector<FileEntry>& dup = ht.value();
                if (dup.size() < 2) continue;
                for (int i = 1; i < dup.size(); ++i) {
                    ResultItem item;
                    item.category    = Category::DuplicateFile;
                    item.subCategory = SubCategory::DuplicateFile;
                    item.path        = dup[i].path;
                    item.sizeBytes   = dup[i].size;
                    item.description = "重复文件";
                    item.isDirectory = false;
                    item.groupKey    = ht.key();
                    out.push_back(item);
                }
            }
        }
        if (cb) cb(80);
    }
    if (cb) cb(100);
}

} // namespace dc
