#include "apppanel.h"
#include "filesystemutil.h"
#include "scanner/installedappscanner.h"

#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QDesktopServices>
#include <QUrl>
#include <QApplication>
#include <QClipboard>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <QFileInfo>
#include <utility>

namespace dc {

enum AppColumn { Name = 0, Version = 1, Publisher = 2, Location = 3, Cache = 4, Size = 5, Date = 6 };

AppPanel::AppPanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void AppPanel::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("软件管理", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* hint = new QLabel("枚举本机已安装软件及其安装位置、日志 / 缓存目录线索；不参与自动清理。", this);
    hint->setObjectName("secondary");
    layout->addWidget(hint);

    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolRow = new QHBoxLayout(toolCard);
    toolRow->setContentsMargins(16, 14, 16, 14);
    toolRow->setSpacing(10);

    editSearch_ = new QLineEdit(this);
    editSearch_->setPlaceholderText("按名称 / 发布者筛选…");
    editSearch_->setMinimumWidth(220);

    btnRefresh_ = new QPushButton("刷新", this);
    btnRefresh_->setObjectName("primary");
    btnOpenDir_ = new QPushButton("打开安装目录", this);
    btnCopyPath_ = new QPushButton("复制路径", this);

    toolRow->addWidget(editSearch_, 1);
    toolRow->addWidget(btnRefresh_);
    toolRow->addWidget(btnOpenDir_);
    toolRow->addWidget(btnCopyPath_);
    layout->addWidget(toolCard);

    model_ = new QStandardItemModel(this);
    const QStringList headers = {"名称", "版本", "发布者", "安装位置", "日志/缓存", "占用", "安装日期"};
    model_->setHorizontalHeaderLabels(headers);

    table_ = new QTableView(this);
    table_->setAlternatingRowColors(true);
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->hide();
    table_->setColumnWidth(Name, 180);
    table_->setColumnWidth(Version, 90);
    table_->setColumnWidth(Publisher, 130);
    table_->setColumnWidth(Location, 220);
    table_->setColumnWidth(Cache, 170);
    table_->setColumnWidth(Size, 80);
    table_->setColumnWidth(Date, 100);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(table_);
    layout->addWidget(tableCard, 1);

    statusLabel_ = new QLabel("就绪", this);
    statusLabel_->setObjectName("secondary");
    layout->addWidget(statusLabel_);

    connect(editSearch_, &QLineEdit::textChanged, this, &AppPanel::onSearch);
    connect(btnRefresh_, &QPushButton::clicked, this, &AppPanel::reload);
    connect(btnOpenDir_, &QPushButton::clicked, this, &AppPanel::openInstallDir);
    connect(btnCopyPath_, &QPushButton::clicked, this, &AppPanel::copyPath);
    connect(table_, &QTableView::doubleClicked, this, &AppPanel::openInstallDir);
}

void AppPanel::refreshIfEmpty()
{
    if (!loaded_) reload();
}

void AppPanel::reload()
{
    if (watcher_ && watcher_->isRunning()) return;
    btnRefresh_->setEnabled(false);
    statusLabel_->setText("正在枚举已安装软件…");

    watcher_ = new QFutureWatcher<void>(this);
    connect(watcher_, &QFutureWatcher<void>::finished, this, [this] {
        loaded_ = true;
        btnRefresh_->setEnabled(true);
        fillTable(items_);
        watcher_->deleteLater();
        watcher_ = nullptr;
    });

    QFuture<void> future = QtConcurrent::run([this] {
        InstalledAppScanner scanner;
        QList<ResultItem> out;
        scanner.scan(out, nullptr);
        items_ = std::move(out);
    });
    watcher_->setFuture(future);
}

void AppPanel::onSearch(const QString& text)
{
    const QString kw = text.trimmed().toLower();
    QList<ResultItem> shown;
    for (const ResultItem& it : items_) {
        if (kw.isEmpty()) { shown << it; continue; }
        if (it.entryName.toLower().contains(kw) ||
            it.description.toLower().contains(kw) ||
            it.publisher.toLower().contains(kw) ||
            it.path.toLower().contains(kw) ||
            it.version.toLower().contains(kw)) {
            shown << it;
        }
    }
    fillTable(shown);
}

void AppPanel::fillTable(const QList<ResultItem>& items)
{
    model_->removeRows(0, model_->rowCount());
    for (const ResultItem& it : items) {
        const QString date = it.lastUsed.isValid()
            ? it.lastUsed.toString("yyyy-MM-dd") : QString("—");
        const QStringList row = {
            it.entryName.isEmpty() ? it.description : it.entryName,
            it.version.isEmpty() ? "—" : it.version,
            it.publisher.isEmpty() ? "—" : it.publisher,
            it.path.isEmpty() ? "—" : it.path,
            it.cachePath.isEmpty() ? "—" : it.cachePath,
            fsutil::formatSize(it.sizeBytes),
            date
        };
        QList<QStandardItem*> cells;
        for (const QString& v : row) {
            auto* c = new QStandardItem(v);
            c->setEditable(false);
            cells << c;
        }
        model_->appendRow(cells);
    }
    statusLabel_->setText(QString("共 %1 个软件").arg(items.size()));
}

void AppPanel::openInstallDir()
{
    const int row = table_->currentIndex().row();
    if (row < 0) return;
    const QStandardItem* loc = model_->item(row, Location);
    QString dir = loc ? loc->text() : QString();
    if (dir.isEmpty() || dir == "—") return;
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void AppPanel::copyPath()
{
    const int row = table_->currentIndex().row();
    if (row < 0) return;
    const QStandardItem* loc = model_->item(row, Location);
    const QString path = loc ? loc->text() : QString();
    if (path.isEmpty()) return;
    QApplication::clipboard()->setText(path);
    statusLabel_->setText("已复制路径：" + path);
}

} // namespace dc
