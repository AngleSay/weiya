#pragma once
#include <QString>
#include <QStringList>
#include <QtGlobal>

namespace dc::indexer {

// 结果类型过滤
enum class Kind {
    Any,  // 全部
    File, // 仅文件
    Dir   // 仅目录
};

// 排序字段
enum class SortBy {
    Name,     // 按名称
    Size,     // 按占用大小
    Modified  // 按修改时间
};

// 检索查询条件：关键词 + 多维过滤 + 排序。
// 索引在内存中建立，搜索不再二次遍历磁盘，以保证低内存与高响应。
struct IndexQuery {
    QString drive;            // 盘符过滤（如 "C:"），为空表示全部磁盘
    Kind    kind = Kind::Any;
    qint64  minSize = -1;    // 字节下限，-1 不限
    qint64  maxSize = -1;    // 字节上限，-1 不限
    qint64  fromMs  = 0;     // 修改时间下限（msecsSinceEpoch），0 不限
    qint64  toMs    = 0;      // 修改时间上限，0 不限
    QStringList exts;         // 扩展名白名单（小写、不含点），为空不限
    QString keyword;          // 文件名关键词；含 * / ? 时按通配匹配，否则子串包含
    SortBy  sortBy  = SortBy::Name;
    bool    sortAsc = true;
};

} // namespace dc::indexer
