#include "searchpanel.h"
#include "apptheme.h"
#include "theme.h"
#include "filesystemutil.h"

#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QTableView>
#include <QLabel>
#include <QWidget>
#include <QSize>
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

    if (role == Qt::ToolTipRole) {
        switch (index.column()) {
        case Name: return e.name;
        case Path: return e.path;
        default:   return {};
        }
    }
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
    comboDrive_->setFixedWidth(130);
    comboKind_  = new QComboBox(this);
    comboKind_->setFixedWidth(120);
    comboKind_->addItem("全部类型", int(indexer::Kind::Any));
    comboKind_->addItem("文件",     int(indexer::Kind::File));
    comboKind_->addItem("目录",     int(indexer::Kind::Dir));

    comboSort_ = new QComboBox(this);
    comboSort_->setFixedWidth(120);
    comboSort_->addItem("按名称",   int(indexer::SortBy::Name));
    comboSort_->addItem("按大小",   int(indexer::SortBy::Size));
    comboSort_->addItem("按修改时间", int(indexer::SortBy::Modified));

    btnRebuild_  = new QPushButton("重建索引", this);
    btnRebuild_->setObjectName("primary");
    btnOpenDir_  = new QPushButton("打开所在目录", this);
    btnCopyPath_ = new QPushButton("复制路径", this);

    toolRow->addWidget(editKeyword_, 1);
    toolRow->addWidget(comboKind_);
    toolRow->addWidget(comboSort_);
    toolRow->addWidget(btnRebuild_);
    toolRow->addWidget(btnOpenDir_);
    toolRow->addWidget(btnCopyPath_);
    layout->addWidget(toolCard);

    // 第二行：大小区间 / 时间区间 / 扩展名过滤
    auto* filterCard = new QFrame;
    filterCard->setObjectName("card");
    auto* filterRow = new QHBoxLayout(filterCard);
    filterRow->setContentsMargins(16, 12, 16, 12);
    filterRow->setSpacing(12);

    auto* sizeLabel = new QLabel("大小", this);
    sizeLabel->setObjectName("secondary");
    sizeLabel->setMinimumWidth(56);
    editMinSize_ = new QLineEdit(this);
    editMinSize_->setPlaceholderText("最小 MB");
    editMinSize_->setMaximumWidth(90);
    auto* tilde = new QLabel("~", this);
    tilde->setObjectName("secondary");
    editMaxSize_ = new QLineEdit(this);
    editMaxSize_->setPlaceholderText("最大 MB");
    editMaxSize_->setMaximumWidth(90);

    auto* ageLabel = new QLabel("修改时间", this);
    ageLabel->setObjectName("secondary");
    ageLabel->setMinimumWidth(56);
    comboAge_ = new QComboBox(this);
    comboAge_->setFixedWidth(120);
    comboAge_->addItem("不限时间");
    comboAge_->addItem("近 7 天");
    comboAge_->addItem("近 30 天");
    comboAge_->addItem("近 90 天");
    comboAge_->addItem("近半年");
    comboAge_->addItem("近一年");

    auto* extLabel = new QLabel("扩展名", this);
    extLabel->setObjectName("secondary");
    extLabel->setMinimumWidth(56);
    editExt_ = new QLineEdit(this);
    editExt_->setPlaceholderText("逗号分隔，如 pdf,docx");
    editExt_->setMinimumWidth(180);

    filterRow->addWidget(comboDrive_);
    filterRow->addSpacing(10);
    filterRow->addWidget(sizeLabel);
    filterRow->addWidget(editMinSize_);
    filterRow->addWidget(tilde);
    filterRow->addWidget(editMaxSize_);
    filterRow->addSpacing(10);
    filterRow->addWidget(ageLabel);
    filterRow->addWidget(comboAge_);
    filterRow->addSpacing(10);
    filterRow->addWidget(extLabel);
    filterRow->addWidget(editExt_, 1);
    layout->addWidget(filterCard);

    // 结果表
    model_ = new SearchResultModel(this);
    table_ = new QTableView(this);
    table_->setAlternatingRowColors(true);
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->hide();
    table_->setColumnWidth(SearchResultModel::Name, 220);
    table_->setColumnWidth(SearchResultModel::Size, 90);
    table_->setColumnWidth(SearchResultModel::Modified, 140);
    table_->setColumnWidth(SearchResultModel::Kind, 70);
    table_->horizontalHeader()->setSectionResizeMode(SearchResultModel::Path, QHeaderView::Stretch);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(table_);

    // 空态引导：无检索结果时展示
    emptyState_ = new QWidget(tableCard);
    emptyState_->setObjectName("emptyState");
    auto* emptyLayout = new QVBoxLayout(emptyState_);
    emptyLayout->setSpacing(10);
    auto* emptyBadge = new QLabel(emptyState_);
    emptyBadge->setFixedSize(96, 96);
    emptyBadge->setAlignment(Qt::AlignCenter);
    {
        const QColor pc(ThemeConfig::load().primary());
        emptyBadge->setStyleSheet(QString(
            "background-color: rgba(%1, %2, %3, 0.10); border-radius: 48px;")
            .arg(pc.red()).arg(pc.green()).arg(pc.blue()));
        emptyBadge->setPixmap(tintedSvgIcon(":/icons/search.svg", pc, QSize(42, 42)));
    }
    auto* emptyTitle = new QLabel("暂无检索结果", emptyState_);
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto* emptyHint = new QLabel("输入关键词或调整筛选条件；索引为空时可先重建索引", emptyState_);
    emptyHint->setObjectName("secondary");
    emptyHint->setAlignment(Qt::AlignCenter);
    auto* emptyRefresh = new QPushButton("重建索引", emptyState_);
    emptyRefresh->setObjectName("primary");
    emptyRefresh->setFixedSize(140, 38);
    connect(emptyRefresh, &QPushButton::clicked, this, &SearchPanel::rebuildIndex);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyBadge, 0, Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addSpacing(6);
    emptyLayout->addWidget(emptyRefresh, 0, Qt::AlignCenter);
    emptyLayout->addStretch(1);
    tableCardLayout->addWidget(emptyState_, 1);

    layout->addWidget(tableCard, 1);

    auto* bottomCard = new QFrame;
    bottomCard->setObjectName("statusCard");
    auto* bottom = new QHBoxLayout(bottomCard);
    bottom->setContentsMargins(14, 8, 14, 8);
    statusLabel_ = new QLabel("就绪", bottomCard);
    statusLabel_->setObjectName("secondary");
    bottom->addWidget(statusLabel_, 1);
    layout->addWidget(bottomCard);

    // 信号
    connect(editKeyword_, &QLineEdit::textChanged, this, &SearchPanel::runSearch);
    connect(comboDrive_,  QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(comboKind_,   QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(comboSort_,   QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(editMinSize_, &QLineEdit::textChanged, this, &SearchPanel::runSearch);
    connect(editMaxSize_, &QLineEdit::textChanged, this, &SearchPanel::runSearch);
    connect(comboAge_,    QOverload<int>::of(&QComboBox::currentIndexChanged), this, &SearchPanel::runSearch);
    connect(editExt_,     &QLineEdit::textChanged, this, &SearchPanel::runSearch);
    connect(btnRebuild_,  &QPushButton::clicked, this, &SearchPanel::rebuildIndex);
    connect(btnOpenDir_,  &QPushButton::clicked, this, &SearchPanel::openContainingFolder);
    connect(btnCopyPath_, &QPushButton::clicked, this, &SearchPanel::copySelectedPath);
    connect(table_, &QTableView::doubleClicked, this, &SearchPanel::openContainingFolder);
    updateEmptyState();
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

    // 大小区间（MB 折算字节）；留空表示不限。
    bool okMin = false, okMax = false;
    const double minMb = editMinSize_->text().toDouble(&okMin);
    if (okMin && minMb > 0) q.minSize = static_cast<qint64>(minMb * 1024 * 1024);
    const double maxMb = editMaxSize_->text().toDouble(&okMax);
    if (okMax && maxMb > 0) q.maxSize = static_cast<qint64>(maxMb * 1024 * 1024);

    // 修改时间区间：近 N 天（0 表示不限）。
    static const int kAgeDays[] = {0, 7, 30, 90, 180, 365};
    const int ageIdx = comboAge_->currentIndex();
    if (ageIdx > 0 && ageIdx < int(sizeof(kAgeDays) / sizeof(kAgeDays[0]))) {
        q.fromMs = QDateTime::currentMSecsSinceEpoch()
                 - static_cast<qint64>(kAgeDays[ageIdx]) * 86400000LL;
    }

    // 扩展名白名单：逗号分隔，去点、转小写。
    const QString extRaw = editExt_->text().trimmed();
    if (!extRaw.isEmpty()) {
        const QStringList parts = extRaw.split(',', Qt::SkipEmptyParts);
        for (const QString& p : parts) {
            QString e = p.trimmed().toLower();
            e.remove('.');
            if (!e.isEmpty()) q.exts << e;
        }
    }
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
        updateEmptyState();
        return;
    }

    const int kMaxResults = 500;
    const QList<indexer::IndexEntry> hits = index_.search(q, kMaxResults);
    model_->setItems(hits);
    const bool truncated = index_.count() > kMaxResults && hits.size() >= kMaxResults;
    statusLabel_->setText(QString("命中 %1 项%2").arg(hits.size()).arg(truncated ? "（已截断，细化关键词以缩小范围）" : ""));
    updateEmptyState();
}

void SearchPanel::updateEmptyState()
{
    if (emptyState_ && model_) emptyState_->setVisible(model_->rowCount() == 0);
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
