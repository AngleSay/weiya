#pragma once
#include <QWidget>
#include <QAbstractTableModel>
#include <QList>
#include <QFutureWatcher>
#include "indexer/fileindex.h"
#include "indexer/indexquery.h"

class QLineEdit;
class QComboBox;
class QPushButton;
class QTableView;
class QLabel;
class QWidget;

namespace dc {

// 检索结果模型：名称 / 路径 / 大小 / 修改时间 / 类型
class SearchResultModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { Name = 0, Path = 1, Size = 2, Modified = 3, Kind = 4 };

    explicit SearchResultModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;

    void setItems(QList<indexer::IndexEntry> items);
    void clear();
    indexer::IndexEntry entryAt(int row) const;
    int count() const { return items_.size(); }

private:
    QList<indexer::IndexEntry> items_;
};

// 文件检索页：基于内存索引做即时搜索，支持盘符 / 类型 / 排序过滤。
class SearchPanel : public QWidget {
    Q_OBJECT
public:
    explicit SearchPanel(QWidget* parent = nullptr);

    // 索引为空时在后台重建一次；切到本页时调用。
    void rebuildIfEmpty();

private slots:
    void runSearch();
    void rebuildIndex();
    void openContainingFolder();
    void copySelectedPath();

private:
    void buildUi();
    void updateEmptyState();
    indexer::IndexQuery currentQuery() const;
    void refreshDriveCombo();

    indexer::FileIndex index_;
    SearchResultModel* model_ = nullptr;

    QLineEdit*   editKeyword_  = nullptr;
    QComboBox*   comboDrive_   = nullptr;
    QComboBox*   comboKind_    = nullptr;
    QComboBox*   comboSort_    = nullptr;
    QLineEdit*   editMinSize_  = nullptr;
    QLineEdit*   editMaxSize_  = nullptr;
    QComboBox*   comboAge_     = nullptr;
    QLineEdit*   editExt_      = nullptr;
    QPushButton* btnRebuild_   = nullptr;
    QPushButton* btnOpenDir_   = nullptr;
    QPushButton* btnCopyPath_  = nullptr;
    QTableView*  table_        = nullptr;
    QLabel*      statusLabel_  = nullptr;
    QWidget*     emptyState_   = nullptr;
    QFutureWatcher<void>* rebuildWatcher_ = nullptr;

    bool indexReady_ = false;
};

} // namespace dc
