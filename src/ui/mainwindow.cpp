#include "mainwindow.h"
#include "resultmodel.h"
#include "profilepanel.h"
#include "searchpanel.h"
#include "apppanel.h"
#include "appearancepanel.h"
#include "apptheme.h"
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

#include <QApplication>
#include <QCheckBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QTableView>
#include <QComboBox>
#include <QFrame>
#include <QMenuBar>
#include <QEvent>
#include <QMouseEvent>
#include <QGraphicsDropShadowEffect>
#include <QColor>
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
#include <QListWidget>
#include <QDir>
#include <QSet>
#include <utility>
#include <QListWidgetItem>
#include <QStackedWidget>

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
    {SubCategory::BrowserEdge,    true},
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
    {SubCategory::IdleStale,        true},
    {SubCategory::InstalledApp,   false},
    {SubCategory::ProcAgent,       true},
    {SubCategory::ProcSystem,     false},
    {SubCategory::ProcUser,       false},
    {SubCategory::StartupReg,      true},
    {SubCategory::StartupFolder,  true},
};

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowFlags(Qt::FramelessWindowHint);
    buildUi();
    setWindowTitle("薇娅");
    resize(1280, 800);
}

void MainWindow::buildUi()
{
    auto* central = new QWidget(this);
    auto* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---- 无边框自定义标题栏 ----
    titleBar_ = new QFrame(central);
    titleBar_->setObjectName("titleBar");
    auto* titleLayout = new QHBoxLayout(titleBar_);
    titleLayout->setContentsMargins(16, 0, 10, 0);
    titleLayout->setSpacing(8);

    auto* titleBrand = new QLabel("薇娅", titleBar_);
    titleBrand->setObjectName("titleBrand");
    btnMin_   = new QPushButton("—", titleBar_);
    btnMax_   = new QPushButton("▢", titleBar_);
    btnClose_ = new QPushButton("✕", titleBar_);
    for (QPushButton* b : {btnMin_, btnMax_, btnClose_}) {
        b->setObjectName("titleBtn");
        b->setFixedSize(38, 30);
        b->setCursor(Qt::PointingHandCursor);
    }
    btnClose_->setObjectName("titleClose");

    titleLayout->addWidget(titleBrand);
    titleLayout->addStretch(1);
    titleLayout->addWidget(btnMin_);
    titleLayout->addWidget(btnMax_);
    titleLayout->addWidget(btnClose_);
    outer->addWidget(titleBar_);

    connect(btnMin_, &QPushButton::clicked, this, &QMainWindow::showMinimized);
    connect(btnClose_, &QPushButton::clicked, this, &QMainWindow::close);
    connect(btnMax_, &QPushButton::clicked, this, [this] {
        if (isMaximized()) { showNormal(); btnMax_->setText("▢"); }
        else { showMaximized(); btnMax_->setText("❐"); }
    });
    titleBar_->installEventFilter(this);

    // ---- 左侧导航栏（菜单）----
    auto* sideWidget = new QWidget(this);
    sideWidget->setObjectName("sidePanel");
    auto* sideLayout = new QVBoxLayout(sideWidget);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);

    nav_ = new QListWidget(sideWidget);
    nav_->setObjectName("sideBar");
    nav_->setFixedWidth(196);
    nav_->setFrameShape(QFrame::NoFrame);
    nav_->setSpacing(4);
    const QStringList navItems = {
        "电脑清理", "进程与启动", "软件管理", "文件检索", "个人资料", "扫描设置", "外观"
    };
    for (const QString& t : navItems) nav_->addItem(t);
    nav_->setCurrentRow(0);
    sideLayout->addWidget(nav_, 1);

    // ---- 右侧内容堆叠（顺序与左侧导航一一对应）----
    stack_ = new QStackedWidget(this);
    stack_->addWidget(buildCleanPage());       // 0 电脑清理
    stack_->addWidget(buildProcessPage());     // 1 进程与启动
    appPanel_ = new AppPanel(this);
    stack_->addWidget(appPanel_);              // 2 软件管理
    searchPanel_ = new SearchPanel(this);
    stack_->addWidget(searchPanel_);           // 3 文件检索
    profilePanel_ = new ProfilePanel(this);
    stack_->addWidget(profilePanel_);          // 4 个人资料
    stack_->addWidget(buildSettingsPage());    // 5 扫描设置
    appearancePanel_ = new AppearancePanel(this);
    stack_->addWidget(appearancePanel_);       // 6 外观

    connect(appearancePanel_, &AppearancePanel::themeApplied, this, [this](const ThemeConfig& cfg) {
        config_ = cfg;
        applyTheme(*static_cast<QApplication*>(qApp), cfg);
    });

    auto* body = new QWidget(central);
    auto* root = new QHBoxLayout(body);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(sideWidget);
    root->addWidget(stack_, 1);
    outer->addWidget(body, 1);
    setCentralWidget(central);

    attachCardShadow(central);

    // ---- 实时防护定时器 ----
    guardTimer = new QTimer(this);
    guardTimer->setInterval(4000);
    connect(guardTimer, &QTimer::timeout, this, &MainWindow::onGuardPoll);

    connect(nav_, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
    connect(btnScan, &QPushButton::clicked, this, &MainWindow::onScan);
    connect(btnClean, &QPushButton::clicked, this, &MainWindow::onClean);
    connect(btnKill, &QPushButton::clicked, this, &MainWindow::onKillProcess);
    connect(btnDisable, &QPushButton::clicked, this, &MainWindow::onDisableStartup);
    connect(btnRefreshProc_, &QPushButton::clicked, this, &MainWindow::onRefreshProcess);
    connect(btnSelectAll, &QPushButton::clicked, this, [this] { onSelectAll(0); });
    connect(btnSelectAllSub, &QPushButton::clicked, this, [this] { onSelectAllSub(0); });
    connect(chkGuard, &QCheckBox::toggled, this, [this](bool on) {
        if (on) { guardTimer->start(); statusLabel->setText("实时防护已开启"); }
        else    { guardTimer->stop();  statusLabel->setText("实时防护已关闭"); }
    });
    connect(comboDim, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this] { refreshChart(); });
    connect(comboDrive, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this] { refreshChart(); });
    connect(modelFile_, &ResultModel::dataChanged, this, [this] { refreshSummary(); });
    connect(this, &MainWindow::progressChanged, this, [this](int value) {
        if (progress) progress->setValue(value);
    });

    refreshDriveCombo();
}

QWidget* MainWindow::buildCleanPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    // 标题 + 系统信息
    auto* titleBox = new QVBoxLayout();
    titleBox->setSpacing(4);
    auto* title = new QLabel("电脑清理", this);
    title->setObjectName("pageTitle");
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
    titleBox->addWidget(title);
    titleBox->addWidget(sysInfoLabel);
    layout->addLayout(titleBox);

    // 操作条：左侧维度/磁盘筛选，右侧操作按钮
    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolRow = new QHBoxLayout(toolCard);
    toolRow->setContentsMargins(16, 14, 16, 14);
    toolRow->setSpacing(10);

    comboDim = new QComboBox(this);
    comboDim->addItem("按大类");
    comboDim->addItem("按子类");
    comboDim->addItem("按磁盘");
    comboDim->setFixedWidth(130);
    comboDrive = new QComboBox(this);
    comboDrive->addItem("全部磁盘");
    comboDrive->setFixedWidth(130);

    btnScan      = new QPushButton("开始扫描", this);
    btnScan->setObjectName("primary");
    btnClean     = new QPushButton("清理所选", this);
    btnSelectAll = new QPushButton("全选/取消", this);
    btnClean->setEnabled(false);

    toolRow->addWidget(comboDim);
    toolRow->addWidget(comboDrive);
    toolRow->addStretch(1);
    toolRow->addWidget(btnSelectAll);
    toolRow->addWidget(btnScan);
    toolRow->addWidget(btnClean);
    layout->addWidget(toolCard);

    // 结果表 + 饼图
    modelFile_ = new ResultModel(this);
    tableFile_ = new QTableView(this);
    tableFile_->setAlternatingRowColors(true);
    tableFile_->setModel(modelFile_);
    tableFile_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableFile_->horizontalHeader()->setStretchLastSection(true);
    tableFile_->verticalHeader()->hide();
    // 文件类条目无 PID，隐藏 PID 列，避免无意义占位。
    tableFile_->setColumnHidden(ResultModel::Pid, true);
    tableFile_->setColumnWidth(0, 50);
    tableFile_->setColumnWidth(2, 100);
    tableFile_->setColumnWidth(3, 90);
    tableFile_->setColumnWidth(4, 100);
    tableFile_->setColumnWidth(5, 90);
    auto* hfFile = tableFile_->horizontalHeader();
    hfFile->setSectionResizeMode(ResultModel::Path, QHeaderView::Stretch);
    hfFile->setSectionResizeMode(ResultModel::Desc, QHeaderView::Stretch);

    pie_ = new PieChartWidget(this);
    pie_->setMinimumWidth(280);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(tableFile_);

    auto* pieCard = new QFrame;
    pieCard->setObjectName("card");
    auto* pieCardLayout = new QVBoxLayout(pieCard);
    pieCardLayout->setContentsMargins(12, 12, 12, 12);
    pieCardLayout->addWidget(pie_);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(tableCard);
    splitter->addWidget(pieCard);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    splitter->setSizes({820, 300});
    layout->addWidget(splitter, 1);

    // 进度条（独立一行，平滑过渡）
    progress = new AnimatedProgressBar(this);
    progress->setRange(0, 100);
    progress->setTextVisible(true);
    progress->hide();
    layout->addWidget(progress);

    // 底部状态 + 汇总
    auto* bottom = new QHBoxLayout();
    statusLabel  = new QLabel("就绪", this);
    statusLabel->setObjectName("secondary");
    summaryLabel = new QLabel("", this);
    bottom->addWidget(statusLabel, 1);
    bottom->addWidget(summaryLabel);
    layout->addLayout(bottom);

    return page;
}

QWidget* MainWindow::buildProcessPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("进程与启动", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* hint = new QLabel("监控后台自启代理与开机项；系统关键进程受保护，不会被结束。", this);
    hint->setObjectName("secondary");
    layout->addWidget(hint);

    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolRow = new QHBoxLayout(toolCard);
    toolRow->setContentsMargins(16, 14, 16, 14);
    toolRow->setSpacing(10);

    btnKill    = new QPushButton("结束进程", this);
    btnDisable = new QPushButton("禁用启动项", this);
    btnRefreshProc_ = new QPushButton("刷新进程", this);
    btnRefreshProc_->setObjectName("primary");
    chkGuard   = new QCheckBox("实时防护（自动结束可禁用候选）", this);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);

    toolRow->addWidget(btnKill);
    toolRow->addWidget(btnDisable);
    toolRow->addWidget(btnRefreshProc_);
    toolRow->addStretch(1);
    toolRow->addWidget(chkGuard);
    layout->addWidget(toolCard);

    progressProc_ = new AnimatedProgressBar(this);
    progressProc_->setRange(0, 100);
    progressProc_->setTextVisible(true);
    progressProc_->hide();
    layout->addWidget(progressProc_);

    modelProc_ = new ResultModel(this);
    tableProc_ = new QTableView(this);
    tableProc_->setAlternatingRowColors(true);
    tableProc_->setModel(modelProc_);
    tableProc_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableProc_->horizontalHeader()->setStretchLastSection(true);
    tableProc_->verticalHeader()->hide();
    tableProc_->setColumnWidth(0, 50);
    tableProc_->setColumnWidth(1, 70);
    tableProc_->setColumnWidth(2, 100);
    tableProc_->setColumnWidth(3, 90);
    tableProc_->setColumnWidth(4, 100);
    tableProc_->setColumnWidth(5, 90);
    auto* hfProc = tableProc_->horizontalHeader();
    hfProc->setSectionResizeMode(ResultModel::Path, QHeaderView::Stretch);
    hfProc->setSectionResizeMode(ResultModel::Desc, QHeaderView::Stretch);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(tableProc_);
    layout->addWidget(tableCard, 1);

    return page;
}

QWidget* MainWindow::buildSettingsPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("扫描范围与选项", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* card = new QFrame;
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(16, 14, 16, 14);
    cardLayout->setSpacing(12);

    auto* headRow = new QHBoxLayout;
    auto* subTitle = new QLabel("勾选需要纳入扫描的细分类", this);
    subTitle->setObjectName("cardTitle");
    btnSelectAllSub = new QPushButton("全选/取消", this);
    headRow->addWidget(subTitle);
    headRow->addStretch(1);
    headRow->addWidget(btnSelectAllSub);
    cardLayout->addLayout(headRow);

    auto* grid = new QGridLayout;
    grid->setSpacing(10);
    int row = 0, col = 0;
    constexpr int kCols = 3;
    for (const SubEntry& entry : kSubEntries) {
        auto* chk = new QCheckBox(subCategoryName(entry.sub), this);
        chk->setChecked(entry.defaultOn);
        subChecks_[entry.sub] = chk;
        grid->addWidget(chk, row, col);
        if (++col >= kCols) { col = 0; ++row; }
    }
    cardLayout->addLayout(grid);
    layout->addWidget(card);
    layout->addStretch(1);

    return page;
}

void MainWindow::onNavChanged(int row)
{
    if (stack_) stack_->setCurrentIndex(row);
    if (searchPanel_ && stack_->currentWidget() == searchPanel_) {
        searchPanel_->rebuildIfEmpty();
    }
    if (appPanel_ && stack_->currentWidget() == appPanel_) {
        appPanel_->refreshIfEmpty();
    }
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
    progress->show();
    progress->setValue(0);
    statusLabel->setText("正在扫描…");

    const QSet<SubCategory> enabled = enabledSubs();
    const QStringList roots = rootsForSelectedDrive();
    const QString selectedDriveName = selectedDrive();

    auto* watcher = new QFutureWatcher<QList<ResultItem>>(this);
    connect(watcher, &QFutureWatcher<QList<ResultItem>>::finished, this, [this, watcher] {
        QList<ResultItem> all = watcher->result();
        QList<ResultItem> fileItems, procItems;
        for (const ResultItem& it : all) {
            if (it.category == Category::RunningProcess || it.category == Category::StartupEntry)
                procItems << it;
            else
                fileItems << it;
        }
        modelFile_->setItems(fileItems);
        modelProc_->setItems(procItems);

        scanning_ = false;
        btnScan->setEnabled(true);
        btnClean->setEnabled(true);
        btnKill->setEnabled(true);
        btnDisable->setEnabled(true);
        progress->setValue(100);
        statusLabel->setText(QString("扫描完成，共 %1 项").arg(modelFile_->totalCount() + modelProc_->totalCount()));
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

        scanTotal_ = scanners.size();
        scanDone_.store(0);
        auto progressCb = [this](int local) {
            const int done = scanDone_.load();
            const int overall = scanTotal_ > 0
                ? (done * 100 + local) / scanTotal_ : 100;
            emit progressChanged(qBound(0, overall, 99));
        };

        for (BaseScanner* s : scanners) {
            s->setRoots(roots);
            s->setEnabledSubs(enabled);
            s->scan(out, progressCb);
            scanDone_.fetch_add(1);
        }

        // 兜底补全条目所属磁盘
        for (ResultItem& it : out) {
            if (it.drive.isEmpty()) it.drive = fsutil::driveOf(it.path);
        }

        // 跨扫描器按规范化路径去重：规避正反斜杠 / 大小写造成的重复条目。
        {
            QSet<QString> dedup;
            QList<ResultItem> unique;
            for (ResultItem& it : out) {
                if (it.path.isEmpty()) { unique << it; continue; }
                it.path = QDir::toNativeSeparators(it.path);
                const QString norm = QDir::cleanPath(it.path).toLower();
                const QString key = QString::number(static_cast<int>(it.category)) + "|"
                                  + QString::number(static_cast<int>(it.subCategory)) + "|" + norm;
                if (dedup.contains(key)) continue;
                dedup.insert(key);
                unique << it;
            }
            out = std::move(unique);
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
    QList<ResultItem> sel = modelFile_->selectedItems();
    if (sel.isEmpty()) {
        QMessageBox::information(this, "提示", "请先勾选要清理的项目。");
        return;
    }

    const qint64 freed = modelFile_->selectedSize();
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
    QList<ResultItem> sel = modelProc_->selectedItems();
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
            appendLog(QString("已保护，未结束：%1").arg(it.description));
            continue;
        }
        // 同名聚合条目：遍历该组全部 PID；未聚合时回退单 PID。
        const QStringList pids = it.allPids.isEmpty()
            ? QStringList{ QString::number(it.pid) } : it.allPids;
        for (const QString& p : pids) {
            const quint64 pid = p.toULongLong();
            if (cleaner.killProcess(pid)) {
                ++ok;
                appendLog(QString("已结束进程：%1（PID %2）").arg(it.description).arg(pid));
            } else {
                ++fail;
                appendLog(QString("结束失败：%1（PID %2）").arg(it.description).arg(pid));
            }
        }
    }

    QMessageBox::information(this, "结束进程",
        QString("成功结束 %1 个，失败 %2 个。").arg(ok).arg(fail));
    onScan();
}

void MainWindow::onDisableStartup()
{
    QList<ResultItem> sel = modelProc_->selectedItems();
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

void MainWindow::onRefreshProcess()
{
    if (watcherProc_ && watcherProc_->isRunning()) return;

    btnRefreshProc_->setEnabled(false);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);
    progressProc_->show();
    progressProc_->setValue(0);

    watcherProc_ = new QFutureWatcher<void>(this);
    connect(watcherProc_, &QFutureWatcher<void>::finished, this, [this] {
        btnRefreshProc_->setEnabled(true);
        btnKill->setEnabled(true);
        btnDisable->setEnabled(true);
        progressProc_->setValue(100);
        watcherProc_->deleteLater();
        watcherProc_ = nullptr;
    });

    QFuture<void> future = QtConcurrent::run([this] {
        ProcessScanner scanner;
        QList<ResultItem> procs;
        scanner.scan(procs, [this](int value) {
            // 扫描在后台线程，进度条须回到 UI 线程更新。
            QMetaObject::invokeMethod(this, [this, value] {
                if (progressProc_) progressProc_->setValue(value);
            });
        });
        QMetaObject::invokeMethod(this, [this, procs] {
            modelProc_->setItems(procs);
        });
    });
    watcherProc_->setFuture(future);
}

void MainWindow::onSelectAll(int)
{
    const auto sel = modelFile_->selectedItems();
    modelFile_->selectAll(sel.size() != modelFile_->totalCount());
    refreshSummary();
}

void MainWindow::onSelectAllSub(int)
{
    const bool check = !(subChecks_.begin().value()->isChecked());
    for (auto it = subChecks_.begin(); it != subChecks_.end(); ++it) {
        it.value()->setChecked(check);
    }
}

void MainWindow::refreshSummary()
{
    summaryLabel->setText(QString("已选 %1 项，预计释放 %2")
        .arg(modelFile_->selectedItems().size())
        .arg(fsutil::formatSize(modelFile_->selectedSize())));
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
    for (const QString& d : modelFile_->drives()) {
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
    case 0: slices = modelFile_->slicesByCategory(drive); break;
    case 1: slices = modelFile_->slicesBySubCategory(drive); break;
    default: slices = modelFile_->slicesByDrive(); break;
    }
    pie_->setSlices(slices, modelFile_->totalSize());
}

void MainWindow::appendLog(const QString& message)
{
    monitorLog_.prepend(QDateTime::currentDateTime().toString("HH:mm:ss ") + message);
    if (monitorLog_.size() > 200) monitorLog_.removeLast();
    statusLabel->setText(message);
}

bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
    if (obj == titleBar_) {
        if (ev->type() == QEvent::MouseButtonPress) {
            auto* me = static_cast<QMouseEvent*>(ev);
            if (me->button() == Qt::LeftButton) {
                dragPos_ = me->globalPosition().toPoint() - frameGeometry().topLeft();
                return true;
            }
        } else if (ev->type() == QEvent::MouseMove) {
            auto* me = static_cast<QMouseEvent*>(ev);
            if ((me->buttons() & Qt::LeftButton) && !dragPos_.isNull()) {
                // 最大化状态下拖动先还原，再按指针位置移动。
                if (isMaximized()) {
                    showNormal();
                    const double ratio = double(me->position().x()) / titleBar_->width();
                    dragPos_ = QPoint(int(width() * ratio), 0);
                }
                move(me->globalPosition().toPoint() - dragPos_);
                return true;
            }
        } else if (ev->type() == QEvent::MouseButtonDblClick) {
            btnMax_->click();
            return true;
        }
    }
    return QMainWindow::eventFilter(obj, ev);
}

void MainWindow::attachCardShadow(QWidget* root)
{
    if (!root) return;
    const auto cards = root->findChildren<QFrame*>();
    for (QFrame* f : cards) {
        if (f->objectName() != "card") continue;
        auto* eff = new QGraphicsDropShadowEffect(f);
        eff->setBlurRadius(22);
        eff->setOffset(0, 5);
        eff->setColor(QColor(28, 46, 63, 30));
        f->setGraphicsEffect(eff);
    }
}

} // namespace dc
