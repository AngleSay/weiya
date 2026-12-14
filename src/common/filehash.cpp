#include "filehash.h"

#include <QFile>
#include <QCryptographicHash>
#include <QByteArray>
#include <algorithm>
#include <limits>

namespace dc::hash {

namespace {

QString sha256Stream(QFile& file, qint64 maxBytes)
{
    QCryptographicHash md(QCryptographicHash::Sha256);
    constexpr qint64 kChunk = 1024 * 1024; // 1 MB
    qint64 remaining = maxBytes;
    while (remaining > 0 && !file.atEnd()) {
        const QByteArray chunk = file.read(std::min(kChunk, remaining));
        if (chunk.isEmpty()) break;
        md.addData(chunk);
        remaining -= chunk.size();
    }
    return QString::fromLatin1(md.result().toHex());
}

} // namespace

QString fileSha256(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return sha256Stream(file, std::numeric_limits<qint64>::max());
}

QString fileSha256Head(const QString& path, qint64 maxBytes)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};
    return sha256Stream(file, maxBytes);
}

} // namespace dc::hash
