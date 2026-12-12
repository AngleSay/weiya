#include "installedappscanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <qglobal.h>

namespace dc {

void InstalledAppScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QString local = QString::fromLocal8Bit(qgetenv("LOCALAPPDATA"));
    const QStringList bases = {
        "C:\\Program Files", "C:\\Program Files (x86)", local
    };

    int count = 0;
    for (const QString& base : bases) {
        QDir dir(base);
        if (!dir.exists()) continue;
        const QFileInfoList entries =
            dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& fi : entries) {
            if (count >= topN_) break;
            if (!isEnabled(SubCategory::InstalledApp)) break;

            ResultItem item;
            item.category    = Category::InstalledApp;
            item.subCategory = SubCategory::InstalledApp;
            item.path        = fi.absoluteFilePath();
            item.sizeBytes   = fsutil::directorySize(fi.absoluteFilePath());
            item.drive       = fsutil::driveOf(fi.absoluteFilePath());
            item.lastUsed    = fi.lastModified();
            item.description = "已安装软件（目录线索，活跃度取目录修改时间）";
            item.isDirectory = true;
            out.push_back(item);
            ++count;
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
