#include "apppanel.h"
#include "apptheme.h"
#include "theme.h"
#include "filesystemutil.h"
#include "scanner/installedappscanner.h"
#include "cleaner/uninstaller.h"
#include "cleaner/cleaner.h"

#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QLabel>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QWidget>
#include <QHeaderView>
#include <QStandardItemModel>
#include <QDesktopServices>
#include <QUrl>
#include <QApplication>
#include <QClipboard>
#include <QMessageBox>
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
    toolRow->setContentsMargins(16, 12, 16, 12);
    toolRow->setSpacing(10);

    editSearch_ = new QLineEdit(this);
    editSearch_->setPlaceholderText("按名称 / 发布者筛选…");
    editSearch_->setMinimumWidth(220);

    btnRefresh_ = new QPushButton("刷新", this);
    btnRefresh_->setObjectName("primary");
    btnOpenDir_ = new QPushButton("打开安装目录", this);
    btnCopyPath_ = new QPushButton("复制路径", this);
    btnUninstall_ = new QPushButton("卸载", this);
    btnUninstall_->setObjectName("danger");
    btnBatchUninstall_ = new QPushButton("批量卸载", this);
    btnBatchUninstall_->setObjectName("danger");

    toolRow->addWidget(editSearch_, 1);
    toolRow->addWidget(btnRefresh_);
    toolRow->addWidget(btnOpenDir_);
    toolRow->addWidget(btnCopyPath_);
    toolRow->addWidget(btnUninstall_);
    toolRow->addWidget(btnBatchUninstall_);
    layout->addWidget(toolCard);

    model_ = new QStandardItemModel(this);
    const QStringList headers = {"名称", "版本", "发布者", "安装位置", "日志/缓存", "占用", "安装日期"};
    model_->setHorizontalHeaderLabels(headers);

    table_ = new QTableView(this);
    table_->setAlternatingRowColors(true);
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->verticalHeader()->hide();
    table_->setColumnWidth(Name, 180);
    table_->setColumnWidth(Version, 90);
    table_->setColumnWidth(Publisher, 130);
    table_->setColumnWidth(Size, 80);
    table_->setColumnWidth(Date, 100);
    auto* hfApp = table_->horizontalHeader();
    hfApp->setSectionResizeMode(Location, QHeaderView::Stretch);
    hfApp->setSectionResizeMode(Cache, QHeaderView::Stretch);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(table_);

    // 空态引导：无软件数据时展示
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
        emptyBadge->setPixmap(tintedSvgIcon(":/icons/app.svg", pc, QSize(42, 42)));
    }
    auto* emptyTitle = new QLabel("暂无已安装软件", emptyState_);
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto* emptyHint = new QLabel("点击下方「刷新」枚举本机已安装软件", emptyState_);
    emptyHint->setObjectName("secondary");
    emptyHint->setAlignment(Qt::AlignCenter);
    auto* emptyRefresh = new QPushButton("刷新", emptyState_);
    emptyRefresh->setObjectName("primary");
    emptyRefresh->setFixedSize(140, 38);
    connect(emptyRefresh, &QPushButton::clicked, this, &AppPanel::reload);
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

    connect(editSearch_, &QLineEdit::textChanged, this, &AppPanel::onSearch);
    connect(btnRefresh_, &QPushButton::clicked, this, &AppPanel::reload);
    connect(btnOpenDir_, &QPushButton::clicked, this, &AppPanel::openInstallDir);
    connect(btnCopyPath_, &QPushButton::clicked, this, &AppPanel::copyPath);
    connect(btnUninstall_, &QPushButton::clicked, this, &AppPanel::onUninstall);
    connect(btnBatchUninstall_, &QPushButton::clicked, this, &AppPanel::onBatchUninstall);
    connect(table_, &QTableView::doubleClicked, this, &AppPanel::openInstallDir);
    updateEmptyState();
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
    // 大占用排行：按占用体量降序，便于优先处理占空间大的软件。
    QList<ResultItem> sorted = items;
    std::sort(sorted.begin(), sorted.end(), [](const ResultItem& a, const ResultItem& b) {
        return a.sizeBytes > b.sizeBytes;
    });
    shownItems_ = sorted;
    model_->removeRows(0, model_->rowCount());
    for (const ResultItem& it : sorted) {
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
        for (int i = 0; i < row.size(); ++i) {
            auto* c = new QStandardItem(row[i]);
            c->setEditable(false);
            c->setToolTip(row[i]);
            cells << c;
        }
        model_->appendRow(cells);
    }
    statusLabel_->setText(QString("共 %1 个软件").arg(items.size()));
    updateEmptyState();
}

void AppPanel::updateEmptyState()
{
    if (emptyState_ && model_) emptyState_->setVisible(model_->rowCount() == 0);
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

void AppPanel::onUninstall()
{
    const int row = table_->currentIndex().row();
    if (row < 0 || row >= shownItems_.size()) {
        auto* m = dc::makeMessageBox("information", this, "卸载软件", "请先在列表中选中一个软件。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    const ResultItem app = shownItems_.at(row);
    if (app.uninstallCmd.trimmed().isEmpty()) {
        auto* m = dc::makeMessageBox("warning", this, "无法卸载",
            "该软件未提供官方卸载命令，可能为绿色软件或系统组件，可手动定位安装目录删除。",
            QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    auto* q1 = dc::makeMessageBox("question", this, "卸载软件",
        QString("即将调用「%1」的官方卸载向导。\n\n"
                "请在向导中按提示完成卸载，本工具不会直接删除程序文件。\n\n"
                "是否现在启动卸载向导？").arg(app.entryName));
    const auto r1 = q1->exec();
    delete q1;
    if (r1 != QMessageBox::Yes) return;

    Uninstaller uninstaller;
    if (!uninstaller.runOfficialUninstall(app)) {
        auto* m = dc::makeMessageBox("warning", this, "启动失败", "未能启动官方卸载器，请检查软件是否已被删除。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    statusLabel_->setText("已启动卸载向导：" + app.entryName);

    auto* q2 = dc::makeMessageBox("question", this, "清理残留",
        "在向导中完成卸载后，回到本窗口点击「是」，即可清理该软件的残留项：\n"
        "注册表卸载项、缓存/配置目录、开始菜单快捷方式、开机启动项。\n\n"
        "个人文档、桌面、下载、图片等目录不受影响。");
    const auto r2 = q2->exec();
    delete q2;
    if (r2 != QMessageBox::Yes) return;

    const CleanReport report = uninstaller.purgeResidual(app);
    QString msg = QString("残留清理完成：成功 %1 项").arg(report.success);
    if (report.failed > 0) msg += QString("，失败 %1 项").arg(report.failed);
    if (report.freedBytes > 0) msg += QString("，释放 %1").arg(fsutil::formatSize(report.freedBytes));

    if (report.failed > 0) {
        auto* m = dc::makeMessageBox("warning", this, "清理残留", msg + "\n\n部分项目被占用或受保护，可稍后重试。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
    } else {
        auto* m = dc::makeMessageBox("information", this, "清理残留", msg, QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
    }
    reload();
}

void AppPanel::onBatchUninstall()
{
    const QModelIndexList rows = table_->selectionModel()->selectedRows();
    QList<ResultItem> apps;
    for (const QModelIndex& idx : rows) {
        if (idx.row() >= 0 && idx.row() < shownItems_.size()) apps << shownItems_.at(idx.row());
    }
    if (apps.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "批量卸载", "请先按住 Ctrl / Shift 多选要卸载的软件。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    QStringList names;
    for (const ResultItem& a : apps) names << a.entryName;
    auto* q = dc::makeMessageBox("question", this, "批量卸载",
        QString("将依次调用 %1 个软件的官方卸载向导：\n%2\n\n请在各向导中按提示完成，本工具不直接删除程序文件。是否继续？")
            .arg(apps.size()).arg(names.join("\n")),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (q->exec() != QMessageBox::Yes) { delete q; return; }
    delete q;

    Uninstaller uninstaller;
    int started = 0, noCmd = 0;
    for (const ResultItem& app : apps) {
        if (app.uninstallCmd.trimmed().isEmpty()) { ++noCmd; continue; }
        if (uninstaller.runOfficialUninstall(app)) ++started;
    }
    QString msg = QString("已启动 %1 个卸载向导").arg(started);
    if (noCmd > 0) msg += QString("；%1 个无官方卸载命令，已跳过").arg(noCmd);
    auto* m = dc::makeMessageBox("information", this, "批量卸载", msg, QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
    reload();
}

} // namespace dc
