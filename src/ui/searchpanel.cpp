#include "searchpanel.h"
#include "filesystemutil.h"

#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QTableView>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QHeaderView>
#include <QFileInfo>
#include <QDateTime>
#include <QDesktopServices>
#include <QUrl>
#include <QApplication>
#include <QClipboard>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <utility>

namespace dc {

// ---------------- SearchResultModel ----------------

SearchResultModel::SearchResultModel(QObject* parent) : QAbstractTableModel(parent) {}

int SearchResultModel::rowCount(const QModelIndex&) const { return items_.size(); }
int SearchResultModel::columnCount(const QModelIndex&) const { return 5; }

QVariant SearchResultModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() >= items_.size()) return {};
    const indexer::IndexEntry& e = items_[index.row()];

    if (role != Qt::DisplayRole) return {};
    switch (index.column()) {
    case Name:     return e.name;
    case Path:     return e.path;
    case Size:     return e.isDir ? QString("—") : fsutil::formatSize(e.sizeBytes);
    case Modified: return e.modifiedMs > 0
                        ? QDateTime::fromMSecsSinceEpoch(e.modifiedMs).toString("yyyy-MM-dd HH:mm")
                        : QString("—");
    case Kind:     return e.isDir ? "目录" : "文件";
    }
    return {};
}

QVariant SearchResultModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
    case Name:     return "名称";
    case Path:     return "路径";
    case Size:     return "大小";
    case Modified: return "修改时间";
    case Kind:     return "类型";
    }
    return {};
}

void SearchResultModel::setItems(QList<indexer::IndexEntry> items)
{
    beginResetModel();
    items_ = std::move(items);
    endResetModel();
}

void SearchResultModel::clear()
{
    beginResetModel();
    items_.clear();
    endResetModel();
}

indexer::IndexEntry SearchResultModel::entryAt(int row) const
{
    if (row < 0 || row >= items_.size()) return {};
    return items_[row];
}

// ---------------- SearchPanel ----------------

SearchPanel::SearchPanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
    refreshDriveCombo();
}

void SearchPanel::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("文件检索", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* hint = new QLabel("在内存文件名索引上即时搜索；不缓存文件内容，低内存占用、高响应。", this);
    hint->setObjectName("secondary");
    layout->addWidget(hint);

    // 操作条
    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolRow = new QHBoxLayout(toolCard);
    toolRow->setContentsMargins(16, 12, 16, 12);
    toolRow->setSpacing(10);

    editKeyword_ = new QLineEdit(this);
    editKeyword_->setPlaceholderText("搜索文件名，支持 * 与 ? 通配…");
    editKeyword_->setMinimumWidth(260);

    comboDrive_ = new QComboBox(this);
    comboKind_  = new QComboBox(this);
    comboKind_->addItem("全部类型", int(indexer::Kind::Any));
    comboKind_->addItem("文件",     int(indexer::Kind::File));
    comboKind_->addItem("目录",     int(indexer::Kind::Dir));

    comboSort_ = new QComboBox(this);
    comboSort_->addItem("按名称",   int(indexer::SortBy::Name));
    comboSort_->addItem("按大小",   int(indexer::SortBy::Size));
    comboSort_->addItem("按修改时间", int(indexer::SortBy::Modified));

    btnRebuild_  = new QPushButton("重建索引", this);
    btnRebuild_->setObjectName("primary");
    btnOpenDir_  = new QPushButton("打开所在目录", this);
    btnCopyPath_ = new QPushButton("复制路径", this);

    toolRow->addWidget(editKeyword_, 1);
    toolRow->addWidget(comboDrive_);
    toolRow->addWidget(comboKind_);
    toolRow->addWidget(comboSort_);
    toolRow->addWidget(btnRebuild_);
    toolRow->addWidget(btnOpenDir_);
    toolRow->addWidget(btnCopyPath_);
    layout->addWidget(toolCard);

    // 结果表
    model_ = new SearchResultModel(this);
    table_ = new QTableView(this);
    table_->setAlternatingRowColors(true);
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setColumnWidth(SearchResultModel::Name, 220);
    table_->setColumnWidth(SearchResultModel::Path, 360);
    table_->setColumnWidth(SearchResultModel::Size, 90);
    table_->setColumnWidth(SearchResultModel::Modified, 140);
    table_->setColumnWidth(SearchResultModel::Kind, 70);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(0, 0, 0, 0);
    tableCardLayout->addWidget(table_);
    layout->addWidget(tableCard, 1);

    statusLabel_ = new QLabel("就绪", this);
    statusLabel_->setObjectName("secondary");
    layout->addWidget(statusLabel_);

    // 信号
    connect(editKeyword_, &QLineEdit::textChanged, this, &SearchPanel::runSearch);
    connect(comboDrive_,  QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(comboKind_,   QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(comboSort_,   QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(btnRebuild_,  &QPushButton::clicked, this, &SearchPanel::rebuildIndex);
    connect(btnOpenDir_,  &QPushButton::clicked, this, &SearchPanel::openContainingFolder);
    connect(btnCopyPath_, &QPushButton::clicked, this, &SearchPanel::copySelectedPath);
    connect(table_, &QTableView::doubleClicked, this, &SearchPanel::openContainingFolder);
}

void SearchPanel::refreshDriveCombo()
{
    const QStringList roots = fsutil::listScannableRoots();
    QStringList drives;
    for (const QString& r : roots) {
        const QString d = fsutil::driveOf(r);
        if (!d.isEmpty() && !drives.contains(d)) drives << d;
    }
    comboDrive_->blockSignals(true);
    comboDrive_->clear();
    comboDrive_->addItem("全部磁盘", QString());
    for (const QString& d : drives) comboDrive_->addItem(d, d);
    comboDrive_->blockSignals(false);
}

indexer::IndexQuery SearchPanel::currentQuery() const
{
    indexer::IndexQuery q;
    q.drive   = comboDrive_->currentData().toString();
    q.kind    = static_cast<indexer::Kind>(comboKind_->currentData().toInt());
    q.sortBy  = static_cast<indexer::SortBy>(comboSort_->currentData().toInt());
    q.sortAsc = true;
    q.keyword = editKeyword_->text();
    return q;
}

void SearchPanel::rebuildIfEmpty()
{
    if (!indexReady_) rebuildIndex();
}

void SearchPanel::rebuildIndex()
{
    if (rebuildWatcher_ && rebuildWatcher_->isRunning()) return;

    btnRebuild_->setEnabled(false);
    statusLabel_->setText("正在重建索引…");

    const QStringList roots = fsutil::listScannableRoots();
    rebuildWatcher_ = new QFutureWatcher<void>(this);
    connect(rebuildWatcher_, &QFutureWatcher<void>::finished, this, [this] {
        indexReady_ = true;
        btnRebuild_->setEnabled(true);
        const qint64 memMb = index_.estimatedMemoryBytes() / (1024 * 1024);
        statusLabel_->setText(QString("索引就绪：%1 项，估算占用 %2 MB").arg(index_.count()).arg(memMb));
        runSearch();
        rebuildWatcher_->deleteLater();
        rebuildWatcher_ = nullptr;
    });

    QFuture<void> future = QtConcurrent::run([this, roots]() {
        index_.rebuild(roots, nullptr);
    });
    rebuildWatcher_->setFuture(future);
}

void SearchPanel::runSearch()
{
    if (!indexReady_) return;

    const indexer::IndexQuery q = currentQuery();
    if (q.keyword.trimmed().isEmpty()) {
        // 空关键词不一次性渲染全量索引，避免内存与卡顿；提示输入关键词。
        model_->clear();
        statusLabel_->setText(QString("索引就绪，共 %1 项；输入关键词开始检索。").arg(index_.count()));
        return;
    }

    const int kMaxResults = 500;
    const QList<indexer::IndexEntry> hits = index_.search(q, kMaxResults);
    model_->setItems(hits);
    const bool truncated = index_.count() > kMaxResults && hits.size() >= kMaxResults;
    statusLabel_->setText(QString("命中 %1 项%2").arg(hits.size()).arg(truncated ? "（已截断，细化关键词以缩小范围）" : ""));
}

void SearchPanel::openContainingFolder()
{
    const int row = table_->currentIndex().row();
    if (row < 0) return;
    const indexer::IndexEntry e = model_->entryAt(row);
    QString dir = e.isDir ? e.path : QFileInfo(e.path).absolutePath();
    if (dir.isEmpty()) return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void SearchPanel::copySelectedPath()
{
    const int row = table_->currentIndex().row();
    if (row < 0) return;
    const indexer::IndexEntry e = model_->entryAt(row);
    QApplication::clipboard()->setText(e.path);
    statusLabel_->setText("已复制路径：" + e.path);
}

} // namespace dc
