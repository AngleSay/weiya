#include "duplicatefilescanner.h"
#include "filehash.h"
#include "filesystemutil.h"
#include "fingerprintcache.h"

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <vector>
#include <stack>

namespace dc {

namespace {

// 原件留存优先级：安装/程序目录 > 文档目录 > 下载 > 桌面；同目录内再按修改时间最新优先。
// 分值越高越应作为原件保留。
int keepPriority(const QString& path)
{
    const QString p = path.toLower();
    if (p.contains("\\program files") || p.contains("\\program files (x86)")
        || p.contains("\\windows\\") || p.contains("\\appdata\\local\\programs\\"))
        return 4;
    if (p.contains("\\documents") || p.contains("\\文档")) return 3;
    if (p.contains("\\downloads") || p.contains("\\下载")) return 2;
    if (p.contains("\\desktop") || p.contains("\\桌面")) return 1;
    return 2; // 其他用户目录按下载级中性处理
}

} // namespace

void DuplicateFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    if (!isEnabled(SubCategory::DuplicateFile)) { if (cb) cb(100); return; }

    struct FileEntry { QString path; qint64 size; };
    struct Frame { QString dir; int depth; };

    constexpr int kMaxDepth = 8;
    constexpr long long kMaxVisited = 200000;   // 遍历条目封顶，避免海量文件目录拖慢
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
                    continue;
                }
                if (fi.size() >= minBytes_) {
                    bySize[fi.size()].push_back({fi.absoluteFilePath(), fi.size()});
                }
            }
            if (++visited >= kMaxVisited) break;
            if (visited % 200 == 0 && cb) cb(30);
        }
    }
    if (cb) cb(30);

    // 2) 按大小组逐组处理：先算头部哈希（64KB）预筛，仅剩候选再做全量 SHA-256；
    //    每组处理完即释放组内哈希，避免三层全局哈希同时驻留抬高峰值内存。
    constexpr qint64 kHeadBytes = 64 * 1024;
    // 单大小组内参与全量 SHA-256 的文件条数封顶：同体积候选过多时只取头部样本，
    // 避免巨型目录里成百上千个同体积小文件逐个全量读盘哈希。
    constexpr int kMaxFullHashPerSize = 64;
    for (auto it = bySize.begin(); it != bySize.end(); ++it) {
        QVector<FileEntry>& group = it.value();
        if (group.size() < 2) continue;
        if (group.size() > kMaxFullHashPerSize) group.resize(kMaxFullHashPerSize);

        QHash<QString, QVector<FileEntry>> byHead;
        FingerprintCache& fp = FingerprintCache::instance();
        for (const FileEntry& e : group) {
            QFileInfo fi(e.path);
            QString h = fp.headHash(fi);
            if (h.isEmpty()) {
                h = hash::fileSha256Head(e.path, kHeadBytes);
                fp.putHead(fi, h);
            }
            if (!h.isEmpty()) byHead[QString::number(e.size) + "|" + h].push_back(e);
        }
        group.clear();  // 组内头部预筛完成，释放文件路径列表

        for (auto hh = byHead.begin(); hh != byHead.end(); ++hh) {
            QVector<FileEntry>& headGroup = hh.value();
            if (headGroup.size() < 2) continue;

            QHash<QString, QVector<FileEntry>> byHash;
            for (const FileEntry& e : headGroup) {
                QFileInfo fi(e.path);
                QString h = fp.fullHash(fi);
                if (h.isEmpty()) {
                    h = hash::fileSha256(e.path);
                    fp.putFull(fi, h);
                }
                if (!h.isEmpty()) byHash[QString::number(e.size) + "|" + h].push_back(e);
            }
            headGroup.clear();

            // 每组按「留存优先级 + 最近修改时间」选出原件，其余列为重复副本。
            for (auto ht = byHash.begin(); ht != byHash.end(); ++ht) {
                QVector<FileEntry>& dup = ht.value();
                if (dup.size() < 2) continue;

                QVector<QFileInfo> info;
                info.reserve(dup.size());
                for (const FileEntry& e : dup) info << QFileInfo(e.path);

                // 选原件：优先级最高；同优先级取修改时间最新。
                int best = 0;
                for (int i = 1; i < dup.size(); ++i) {
                    const int pb = keepPriority(dup[best].path);
                    const int pi = keepPriority(dup[i].path);
                    if (pi > pb) { best = i; continue; }
                    if (pi == pb && info[i].lastModified() > info[best].lastModified()) best = i;
                }

                // 原件（建议保留）：不进可清理列表，仅记录供展示；其余为副本。
                for (int i = 0; i < dup.size(); ++i) {
                    if (i == best) continue;
                    ResultItem item;
                    item.category    = Category::DuplicateFile;
                    item.subCategory = SubCategory::DuplicateFile;
                    item.path        = dup[i].path;
                    item.sizeBytes   = dup[i].size;
                    item.lastUsed    = info[i].lastModified();
                    item.description = "重复副本（建议保留：" + QFileInfo(dup[best].path).fileName() + "）";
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
