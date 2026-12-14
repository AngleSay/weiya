#pragma once
#include <QAbstractTableModel>
#include <QColor>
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
    enum Column { Check = 0, Name = 1, Pid = 2, Category = 3, Size = 4, LastUsed = 5, Advice = 6, Path = 7, Desc = 8 };

    explicit ResultModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setItems(const QList<ResultItem>& items);
    void clear();
    void selectAll(bool on);

    QList<ResultItem> selectedItems() const;
    qint64 selectedSize() const;
    qint64 totalSize() const;
    int totalCount() const { return items_.size(); }

    // 按大类 / 子类 / 盘符聚合；driveFilter 为空表示全部磁盘
    QList<PieSlice> slicesByCategory(const QString& driveFilter = {}) const;
    QList<PieSlice> slicesBySubCategory(const QString& driveFilter = {}) const;
    QList<PieSlice> slicesByDrive() const;
    QStringList drives() const;

private:
    QList<ResultItem> items_;
};

} // namespace dc
