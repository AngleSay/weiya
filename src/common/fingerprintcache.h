#pragma once

#include <QString>
#include <QHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>

namespace dc {

// 文件指纹缓存：按 (路径, size, mtime) 快照缓存内容哈希；未变化的文件不重复读盘哈希。
// 增量扫描：mtime 或 size 变化才重算哈希，否则直接复用上次结果。进程内缓存，不落盘（避免跨版本脏数据）。
class FingerprintCache {
public:
    struct Entry {
        qint64    size = 0;
        QDateTime mtime;
        QString   headHash;
        QString   fullHash;
    };

    static FingerprintCache& instance();

    // 命中快照（size/mtime 一致）时返回缓存条目指针；否则返回 nullptr。
    const Entry* lookup(const QFileInfo& fi) const;

    // 写入头部哈希；fullHash 为空表示尚未算全量。
    void putHead(const QFileInfo& fi, const QString& headHash);
    void putFull(const QFileInfo& fi, const QString& fullHash);

    QString headHash(const QFileInfo& fi) const;
    QString fullHash(const QFileInfo& fi) const;

    void clear();

private:
    FingerprintCache() = default;
    QHash<QString, Entry> map_;
};

} // namespace dc
