#include "mainwindow.h"
#include "resultmodel.h"
#include "profilepanel.h"
#include "piechartwidget.h"
#include "filesystemutil.h"
#include "systeminfo.h"
#include "cleaner/cleaner.h"

#include "scanner/basescanner.h"
#include "scanner/emptyfolderscanner.h"
#include "scanner/junkfilescanner.h"
#include "scanner/largefilescanner.h"
#include "scanner/duplicatefilescanner.h"
#include "scanner/idlefilescanner.h"
#include "scanner/installedappscanner.h"
#include "scanner/processscanner.h"
#include "scanner/startupscanner.h"
#include "scanner/shortcutscanner.h"
#include "scanner/chatcachescanner.h"
#include "scanner/regorphanscanner.h"
#include "scanner/privacytracescanner.h"

#include <QCheckBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QTableView>
#include <QComboBox>
#include <QFrame>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QSplitter>
#include <QMessageBox>
#include <QHeaderView>
#include <QDateTime>
#include <QFutureWatcher>
#include <QtConcurrent>

namespace dc {

// 细分类展示顺序与默认勾选
static const struct SubEntry {
    SubCategory sub;
    bool defaultOn;
} kSubEntries[] = {
    {SubCategory::EmptyFolder,    true},
    {SubCategory::TempFile,       true},
    {SubCategory::Prefetch,       true},
    {SubCategory::LogFile,        true},
    {SubCategory::CrashDump,      true},
    {SubCategory::Thumbnail,      true},
    {SubCategory::RecycleBin,     true},
    {SubCategory::BrowserChrome,  true},
    {SubCategory::BrowserEdge,   true},
    {SubCategory::UpdateCache,    true},
    {SubCategory::DevCache,       true},
    {SubCategory::BrokenShortcut, true},
    {SubCategory::ChatCache,      true},
    {SubCategory::SiteData,       true},
    {SubCategory::RegOrphan,     false},
    {SubCategory::PrivacyTrace,   false},
    {SubCategory::LargeFile,      false},
    {SubCategory::DuplicateFile,  false},
    {SubCategory::IdleActive,      false},
    {SubCategory::IdleLow,         false},
    {SubCategory::IdleOld,         true},
    {SubCategory::IdleStale,      true},
    {SubCategory::InstalledApp,   false},
    {SubCategory::ProcAgent,       true},
    {SubCategory::ProcSystem,     false},
    {SubCategory::ProcUser,       false},
    {SubCategory::StartupReg,     true},
    {SubCategory::StartupFolder,  true},
};

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    buildUi();
    setWindowTitle("C/D 盘垃圾清理工具");
    resize(1280, 800);
}

void MainWindow::buildUi()
{
    auto* cleanTab = new QWidget(this);
    auto* root = new QVBoxLayout(cleanTab);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(14);

    // ---- 系统与机型信息（系统版本 / 品牌厂商 / 架构） ----
    sysInfoLabel = new QLabel(this);
    sysInfoLabel->setObjectName("secondary");
    {
        const sysinfo::SysInfo info = sysinfo::collect();
        const QString machine = info.model.isEmpty()
            ? info.manufacturer
            : info.manufacturer + " " + info.model;
        sysInfoLabel->setText(
            QString("系统：%1    机型：%2（%3）    架构：%4")
                .arg(info.osCaption, machine, info.vendor, info.arch));
    }
    root->addWidget(sysInfoLabel);

    // ---- 卡片：扫描范围（细分类勾选） ----
    auto* scopeCard = new QFrame;
    scopeCard->setObjectName("card");
    auto* scopeLayout = new QVBoxLayout(scopeCard);
    scopeLayout->setContentsMargins(16, 14, 16, 14);
    scopeLayout->setSpacing(12);

    auto* scopeTitle = new QLabel("扫描范围", this);
    scopeTitle->setObjectName("cardTitle");
    scopeLayout->addWidget(scopeTitle);

    auto* grid = new QGridLayout;
    grid->setSpacing(10);
    int col = 0;
    for (const SubEntry& entry : kSubEntries) {
        auto* chk = new QCheckBox(subCategoryName(entry.sub), this);
        chk->setChecked(entry.defaultOn);
        subChecks_[entry.sub] = chk;
        grid->addWidget(chk, 0, col++);
    }
    scopeLayout->addLayout(grid);
    root->addWidget(scopeCard);

    // ---- 卡片：工具行（维度 / 磁盘 + 进程操作 + 防护） ----
    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolRow = new QHBoxLayout(toolCard);
    toolRow->setContentsMargins(16, 12, 16, 12);
    toolRow->setSpacing(10);

    comboDim = new QComboBox(this);
    comboDim->addItem("按大类");
    comboDim->addItem("按子类");
    comboDim->addItem("按磁盘");
    comboDrive = new QComboBox(this);
    comboDrive->addItem("全部磁盘");

    btnScan      = new QPushButton("开始扫描", this);
    btnScan->setObjectName("primary");
    btnClean     = new QPushButton("清理所选", this);
    btnKill      = new QPushButton("结束进程", this);
    btnDisable   = new QPushButton("禁用启动项", this);
    btnSelectAll = new QPushButton("全选/取消", this);
    chkGuard     = new QCheckBox("实时防护", this);
    progress     = new QProgressBar(this);
    progress->setRange(0, 100);
    btnClean->setEnabled(false);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);

    auto* dimLabel = new QLabel("分布图", this);
    dimLabel->setObjectName("secondary");

    toolRow->addWidget(dimLabel);
    toolRow->addWidget(comboDim);
    toolRow->addWidget(comboDrive);
    toolRow->addSpacing(12);
    toolRow->addWidget(btnScan);
    toolRow->addWidget(btnClean);
    toolRow->addWidget(btnKill);
    toolRow->addWidget(btnDisable);
    toolRow->addWidget(btnSelectAll);
    toolRow->addWidget(chkGuard);
    toolRow->addWidget(progress, 1);
    root->addWidget(toolCard);

    // ---- 结果表格 + 分布图（各包一张白卡片） ----
    model_ = new ResultModel(this);
    table = new QTableView(this);
    table->setModel(model_);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setColumnWidth(0, 50);
    table->setColumnWidth(1, 70);
    table->setColumnWidth(2, 100);
    table->setColumnWidth(3, 90);
    table->setColumnWidth(4, 100);
    table->setColumnWidth(5, 90);
    table->setColumnWidth(6, 360);

    pie_ = new PieChartWidget(this);
    pie_->setFixedWidth(340);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(0, 0, 0, 0);
    tableCardLayout->addWidget(table);

    auto* pieCard = new QFrame;
    pieCard->setObjectName("card");
    auto* pieCardLayout = new QVBoxLayout(pieCard);
    pieCardLayout->setContentsMargins(0, 0, 0, 0);
    pieCardLayout->addWidget(pie_);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(tableCard);
    splitter->addWidget(pieCard);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    root->addWidget(splitter, 1);

    // ---- 底部汇总 ----
    auto* bottom = new QHBoxLayout();
    statusLabel  = new QLabel("就绪", this);
    statusLabel->setObjectName("secondary");
    summaryLabel = new QLabel("", this);
    bottom->addWidget(statusLabel, 1);
    bottom->addWidget(summaryLabel);
    root->addLayout(bottom);

    // ---- 双标签：磁盘清理 / 个人资料 ----
    profilePanel_ = new ProfilePanel(this);
    tabs_ = new QTabWidget(this);
    tabs_->addTab(cleanTab, "磁盘清理");
    tabs_->addTab(profilePanel_, "个人资料");
    setCentralWidget(tabs_);

    // ---- 实时防护定时器 ----
    guardTimer = new QTimer(this);
    guardTimer->setInterval(4000);
    connect(guardTimer, &QTimer::timeout, this, &MainWindow::onGuardPoll);

    connect(btnScan, &QPushButton::clicked, this, &MainWindow::onScan);
    connect(btnClean, &QPushButton::clicked, this, &MainWindow::onClean);
    connect(btnKill, &QPushButton::clicked, this, &MainWindow::onKillProcess);
    connect(btnDisable, &QPushButton::clicked, this, &MainWindow::onDisableStartup);
    connect(btnSelectAll, &QPushButton::clicked, this, &MainWindow::onSelectAll);
    connect(chkGuard, &QCheckBox::toggled, this, [this](bool on) {
        if (on) { guardTimer->start(); statusLabel->setText("实时防护已开启"); }
        else    { guardTimer->stop();  statusLabel->setText("实时防护已关闭"); }
    });
    connect(comboDim, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this] { refreshChart(); });
    connect(comboDrive, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this] { refreshChart(); });
    connect(model_, &ResultModel::dataChanged, this, [this] { refreshSummary(); });

    refreshDriveCombo();
}

QSet<SubCategory> MainWindow::enabledSubs() const
{
    QSet<SubCategory> out;
    for (auto it = subChecks_.begin(); it != subChecks_.end(); ++it) {
        if (it.value()->isChecked()) out << it.key();
    }
    return out;
}

void MainWindow::onScan()
{
    if (scanning_) return;
    scanning_ = true;
    btnScan->setEnabled(false);
    btnClean->setEnabled(false);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);
    progress->setValue(0);
    statusLabel->setText("正在扫描…");

    const QSet<SubCategory> enabled = enabledSubs();
    const QStringList roots = rootsForSelectedDrive();
    const QString selectedDriveName = selectedDrive();

    auto* watcher = new QFutureWatcher<QList<ResultItem>>(this);
    connect(watcher, &QFutureWatcher<QList<ResultItem>>::finished, this, [this, watcher] {
        model_->setItems(watcher->result());
        scanning_ = false;
        btnScan->setEnabled(true);
        btnClean->setEnabled(true);
        btnKill->setEnabled(true);
        btnDisable->setEnabled(true);
        progress->setValue(100);
        statusLabel->setText(QString("扫描完成，共 %1 项").arg(model_->totalCount()));
        refreshSummary();
        refreshDriveCombo();
        refreshChart();
        watcher->deleteLater();
    });

    QFuture<QList<ResultItem>> future = QtConcurrent::run([=]() {
        QList<ResultItem> out;

        QList<BaseScanner*> scanners;
        scanners << new EmptyFolderScanner();
        scanners << new JunkFileScanner();
        scanners << new LargeFileScanner();
        scanners << new DuplicateFileScanner();
        scanners << new IdleFileScanner();
        scanners << new InstalledAppScanner();
        scanners << new ProcessScanner();
        scanners << new StartupScanner();
        scanners << new ShortcutScanner();
        scanners << new ChatCacheScanner();
        scanners << new RegOrphanScanner();
        scanners << new PrivacyTraceScanner();

        for (BaseScanner* s : scanners) {
            s->setRoots(roots);
            s->setEnabledSubs(enabled);
            s->scan(out, nullptr);
            delete s;
        }

        // 兜底补全条目所属磁盘
        for (ResultItem& it : out) {
            if (it.drive.isEmpty()) it.drive = fsutil::driveOf(it.path);
        }

        // 单盘筛选：文件类条目按磁盘匹配；进程 / 启动项等全局项（drive 为空）保留
        if (!selectedDriveName.isEmpty()) {
            QList<ResultItem> kept;
            for (const ResultItem& it : out) {
                if (!it.drive.isEmpty() && it.drive != selectedDriveName) continue;
                kept << it;
            }
            out = kept;
        }
        return out;
    });
    watcher->setFuture(future);
}

void MainWindow::onClean()
{
    QList<ResultItem> sel = model_->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::information(this, "提示", "请先勾选要清理的项目。");
        return;
    }

    const qint64 freed = model_->selectedSize();
    const int ret = QMessageBox::question(
        this, "确认清理",
        QString("将删除勾选的 %1 项，预计释放 %2。\n此操作不可恢复，是否继续？")
            .arg(sel.size()).arg(fsutil::formatSize(freed)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    Cleaner cleaner;
    CleanReport report = cleaner.clean(sel);

    QMessageBox::information(
        this, "清理完成",
        QString("成功清理 %1 项，释放 %2；失败 %3 项。\n%4")
            .arg(report.success)
            .arg(fsutil::formatSize(report.freedBytes))
            .arg(report.failed)
            .arg(report.failedPaths.isEmpty() ? "" : "失败项：\n" + report.failedPaths.join("\n")));

    onScan();
}

void MainWindow::onKillProcess()
{
    QList<ResultItem> sel = model_->selectedItems();
    QList<ResultItem> procs;
    for (const auto& it : sel) {
        if (it.category == Category::RunningProcess) procs << it;
    }
    if (procs.isEmpty()) {
        QMessageBox::information(this, "提示", "请先勾选要结束的进程。");
        return;
    }

    Cleaner cleaner;
    int ok = 0, fail = 0;
    for (const auto& it : procs) {
        if (it.advice == Advice::Keep) {
            ++fail;
            appendLog(QString("已保护，未结束：%1（PID %2）").arg(it.description).arg(it.pid));
            continue;
        }
        if (cleaner.killProcess(it.pid)) {
            ++ok;
            appendLog(QString("已结束进程：%1（PID %2）").arg(it.description).arg(it.pid));
        } else {
            ++fail;
            appendLog(QString("结束失败：%1（PID %2）").arg(it.description).arg(it.pid));
        }
    }

    QMessageBox::information(this, "结束进程",
        QString("成功结束 %1 个，失败 %2 个。").arg(ok).arg(fail));
    onScan();
}

void MainWindow::onDisableStartup()
{
    QList<ResultItem> sel = model_->selectedItems();
    QList<ResultItem> startups;
    for (const auto& it : sel) {
        if (it.category == Category::StartupEntry) startups << it;
    }
    if (startups.isEmpty()) {
        QMessageBox::information(this, "提示", "请先勾选要禁用的启动项。");
        return;
    }

    Cleaner cleaner;
    CleanReport report = cleaner.disableStartups(startups);

    for (const QString& p : report.failedPaths) {
        appendLog(QString("禁用失败：%1").arg(p));
    }

    QMessageBox::information(this, "禁用启动项",
        QString("成功禁用 %1 项，失败 %2 项。\n被禁用的启动文件夹项已移入备份目录，可恢复。")
            .arg(report.success).arg(report.failed));
    onScan();
}

void MainWindow::onGuardPoll()
{
    // 实时防护：枚举当前进程，结束判定为「可禁用」的自启候选；系统关键 / 未知进程不动
    ProcessScanner scanner;
    QList<ResultItem> procs;
    scanner.scan(procs, nullptr);

    Cleaner cleaner;
    for (const auto& it : procs) {
        if (it.advice != Advice::Disable) continue;
        if (cleaner.killProcess(it.pid)) {
            appendLog(QString("防护：已结束 %1（PID %2）").arg(it.description).arg(it.pid));
        }
    }
}

void MainWindow::onSelectAll(int)
{
    const auto sel = model_->selectedItems();
    model_->selectAll(sel.size() != model_->totalCount());
    refreshSummary();
}

void MainWindow::refreshSummary()
{
    summaryLabel->setText(QString("已选 %1 项，预计释放 %2")
        .arg(model_->selectedItems().size())
        .arg(fsutil::formatSize(model_->selectedSize())));
}

void MainWindow::refreshDriveCombo()
{
    const QString current = comboDrive->currentText();
    comboDrive->blockSignals(true);
    comboDrive->clear();
    comboDrive->addItem("全部磁盘");

    QStringList drives;
    for (const QString& r : fsutil::listScannableRoots()) {
        const QString d = fsutil::driveOf(r);
        if (!drives.contains(d)) drives << d;
    }
    for (const QString& d : model_->drives()) {
        if (!drives.contains(d)) drives << d;
    }
    for (const QString& d : drives) comboDrive->addItem(d);

    int idx = comboDrive->findText(current);
    comboDrive->setCurrentIndex(idx >= 0 ? idx : 0);
    comboDrive->blockSignals(false);
}

QString MainWindow::selectedDrive() const
{
    if (!comboDrive || comboDrive->currentIndex() <= 0) return {};
    return comboDrive->currentText();
}

QStringList MainWindow::rootsForSelectedDrive() const
{
    const QString d = selectedDrive();
    if (d.isEmpty()) return fsutil::listScannableRoots();
    return QStringList{ d + "/" };
}

void MainWindow::refreshChart()
{
    const bool allDrive = comboDrive->currentIndex() <= 0;
    const QString drive = allDrive ? QString() : comboDrive->currentText();

    QList<PieSlice> slices;
    switch (comboDim->currentIndex()) {
    case 0: slices = model_->slicesByCategory(drive); break;
    case 1: slices = model_->slicesBySubCategory(drive); break;
    default: slices = model_->slicesByDrive(); break;
    }
    pie_->setSlices(slices, model_->totalSize());
}

void MainWindow::appendLog(const QString& message)
{
    monitorLog_.prepend(QDateTime::currentDateTime().toString("HH:mm:ss ") + message);
    if (monitorLog_.size() > 200) monitorLog_.removeLast();
    statusLabel->setText(message);
}

} // namespace dc
