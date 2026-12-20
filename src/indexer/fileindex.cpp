#include "fileindex.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QRegularExpression>
#include <algorithm>
#include <stack>
#include <utility>

namespace dc::indexer {

namespace {
// 开发依赖 / 构建产物 / 缓存目录：索引时整体跳过，降低索引体积与检索噪音。
const QStringList kDependencyDirs = {
    "node_modules", "site-packages", "venv", ".venv", "env", "env3",
    "__pycache__", ".git", ".idea", ".vscode", ".gradle", ".m2", ".cache",
    "crashdumps", "crashpad", "logs"
};

bool isDependencyDir(const QString& dirName)
{
    const QString n = dirName.toLower();
    return kDependencyDirs.contains(n);
}
} // namespace

void FileIndex::rebuild(const QStringList& roots, ProgressCb cb)
{
    clear();
    source_ = IndexSource::DirectoryWalk;

    struct Frame { QString dir; int depth; };
    long long visited = 0;

    for (const QString& root : roots) {
        std::stack<Frame> st;
        st.push({root, 0});
        while (!st.empty()) {
            Frame f = st.top();
            st.pop();

            // 跳过系统 / 程序 / 受保护目录，减少噪音与无谓遍历
            if (fsutil::isSystemProtectedDir(f.dir)) continue;

            QDir dir(f.dir);
            const QFileInfoList entries =
                dir.entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot);

            for (const QFileInfo& fi : entries) {
                // 跳过符号链接 / 重解析点，避免链接环与重复计入
                if (fi.isSymLink()) continue;

                const bool isDir = fi.isDir();
                const QString path = fi.absoluteFilePath();
                const QString drive = fsutil::driveOf(path);
                QString ext = fi.suffix().toLower();

                // 依赖 / 缓存目录不入栈，递归阻断其下内容进入索引
                if (isDir && isDependencyDir(fi.fileName())) continue;

                addEntry(path, fi.fileName(), ext,
                         isDir ? 0 : fi.size(),
                         fi.lastModified().toMSecsSinceEpoch(),
                         isDir, drive);

                if (isDir && entries_.size() < kMaxEntries) {
                    st.push({path, f.depth + 1});
                }
            }

            if (++visited % 256 == 0 && cb) cb(qBound(0, static_cast<int>(visited % 100), 99));
        }
    }
    if (cb) cb(100);
}

void FileIndex::addEntry(const QString& path, const QString& name, const QString& ext,
                         qint64 size, qint64 modifiedMs, bool isDir, const QString& drive)
{
    if (entries_.size() >= kMaxEntries) return;  // 条目上限兜底
    IndexEntry e;
    e.path       = path;
    e.name       = name;
    e.ext        = ext;
    e.sizeBytes  = size;
    e.modifiedMs = modifiedMs;
    e.isDir      = isDir;
    e.drive      = drive;
    entries_.push_back(std::move(e));
}

bool FileIndex::passFilter(const IndexEntry& e, const IndexQuery& q) const
{
    if (!q.drive.isEmpty() && e.drive != q.drive) return false;

    if (q.kind == Kind::File && e.isDir) return false;
    if (q.kind == Kind::Dir && !e.isDir) return false;

    if (q.minSize >= 0 && e.sizeBytes < q.minSize) return false;
    if (q.maxSize >= 0 && e.sizeBytes > q.maxSize) return false;

    if (q.fromMs > 0 && e.modifiedMs < q.fromMs) return false;
    if (q.toMs   > 0 && e.modifiedMs > q.toMs)  return false;

    if (!q.exts.isEmpty() && !q.exts.contains(e.ext)) return false;

    return true;
}

bool FileIndex::matchKeyword(const QString& name, const QString& keyword)
{
    const QString kw = keyword.trimmed();
    if (kw.isEmpty()) return true;
    const QString kwl = kw.toLower();

    if (kw.contains(QLatin1Char('*')) || kw.contains(QLatin1Char('?'))) {
        QRegularExpression re = QRegularExpression::fromWildcard(
            kw, Qt::CaseInsensitive, QRegularExpression::UnanchoredWildcardConversion);
        return re.match(name).hasMatch();
    }
    return name.toLower().contains(kwl);
}

QList<IndexEntry> FileIndex::search(const IndexQuery& q, int maxResults) const
{
    QList<IndexEntry> out;
    for (const IndexEntry& e : entries_) {
        if (!passFilter(e, q)) continue;
        if (!matchKeyword(e.name, q.keyword)) continue;
        out.push_back(e);
    }

    // 排序比较：相等返回 false（严格弱序），升/降序只在不等时取方向
    const auto cmp = [&q](const IndexEntry& a, const IndexEntry& b) {
        int c = 0;
        switch (q.sortBy) {
            case SortBy::Name:
                c = QString::compare(a.name, b.name, Qt::CaseInsensitive);
                break;
            case SortBy::Size:
                c = a.sizeBytes < b.sizeBytes ? -1 : (a.sizeBytes > b.sizeBytes ? 1 : 0);
                break;
            case SortBy::Modified:
                c = a.modifiedMs < b.modifiedMs ? -1 : (a.modifiedMs > b.modifiedMs ? 1 : 0);
                break;
        }
        if (c == 0) return false;
        return q.sortAsc ? c < 0 : c > 0;
    };

    // 命中数超过截断上限时只做部分排序，避免对全量结果做无谓的完整排序
    if (maxResults > 0 && out.size() > maxResults) {
        std::partial_sort(out.begin(), out.begin() + maxResults, out.end(), cmp);
        out.erase(out.begin() + maxResults, out.end());
    } else {
        std::sort(out.begin(), out.end(), cmp);
    }
    return out;
}

void FileIndex::clear()
{
    entries_.clear();
    entries_.squeeze();
}

qint64 FileIndex::estimatedMemoryBytes() const
{
    qint64 bytes = static_cast<qint64>(entries_.size()) * static_cast<qint64>(sizeof(IndexEntry));
    for (const IndexEntry& e : entries_) {
        bytes += (e.path.length() + e.name.length() + e.ext.length() + e.drive.length()) * 2;
    }
    return bytes;
}

} // namespace dc::indexer
