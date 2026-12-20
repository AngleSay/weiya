#include "profilepanel.h"
#include "resultmodel.h"
#include "checkdelegate.h"
#include "apptheme.h"
#include "theme.h"
#include "filesystemutil.h"
#include "resultitem.h"
#include "scanner/protecteddatascanner.h"

#include <QTableView>
#include <QFrame>
#include <QPushButton>
#include <QLabel>
#include <QWidget>
#include <QSize>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QClipboard>
#include <QApplication>
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QTextStream>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QFutureWatcher>
#include <QtConcurrent>

namespace dc {

ProfilePanel::ProfilePanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void ProfilePanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 22, 24, 18);
    root->setSpacing(14);

    auto* title = new QLabel("个人资料", this);
    title->setObjectName("pageTitle");
    root->addWidget(title);

    hint_ = new QLabel(
        "以下为受保护的个人资料，不会被自动清理；如需删除请手动勾选并确认。", this);
    hint_->setObjectName("secondary");
    hint_->setWordWrap(true);
    root->addWidget(hint_);

    // 工具行（卡片）
    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* tools = new QHBoxLayout(toolCard);
    tools->setContentsMargins(16, 12, 16, 12);
    tools->setSpacing(10);

    btnRefresh_ = new QPushButton("刷新", this);
    btnLocate_  = new QPushButton("定位", this);
    btnOpen_    = new QPushButton("打开所在目录", this);
    btnCopy_    = new QPushButton("复制路径", this);
    btnRemove_  = new QPushButton("删除所选（不可恢复）", this);
    btnExport_  = new QPushButton("导出清单", this);
    btnRemove_->setObjectName("danger");

    tools->addWidget(btnRefresh_);
    tools->addWidget(btnLocate_);
    tools->addWidget(btnOpen_);
    tools->addWidget(btnCopy_);
    tools->addWidget(btnRemove_);
    tools->addStretch(1);
    tools->addWidget(btnExport_);
    root->addWidget(toolCard);

    // 表格（卡片）
    model_ = new ResultModel(this);
    table_ = new QTableView(this);
    table_->setAlternatingRowColors(true);
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setColumnWidth(0, 50);
    table_->setColumnWidth(2, 110);
    table_->setColumnWidth(3, 90);
    table_->setColumnWidth(4, 100);
    table_->setItemDelegateForColumn(ResultModel::Check,
        new CheckDelegate(QColor(ThemeConfig::load().primary()), table_));
    auto* hfProf = table_->horizontalHeader();
    hfProf->setSectionResizeMode(ResultModel::Path, QHeaderView::Stretch);
    hfProf->setSectionResizeMode(ResultModel::Desc, QHeaderView::Stretch);
    // 个人资料页不需要 PID / 建议列
    table_->hideColumn(1);
    table_->hideColumn(5);
    table_->verticalHeader()->setDefaultSectionSize(34);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(table_);

    // 空态引导：无资料条目时展示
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
        emptyBadge->setPixmap(tintedSvgIcon(":/icons/profile.svg", pc, QSize(42, 42)));
    }
    auto* emptyTitle = new QLabel("暂无受保护资料", emptyState_);
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto* emptyHint = new QLabel("点击下方「刷新」扫描本机个人资料线索", emptyState_);
    emptyHint->setObjectName("secondary");
    emptyHint->setAlignment(Qt::AlignCenter);
    auto* emptyRefresh = new QPushButton("刷新", emptyState_);
    emptyRefresh->setObjectName("primary");
    emptyRefresh->setFixedSize(140, 38);
    connect(emptyRefresh, &QPushButton::clicked, this, &ProfilePanel::onRefresh);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyBadge, 0, Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addSpacing(6);
    emptyLayout->addWidget(emptyRefresh, 0, Qt::AlignCenter);
    emptyLayout->addStretch(1);
    tableCardLayout->addWidget(emptyState_, 1);

    root->addWidget(tableCard, 1);

    connect(btnRefresh_, &QPushButton::clicked, this, &ProfilePanel::onRefresh);
    connect(btnLocate_, &QPushButton::clicked, this, &ProfilePanel::onLocate);
    connect(btnOpen_, &QPushButton::clicked, this, &ProfilePanel::onOpen);
    connect(btnCopy_, &QPushButton::clicked, this, &ProfilePanel::onCopyPath);
    connect(btnRemove_, &QPushButton::clicked, this, &ProfilePanel::onRemoveSelected);
    connect(btnExport_, &QPushButton::clicked, this, &ProfilePanel::onExport);
    // 点击整行任意位置即切换该行勾选
    connect(table_, &QTableView::clicked, this, [this](const QModelIndex& idx) {
        if (!idx.isValid()) return;
        const auto cur = static_cast<Qt::CheckState>(
            model_->data(model_->index(idx.row(), ResultModel::Check), Qt::CheckStateRole).toInt());
        const Qt::CheckState next = (cur == Qt::Checked) ? Qt::Unchecked : Qt::Checked;
        model_->setData(model_->index(idx.row(), ResultModel::Check), next, Qt::CheckStateRole);
    });

    onRefresh();
}

QList<ResultItem> ProfilePanel::selectedItems() const
{
    return model_->selectedItems();
}

void ProfilePanel::updateEmptyState()
{
    if (emptyState_ && model_) emptyState_->setVisible(model_->rowCount() == 0);
}

void ProfilePanel::onRefresh()
{
    auto* watcher = new QFutureWatcher<QList<ResultItem>>(this);
    connect(watcher, &QFutureWatcher<QList<ResultItem>>::finished, this, [this, watcher] {
        model_->setItems(watcher->result());
        updateEmptyState();
        watcher->deleteLater();
    });

    QFuture<QList<ResultItem>> future = QtConcurrent::run([]() {
        QList<ResultItem> out;
        ProfileScanner scanner;
        scanner.scan(out, nullptr);
        return out;
    });
    watcher->setFuture(future);
}

void ProfilePanel::onLocate()
{
    const QList<ResultItem> sel = selectedItems();
    if (sel.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "请先勾选要定位的条目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    const QString path = sel.first().path;
#ifdef _WIN32
    QProcess::startDetached("explorer.exe", QStringList{"/select,\"" + path + "\""});
#else
    QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(path).absolutePath()));
#endif
}

void ProfilePanel::onOpen()
{
    const QList<ResultItem> sel = selectedItems();
    if (sel.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "请先勾选要打开的条目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    const QString dir = QFileInfo(sel.first().path).absolutePath();
    QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void ProfilePanel::onCopyPath()
{
    const QList<ResultItem> sel = selectedItems();
    if (sel.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "请先勾选要复制路径的条目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    QApplication::clipboard()->setText(sel.first().path);
}

void ProfilePanel::onRemoveSelected()
{
    const QList<ResultItem> sel = selectedItems();
    if (sel.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "请先勾选要删除的条目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    auto* q = dc::makeMessageBox("warning", this, "确认删除",
        QString("将永久删除勾选的 %1 项个人资料，此操作不可恢复。\n"
                "书签、密码、聊天记录等删除后无法找回，是否继续？")
            .arg(sel.size()));
    const int ret = q->exec();
    delete q;
    if (ret != QMessageBox::Yes) return;

    int ok = 0, fail = 0;
    QStringList failed;
    for (const ResultItem& it : sel) {
        const bool success = it.isDirectory
            ? fsutil::removeDirectoryRecursive(it.path)
            : fsutil::removeFile(it.path);
        if (success) ++ok;
        else { ++fail; failed << it.path; }
    }

    QString msg = QString("成功删除 %1 项，失败 %2 项。").arg(ok).arg(fail);
    if (!failed.isEmpty()) msg += "\n失败项：\n" + failed.join("\n");
    auto* m = dc::makeMessageBox("information", this, "删除完成", msg, QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
    onRefresh();
}

void ProfilePanel::onExport()
{
    if (model_->totalCount() == 0) {
        auto* m = dc::makeMessageBox("information", this, "提示", "当前没有可导出的条目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    const QString file = QFileDialog::getSaveFileName(
        this, "导出个人资料清单", "WeiYa-profile.csv", "CSV 表格 (*.csv)");
    if (file.isEmpty()) return;

    QFile out(file);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        auto* m = dc::makeMessageBox("warning", this, "导出失败", "无法写入所选文件。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    QTextStream ts(&out);
    ts.setEncoding(QStringConverter::Utf8);
    ts << QByteArray("\xEF\xBB\xBF"); // BOM，便于 Excel 正确识别中文

    auto csv = [](const QString& s) {
        QString r = s;
        r.replace("\"", "\"\"");
        return "\"" + r + "\"";
    };

    ts << "类型,名称,路径,大小,修改时间\n";
    for (int row = 0; row < model_->rowCount(); ++row) {
        const QModelIndex cat   = model_->index(row, ResultModel::Category);
        const QModelIndex name  = model_->index(row, ResultModel::Desc);
        const QModelIndex path  = model_->index(row, ResultModel::Path);
        const QModelIndex size  = model_->index(row, ResultModel::Size);
        const QModelIndex last = model_->index(row, ResultModel::LastUsed);
        ts << csv(cat.data().toString()) << ","
           << csv(name.data().toString()) << ","
           << csv(path.data().toString()) << ","
           << csv(size.data().toString()) << ","
           << csv(last.data().toString()) << "\n";
    }
    out.close();

    auto* m = dc::makeMessageBox("information", this, "导出完成", "清单已导出到：\n" + file, QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

} // namespace dc
