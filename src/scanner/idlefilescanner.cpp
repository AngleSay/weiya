#include "idlefilescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <QHash>
#include <QDirIterator>
#include <QSettings>
#include <QRegularExpression>
#include <vector>
#include <algorithm>
#include <stack>

namespace dc {

namespace {

// 收集近期使用线索：Recent 文档快捷方式、跳转列表（AutomaticDestinations）、
// 开始菜单/桌面快捷方式所引用的目标集合；命中其中任一目标则视为仍被引用，不判闲置。
QSet<QString> collectReferencedTargets()
{
    QSet<QString> refs;
    const QString appData = QString::fromLocal8Bit(qgetenv("APPDATA"));
    const QString localApp = QString::fromLocal8Bit(qgetenv("LOCALAPPDATA"));

    auto addLnkTarget = [&](const QString& lnkPath) {
        QFileInfo fi(lnkPath);
        if (!fi.exists()) return;
        // .lnk 是二进制，解析目标需 COM；这里用文件名（去掉扩展名）与原始路径做大小写不敏感兜底匹配。
        const QString stem = fi.completeBaseName().toLower();
        if (!stem.isEmpty()) refs.insert(stem);
    };

    // Recent 目录（.lnk 记录最近打开的文档）
    const QString recentDir = appData + "\\Microsoft\\Windows\\Recent";
    QDirIterator recentIt(recentDir, QStringList{"*.lnk"}, QDir::Files, QDirIterator::NoIteratorFlags);
    while (recentIt.hasNext()) addLnkTarget(recentIt.next());

    // 跳转列表（自定义目的地，含最近/常用条目）
    const QString jumpDir = localApp + "\\Microsoft\\Windows\\Recent\\AutomaticDestinations";
    QDirIterator jumpIt(jumpDir, QDirIterator::NoIteratorFlags);
    while (jumpIt.hasNext()) {
        const QString f = jumpIt.next();
        refs.insert(QFileInfo(f).fileName().toLower());
    }
    return refs;
}

// 判断文件/目录是否被快捷方式或最近记录引用：按路径文件名、父目录名命中线索集。
bool isReferenced(const QString& path, const QSet<QString>& refs)
{
    if (refs.isEmpty()) return false;
    const QFileInfo fi(path);
    if (refs.contains(fi.fileName().toLower())) return true;
    const QString stem = fi.completeBaseName().toLower();
    return !stem.isEmpty() && refs.contains(stem);
}

SubCategory generation(qint64 ageDays, int active, int low, int old)
{
    if (ageDays <= active) return SubCategory::IdleActive;
    if (ageDays <= low)    return SubCategory::IdleLow;
    if (ageDays <= old)    return SubCategory::IdleOld;
    return SubCategory::IdleStale;
}

// 目录级聚合条目：把同一父目录下的闲置文件合并为一条，减少刷屏
struct DirAgg {
    QString  path;
    qint64   size = 0;
    QDateTime lastUsed;
    qint64   ageDays = 0;
    int      count = 0;
};

} // namespace

void IdleFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    const QDateTime now = QDateTime::currentDateTime();
    const QSet<QString> refs = collectReferencedTargets();
    QHash<QString, DirAgg> agg;
    constexpr int kMaxDepth = 8;
    constexpr long long kMaxVisited = 200000;   // 遍历条目封顶，避免异常目录拖慢扫描
    long long visited = 0;

    struct Frame { QString dir; int depth; };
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
                if (fi.size() < minBytes_) continue;
                if (isReferenced(fi.absoluteFilePath(), refs)) continue;

                QDateTime t = fi.lastRead();
                if (!t.isValid()) t = fi.lastModified();
                if (!t.isValid()) continue;

                qint64 age = t.date().daysTo(now.date());
                if (age < 0) age = 0;

                // 聚合到父目录级
                const QString parent = fi.absolutePath();
                DirAgg& a = agg[parent];
                a.path = parent;
                a.size += fi.size();
                ++a.count;
                if (!a.lastUsed.isValid() || t > a.lastUsed) {
                    a.lastUsed = t;
                    a.ageDays = age;
                }
            }
            if (++visited >= kMaxVisited) break;
            if (visited % 200 == 0 && cb) cb(60);
        }
        if (cb) cb(60);
    }

    std::vector<DirAgg> all;
    for (const auto& a : agg) all.push_back(a);

    // 最久未使用优先
    std::sort(all.begin(), all.end(), [](const DirAgg& a, const DirAgg& b) {
        return a.ageDays > b.ageDays;
    });

    const int n = std::min<int>(topN_, all.size());
    for (int i = 0; i < n; ++i) {
        const DirAgg& e = all[i];
        const SubCategory sub = generation(e.ageDays, activeDays_, lowDays_, oldDays_);
        if (!isEnabled(sub)) continue;

        ResultItem item;
        item.category    = Category::IdleFile;
        item.subCategory = sub;
        item.path        = e.path;
        item.sizeBytes   = e.size;
        item.isDirectory = true;
        item.drive       = fsutil::driveOf(e.path);
        item.lastUsed    = e.lastUsed;
        item.description = QString("%1（%2 项，%3 天未使用）")
            .arg(subCategoryName(sub)).arg(e.count).arg(e.ageDays);
        out.push_back(item);
    }
    if (cb) cb(100);
}

} // namespace dc
