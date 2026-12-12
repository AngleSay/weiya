#include "filehash.h"

#include <QFile>
#include <QCryptographicHash>
#include <QByteArray>

namespace dc::hash {

QString fileSha256(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) return {};

    QCryptographicHash md(QCryptographicHash::Sha256);
    constexpr qint64 kChunk = 1024 * 1024; // 1 MB
    while (!file.atEnd()) {
        QByteArray chunk = file.read(kChunk);
        if (chunk.isEmpty()) break;
        md.addData(chunk);
    }
    return QString::fromLatin1(md.result().toHex());
}

} // namespace dc::hash
