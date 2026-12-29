#include "fingerprintcache.h"

namespace dc {

FingerprintCache& FingerprintCache::instance()
{
    static FingerprintCache inst;
    return inst;
}

static bool matches(const FingerprintCache::Entry& e, const QFileInfo& fi)
{
    return e.size == fi.size() && e.mtime == fi.lastModified();
}

const FingerprintCache::Entry* FingerprintCache::lookup(const QFileInfo& fi) const
{
    auto it = map_.constFind(QDir::cleanPath(fi.absoluteFilePath()));
    if (it == map_.constEnd()) return nullptr;
    return matches(it.value(), fi) ? &it.value() : nullptr;
}

void FingerprintCache::putHead(const QFileInfo& fi, const QString& headHash)
{
    const QString key = QDir::cleanPath(fi.absoluteFilePath());
    Entry& e = map_[key];
    e.size = fi.size();
    e.mtime = fi.lastModified();
    e.headHash = headHash;
}

void FingerprintCache::putFull(const QFileInfo& fi, const QString& fullHash)
{
    const QString key = QDir::cleanPath(fi.absoluteFilePath());
    Entry& e = map_[key];
    e.size = fi.size();
    e.mtime = fi.lastModified();
    e.fullHash = fullHash;
}

QString FingerprintCache::headHash(const QFileInfo& fi) const
{
    const Entry* e = lookup(fi);
    return e ? e->headHash : QString();
}

QString FingerprintCache::fullHash(const QFileInfo& fi) const
{
    const Entry* e = lookup(fi);
    return e ? e->fullHash : QString();
}

void FingerprintCache::clear()
{
    map_.clear();
}

} // namespace dc
