#include "privacytracescanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <qglobal.h>

namespace dc {

#ifdef _WIN32
namespace {

QString env(const QString& key)
{
    return QString::fromLocal8Bit(qgetenv(key.toLocal8Bit()));
}

} // namespace
#endif

void PrivacyTraceScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QString appData = env("APPDATA");
    QDir recent(appData + "\\Microsoft\\Windows\\Recent");
    if (recent.exists()) {
        const QFileInfoList links =
            recent.entryInfoList(QStringList{"*.lnk"}, QDir::Files);
        for (const QFileInfo& lnk : links) {
            ResultItem item;
            item.category    = Category::JunkFile;
            item.subCategory = SubCategory::PrivacyTrace;
            item.path        = lnk.absoluteFilePath();
            item.sizeBytes   = lnk.size();
            item.drive       = fsutil::driveOf(lnk.absoluteFilePath());
            item.lastUsed    = lnk.lastModified();
            item.entryName   = lnk.completeBaseName();
            item.advice      = Advice::Caution;
            item.description = "最近打开的文档痕迹";
            out.push_back(item);
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
