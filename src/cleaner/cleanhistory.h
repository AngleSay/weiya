#pragma once
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QString>
#include "cleaner.h"
#include "resultitem.h"

namespace dc {

// 单次清理历史记录
struct CleanHistoryEntry {
    QDateTime time;
    int       itemCount  = 0;
    int       success    = 0;
    int       failed     = 0;
    qint64    freedBytes = 0;
    // 细分类 → 条目数
    QMap<QString, int> bySub;
};

// 清理历史持久化：JSON 存于用户目录 AppData/Roaming/WeiYa/clean-history.json，
// 最多保留 kMaxEntries 条，超出丢弃最旧记录。
class CleanHistory {
public:
    static constexpr int kMaxEntries = 200;

    static void append(const CleanReport& report, const QList<ResultItem>& items);
    static QList<CleanHistoryEntry> load();
    static bool clear();
    static QString filePath();
};

} // namespace dc
