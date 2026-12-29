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

    // 树表分组：分组行（按细分类聚合）+ 组内条目行。
    // 行类型角色：1 = 分组头，0 = 普通条目。
    static constexpr int RowTypeRole = Qt::UserRole + 10;
    static constexpr int GroupSizeRole = Qt::UserRole + 11;  // 分组头聚合体量

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QModelIndex parent(const QModelIndex& index) const override;
    QModelIndex index(int row, int column, const QModelIndex& parent = {}) const override;
    bool hasChildren(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    // 供风险委托读取档位
    static constexpr int RiskRole = Qt::UserRole + 1;
    static constexpr int SizeRole = Qt::UserRole + 2;   // 原始字节数（占用条绘制）
    static constexpr int SizeMaxRole = Qt::UserRole + 3; // 当前可见集最大字节数（占用条归一化）
    static constexpr int GroupCollapsedRole = Qt::UserRole + 4; // 分组头是否收起

    void setItems(QList<ResultItem> items);
    void clear();
    void selectAll(bool on);

    // 可见集（过滤 / 排序 / 关键词）发生变化时发出；驱动概览卡、健康分、饼图等刷新。
    Q_SIGNAL void visibleChanged();

    // 智能推荐选区：勾选所有 Safe 档可再生缓存；Locked 不可勾，Caution 保持未勾。
    // 返回推荐集条目数与可释放大小。
    struct RecommendResult { int count = 0; qint64 bytes = 0; };
    RecommendResult selectRecommended();
    // 反馈库沉淀键：可执行名/条目名优先，退回规范路径；同类条目共享反馈。
    static QString feedbackKeyOf(const ResultItem& item);

    // 过滤条件：风险档位下拉、关键词、大类过滤
    void setRiskFilter(std::optional<RiskLevel> level);
    void setKeyword(const QString& keyword);
    void setCategoryFilter(std::optional<dc::Category> cat);

    bool isRowVisible(int row) const;
    int  visibleRow(int sourceRow) const;  // 源行 → 可见行，不可见返回 -1
    int  sourceRow(int visibleRow) const;  // 可见行 → 源行

    // 树表：可见行布局（分组头索引 + 组内条目源行）。
    struct GroupRow {
        SubCategory sub;
        QString label;
        qint64 sizeBytes = 0;
        int count = 0;
        QList<int> sourceRows;  // 组内条目源行
    };
    QList<GroupRow> groups_;
    // 可见行 → 条目源行（分组头行为 -1）；可见行 → 所属分组序号。
    QList<int> flatSource_;
    QList<int> flatGroup_;

    // 可见行 → 条目源行（分组头行为 -1）
    int leafSourceRow(int visibleRow) const;
    // 切换某分组展开 / 收起；返回分组序号，-1 表示无。
    int toggleGroup(int visibleRow);
    QSet<int> collapsedGroups_;  // 收起的分组序号

    QList<ResultItem> visibleItems() const;
    QList<ResultItem> selectedItems() const;
    const QList<ResultItem>& itemsConst() const { return items_; }
    qint64 selectedSize() const;
    qint64 totalSize() const;
    int totalCount() const { return items_.size(); }
    int visibleCount() const { return visibleRows_.size(); }

    // 排序方式
    enum class SortKey { Size, LastUsed, Name, Risk, Necessity };
    void setSort(SortKey key, bool desc);

    // 按大类 / 子类 / 盘符聚合；driveFilter 为空表示全部磁盘
    QList<PieSlice> slicesByCategory(const QString& driveFilter = {}) const;
    QList<PieSlice> slicesBySubCategory(const QString& driveFilter = {}) const;
    QList<PieSlice> slicesByDrive() const;
    QList<PieSlice> slicesByPublisher(const QString& driveFilter = {}) const;
    // 按 MangoDisk 风格 8 个深清理分组聚合（名称/颜色取自 cleangroups）。
    QList<PieSlice> slicesByGroup() const;
    QStringList drives() const;

private:
    void rebuildVisible();
    bool matchesFilter(const ResultItem& it) const;
    // 按细分类把当前可见条目组织成分组行，并应用收起状态。
    void rebuildGroups();

    QList<ResultItem> items_;
    QList<int> visibleRows_;
    QHash<int, int> sourceToVisible_;  // 源行 → 可见行反查，避免线性查找
    qint64 maxVisibleSize_ = 0;       // 当前可见集最大字节数（占用条归一化）
    std::optional<RiskLevel> riskFilter_;
    std::optional<dc::Category>   catFilter_;
    QString keyword_;
    QString keywordLower_;
    SortKey sortKey_ = SortKey::Size;
    bool    sortDesc_ = true;
};

} // namespace dc
