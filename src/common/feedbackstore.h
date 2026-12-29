#pragma once

#include <QString>
#include <QSet>

namespace dc {

// 用户反馈沉淀库：记录用户手动「保留」与「删除」的条目（按规范化路径或可执行名），
// 后续同类条目在评分/选区时据此升权（保留→更谨慎）或降权（已删→同类可再生）。
// 仅本地持久化，不上传。
class FeedbackStore {
public:
    enum Action { Keep, Remove };

    // 记录一条反馈：保留 / 删除。
    static void record(const QString& key, Action action);

    // 该条目累计被手动保留的次数（越高越不应自动清理）。
    static int keepVotes(const QString& key);
    // 该条目累计被手动删除的次数（越高越可视为可再生）。
    static int removeVotes(const QString& key);

    // 命中保留反馈 → 必要性评分上调；命中删除反馈 → 下调。返回分值修正（可正可负）。
    static int scoreAdjustment(const QString& key);

    // 是否已被用户手动保留（用于默认不勾选 / 提高风险档）。
    static bool isKept(const QString& key);

private:
    static QString filePath();
    static QHash<QString, QPair<int, int>> load(); // key -> (keepVotes, removeVotes)
    static void save(const QHash<QString, QPair<int, int>>& data);
};

} // namespace dc
