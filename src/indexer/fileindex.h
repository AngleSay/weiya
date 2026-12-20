#pragma once
#include <QList>
#include <QString>
#include <QStringList>
#include <functional>
#include <QtGlobal>
#include "indexquery.h"

namespace dc::indexer {

// 单条索引记录。只保存元数据，不缓存文件内容 / 不读取文件头，
// 以此把内存占用压到最低。
struct IndexEntry {
    QString  path;        // 绝对路径
    QString  name;       // 文件名（含扩展名）
    QString  ext;        // 小写扩展名（不含点）
    qint64   sizeBytes = 0;
    qint64   modifiedMs = 0;
    bool     isDir = false;
    QString  drive;      // 所在盘符（如 C:）
};

// 索引数据来源。本期以目录遍历建索引；NTFS MFT 直读 / USN 日志增量
// 作为后续高性能增强预留接口。
enum class IndexSource {
    DirectoryWalk,
    NtfsMft,
    UsnJournal
};

using ProgressCb = std::function<void(int)>;

// 内存文件名索引：后台重建一次，之后搜索全部在内存完成，
// 不二次遍历磁盘，保证低内存与高响应。
class FileIndex {
public:
    FileIndex() = default;

    // 重建索引（应在后台线程调用）。roots 为待扫描根目录列表。
    void rebuild(const QStringList& roots, ProgressCb cb);

    // 按查询条件过滤 + 关键词匹配 + 排序，返回结果快照；maxResults 限制返回条数（0 不限）。
    QList<IndexEntry> search(const IndexQuery& query, int maxResults = 500) const;

    int     count() const { return entries_.size(); }
    bool    isEmpty() const { return entries_.isEmpty(); }
    void    clear();

    // 估算索引占用字节（字符串 + 结构体内存，不含 Qt 容器额外开销）。
    qint64  estimatedMemoryBytes() const;
    IndexSource source() const { return source_; }

private:
    void addEntry(const QString& path, const QString& name, const QString& ext,
                  qint64 size, qint64 modifiedMs, bool isDir, const QString& drive);
    bool passFilter(const IndexEntry& e, const IndexQuery& q) const;
    static bool matchKeyword(const QString& name, const QString& keyword);

    // 索引条目上限兜底：极端全盘扫描避免索引无限膨胀。
    static constexpr int kMaxEntries = 200000;

    QList<IndexEntry> entries_;
    IndexSource source_ = IndexSource::DirectoryWalk;
};

} // namespace dc::indexer
