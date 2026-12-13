#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QFileInfoList>
#include <QDirIterator>

#ifdef _WIN32
#include <windows.h>
#endif

namespace dc::fsutil {

QString formatSize(qint64 bytes)
{
    if (bytes < 0) return "0 B";
    constexpr double KB = 1024.0;
    double v = static_cast<double>(bytes);
    QStringList units = {"B", "KB", "MB", "GB", "TB"};
    int u = 0;
    while (v >= KB && u < units.size() - 1) {
        v /= KB;
        ++u;
    }
    return QString("%1 %2").arg(v, 0, 'f', u == 0 ? 0 : 1).arg(units[u]);
}

qint64 directorySize(const QString& path)
{
    QFileInfo fi(path);
    if (!fi.exists()) return -1;
    if (fi.isFile()) return fi.size();

    qint64 total = 0;
    QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        total += it.fileInfo().size();
    }
    return total;
}

bool isEmptyDirectory(const QString& path)
{
    QDir dir(path);
    if (!dir.exists()) return false;
    return dir.entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty();
}

bool removeDirectoryRecursive(const QString& path)
{
    QDir dir(path);
    if (!dir.exists()) return true;
    return dir.removeRecursively();
}

bool removeFile(const QString& path)
{
    return QFile::remove(path);
}

bool existsReadable(const QString& path)
{
    QFileInfo fi(path);
    return fi.exists() && fi.isReadable();
}

QString driveOf(const QString& path)
{
#ifdef _WIN32
    if (path.size() >= 2 && path.at(1) == QLatin1Char(':')) {
        return path.left(2).toUpper();
    }
    return "其他";
#else
    Q_UNUSED(path);
    return "/";
#endif
}

QStringList listScannableRoots()
{
    QStringList roots;
#ifdef _WIN32
    for (char c = 'A'; c <= 'Z'; ++c) {
        QString drive = QString("%1:/").arg(c);
        if (QFileInfo::exists(drive)) {
            roots << drive;
        }
    }
#else
    roots << "/";
#endif
    return roots;
}

bool isSystemProtectedDir(const QString& path)
{
#ifdef _WIN32
    const QString p = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath()).toUpper();
    static const QStringList protectedPrefix = {
        "C:\\WINDOWS",
        "C:\\PROGRAM FILES",
        "C:\\PROGRAM FILES (X86)",
        "C:\\PROGRAMDATA",
        "C:\\$RECYCLE.BIN",
        "C:\\SYSTEM VOLUME INFORMATION",
    };
    for (const QString& pre : protectedPrefix) {
        if (p == pre || p.startsWith(pre + QDir::separator())) return true;
    }
#endif
    return false;
}

bool isKnownShellDir(const QString& path)
{
#ifdef _WIN32
    const QString p = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
    const QStringList parts = p.split(QDir::separator(), Qt::SkipEmptyParts);
    if (parts.size() < 2) return false;

    bool underUsers = false;
    for (const QString& seg : parts) {
        if (seg.compare("Users", Qt::CaseInsensitive) == 0) { underUsers = true; break; }
    }
    const bool underPublic =
        p.contains("\\Public\\", Qt::CaseInsensitive) ||
        p.endsWith("\\Public", Qt::CaseInsensitive);
    if (!underUsers && !underPublic) return false;

    static const QStringList shellNames = {
        "desktop", "documents", "downloads", "pictures", "music", "videos",
        "favorites", "links", "saved games", "contacts", "searches",
        "3d objects", "onedrive"
    };
    const QString leaf = parts.last().toLower();
    return shellNames.contains(leaf);
#else
    Q_UNUSED(path);
    return false;
#endif
}

} // namespace dc::fsutil
