#include "idlefilescanner.h"
#include "filesystemutil.h"

#include <QDirIterator>
#include <QFileInfo>
#include <QDateTime>
#include <vector>
#include <algorithm>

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

    for (const QString& root : roots_) {
        QDirIterator it(root, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            QFileInfo fi = it.fileInfo();
            if (fi.size() < minBytes_) continue;

            // 访问时间优先；不可用时退回修改时间
            QDateTime t = fi.lastRead();
            if (!t.isValid()) t = fi.lastModified();
            if (!t.isValid()) continue;

            qint64 age = now.date().daysTo(t.date());
            if (age < 0) age = 0;

            Entry e;
            e.path = fi.absoluteFilePath();
            e.size = fi.size();
            e.time = t;
            e.ageDays = age;
            all.push_back(e);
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
