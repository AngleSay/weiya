#include "idlefilescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QDateTime>
#include <vector>
#include <algorithm>
#include <stack>

namespace dc {

namespace {

SubCategory generation(qint64 ageDays, int active, int low, int old)
{
    if (ageDays <= active) return SubCategory::IdleActive;
    if (ageDays <= low)    return SubCategory::IdleLow;
    if (ageDays <= old)    return SubCategory::IdleOld;
    return SubCategory::IdleStale;
}

struct Entry {
    QString  path;
    qint64   size = 0;
    QDateTime time;
    qint64   ageDays = 0;
};

} // namespace

void IdleFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    const QDateTime now = QDateTime::currentDateTime();
    std::vector<Entry> all;
    constexpr int kMaxDepth = 8;
    long long visited = 0;

    struct Frame { QString dir; int depth; };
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
                if (fi.size() < minBytes_) continue;

                // 访问时间优先；不可用时退回修改时间
                QDateTime t = fi.lastRead();
                if (!t.isValid()) t = fi.lastModified();
                if (!t.isValid()) continue;

                // 距今天数（now - t），过去时间为正
                qint64 age = t.date().daysTo(now.date());
                if (age < 0) age = 0;

                Entry e;
                e.path = fi.absoluteFilePath();
                e.size = fi.size();
                e.time = t;
                e.ageDays = age;
                all.push_back(e);
            }
            if (++visited % 200 == 0 && cb) cb(60);
        }
        if (cb) cb(60);
    }

    // 最久未使用优先
    std::sort(all.begin(), all.end(), [](const Entry& a, const Entry& b) {
        return a.ageDays > b.ageDays;
    });

    const int n = std::min<int>(topN_, all.size());
    for (int i = 0; i < n; ++i) {
        const Entry& e = all[i];
        const SubCategory sub = generation(e.ageDays, activeDays_, lowDays_, oldDays_);
        if (!isEnabled(sub)) continue;

        ResultItem item;
        item.category    = Category::IdleFile;
        item.subCategory = sub;
        item.path        = e.path;
        item.sizeBytes   = e.size;
        item.drive       = fsutil::driveOf(e.path);
        item.lastUsed    = e.time;
        item.description = QString("%1（%2 天未使用）")
            .arg(subCategoryName(sub))
            .arg(e.ageDays);
        out.push_back(item);
    }
    if (cb) cb(100);
}

} // namespace dc
