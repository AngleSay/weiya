#pragma once
#include <QStringList>
#include <QList>
#include <QSet>
#include <functional>
#include "resultitem.h"

namespace dc {

// 进度回调：0..100
using ProgressCb = std::function<void(int)>;

class BaseScanner {
public:
    BaseScanner() = default;
    virtual ~BaseScanner() = default;

    void setRoots(const QStringList& roots) { roots_ = roots; }

    // 启用的细分类集合；空集合表示全部启用
    void setEnabledSubs(QSet<SubCategory> subs) { enabledSubs_ = std::move(subs); }

    bool isEnabled(SubCategory sub) const {
        return enabledSubs_.isEmpty() || enabledSubs_.contains(sub);
    }

    // 执行扫描，结果追加到 out
    virtual void scan(QList<ResultItem>& out, ProgressCb cb) = 0;

protected:
    QStringList roots_;
    QSet<SubCategory> enabledSubs_;
};

} // namespace dc
