#pragma once
#include <QAbstractTableModel>
#include <QColor>
#include <QHash>
#include <optional>
#include "resultitem.h"

namespace dc {

// 饼图通用切片（与聚合维度解耦）
struct PieSlice {
    QString label;
    QColor  color;
    qint64  sizeBytes = 0;
    int     count = 0;
};

class ResultModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Check = 0, Name = 1, Pid = 2, Category = 3, Size = 4, LastUsed = 5, Advice = 6, Path = 7, Desc = 8, Risk = 9 };

    explicit ResultModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    // 供风险委托读取档位
    static constexpr int RiskRole = Qt::UserRole + 1;

    void setItems(QList<ResultItem> items);
    void clear();
    void selectAll(bool on);

    // 过滤条件：风险档位下拉、关键词、大类过滤
    void setRiskFilter(std::optional<RiskLevel> level);
    void setKeyword(const QString& keyword);
    void setCategoryFilter(std::optional<dc::Category> cat);

    bool isRowVisible(int row) const;
    int  visibleRow(int sourceRow) const;  // 源行 → 可见行，不可见返回 -1
    int  sourceRow(int visibleRow) const;  // 可见行 → 源行

    QList<ResultItem> visibleItems() const;
    QList<ResultItem> selectedItems() const;
    qint64 selectedSize() const;
    qint64 totalSize() const;
    int totalCount() const { return items_.size(); }
    int visibleCount() const { return visibleRows_.size(); }

    // 排序方式
    enum class SortKey { Size, LastUsed, Name, Risk };
    void setSort(SortKey key, bool desc);

    // 按大类 / 子类 / 盘符聚合；driveFilter 为空表示全部磁盘
    QList<PieSlice> slicesByCategory(const QString& driveFilter = {}) const;
    QList<PieSlice> slicesBySubCategory(const QString& driveFilter = {}) const;
    QList<PieSlice> slicesByDrive() const;
    QStringList drives() const;

private:
    void rebuildVisible();
    bool matchesFilter(const ResultItem& it) const;

    QList<ResultItem> items_;
    QList<int> visibleRows_;
    QHash<int, int> sourceToVisible_;  // 源行 → 可见行反查，避免线性查找
    std::optional<RiskLevel> riskFilter_;
    std::optional<dc::Category>   catFilter_;
    QString keyword_;
    QString keywordLower_;
    SortKey sortKey_ = SortKey::Size;
    bool    sortDesc_ = true;
};

} // namespace dc
