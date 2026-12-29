#pragma once
#include <QList>
#include <QMap>
#include <QString>
#include "resultitem.h"

namespace dc {

// 目录占用变化：对比上一次与本次扫描在各顶层目录的聚合体量。
struct DirChange {
    enum State { Added, Grew, Shrank, Removed };
    QString  path;
    qint64   prevBytes = 0;
    qint64   curBytes  = 0;
    State    state = Grew;

    qint64 delta() const { return curBytes - prevBytes; }
    static QString stateText(State s);
};

// 目录占用快照：以扫描结果按顶层目录聚合并持久化 JSON，供两次扫描 diff。
class DirSnapshot {
public:
    // 把条目按「盘符:\第一级目录」聚合成 路径 -> 字节数。
    static QMap<QString, qint64> aggregate(const QList<ResultItem>& items);

    static void save(const QMap<QString, qint64>& snapshot);
    static QMap<QString, qint64> load();

    // 对比两份快照，返回有变化的目录（新增 / 增长 / 缩小 / 删除），按绝对变化量降序。
    static QList<DirChange> diff(const QMap<QString, qint64>& prev,
                                 const QMap<QString, qint64>& cur);

private:
    static QString bucketOf(const QString& path);
};

} // namespace dc
