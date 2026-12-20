#include "mainwindow.h"
#include "resultmodel.h"
#include "profilepanel.h"
#include "searchpanel.h"
#include "apppanel.h"
#include "appearancepanel.h"
#include "apptheme.h"
#include "floatingwidget.h"
#include "treasure/updatecheck.h"
#include "treasure/autostart.h"
#include "backgroundwidget.h"
#include "rainbowtitlelabel.h"
#include "piechartwidget.h"
#include "mutedtextdelegate.h"
#include "checkdelegate.h"
#include "riskdelegate.h"
#include "filesystemutil.h"
#include "riskassessor.h"
#include "systeminfo.h"
#include "cleaner/cleaner.h"
#include "cleaner/cleanhistory.h"
#include "common/ruleconfig.h"

#include <QSizePolicy>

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
#include "historydialog.h"
#include "treasurepanel.h"
#include "hostsmanagerwidget.h"

#include <QApplication>
#include <QCheckBox>
#include <QPushButton>
#include <QProgressBar>
#include <QLabel>
#include <QCloseEvent>
#include <memory>
#include <vector>
#include <typeinfo>
#include <QDebug>
#include <QTableView>
#include <QComboBox>
#include <QFrame>
#include <QMenuBar>
#include <QEvent>
#include <QMouseEvent>
#include <QGraphicsDropShadowEffect>
#include <QColor>
#include <QPalette>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QSplitter>
#include <QScrollArea>
#include <QMessageBox>
#include <QHeaderView>
#include <QDateTime>
#include <QSettings>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <QListWidget>
#include <QLineEdit>
#include <numeric>
#include <QDir>
#include <QSet>
#include <QFile>
#include <QSvgRenderer>
#include <QPainter>
#include <utility>
#include <QListWidgetItem>
#include <QStackedWidget>
#include <QTabWidget>
#include <QAction>
#include <QDesktopServices>
#include <QMenu>
#include <QSystemTrayIcon>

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
    {SubCategory::BrowserFirefox, true},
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
    {SubCategory::StartupTask,    true},
    {SubCategory::StartupService, true},
};

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    setWindowFlags(Qt::FramelessWindowHint);
    setMouseTracking(true);
    setMinimumSize(960, 600);
    config_ = ThemeConfig::load();   // 先载入外观配置，buildUi 注入饼图主题色
    buildUi();
    buildTray();
    setWindowTitle("WeiYa");
    resize(1280, 800);
}

void MainWindow::buildUi()
{
    background_ = new BackgroundWidget(this);
    background_->setTheme(config_);
    auto* central = background_;
    auto* outer = new QVBoxLayout(central);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    // ---- 无边框自定义标题栏（品牌已移至侧栏，这里只留窗口控制） ----
    titleBar_ = new QFrame(central);
    titleBar_->setObjectName("titleBar");
    auto* titleLayout = new QHBoxLayout(titleBar_);
    titleLayout->setContentsMargins(12, 0, 10, 0);
    titleLayout->setSpacing(6);

    btnMin_   = new QPushButton("−", titleBar_);
    btnMax_   = new QPushButton("▢", titleBar_);
    btnClose_ = new QPushButton("✕", titleBar_);
    for (QPushButton* b : {btnMin_, btnMax_, btnClose_}) {
        b->setObjectName("titleBtn");
        b->setFixedSize(34, 30);
        b->setCursor(Qt::PointingHandCursor);
    }
    btnClose_->setObjectName("titleClose");

    titleLayout->addWidget(btnMin_);
    titleLayout->addWidget(btnMax_);
    titleLayout->addWidget(btnClose_);
    titleLayout->addStretch(1);

    connect(btnMin_, &QPushButton::clicked, this, &QMainWindow::showMinimized);
    connect(btnClose_, &QPushButton::clicked, this, &QMainWindow::close);
    connect(btnMax_, &QPushButton::clicked, this, [this] {
        if (isMaximized()) { showNormal(); btnMax_->setText("▢"); }
        else { showMaximized(); btnMax_->setText("❐"); }
    });
    // 标题栏作为无边框窗口的拖动手柄（窗口级鼠标事件识别）
    titleBar_->setProperty("dragHandle", true);

    // ---- 左侧导航栏（菜单）----
    auto* sideWidget = new QWidget(this);
    sideWidget->setObjectName("sidePanel");
    sideWidget->setFixedWidth(212);  // 固定侧栏宽度，避免被品牌文字 / 列表撑宽挤压内容区
    sideWidget->setProperty("dragHandle", true);   // 侧栏空白处可拖动窗口（菜单列表等交互控件除外）
    auto* sideLayout = new QVBoxLayout(sideWidget);
    sideLayout->setContentsMargins(0, 0, 0, 0);
    sideLayout->setSpacing(0);

    // 顶部窗口控制行并入侧栏（透明背景透出侧栏渐变，避免顶部留白）
    sideLayout->addWidget(titleBar_);

    // 品牌区：名称撑起侧栏顶部视觉重心
    auto* sideBrand = new RainbowTitleLabel("WeiYa", sideWidget);
    sideBrand->setObjectName("sideBrand");
    sideBrand->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    sideBrand->setProperty("dragHandle", true);   // 品牌区同样可拖动窗口
    sideLayout->addWidget(sideBrand);

    nav_ = new QListWidget(sideWidget);
    nav_->setObjectName("sideBar");
    nav_->setFixedWidth(212);
    nav_->setFrameShape(QFrame::NoFrame);
    nav_->setSpacing(2);
    nav_->setIconSize(QSize(17, 17));
    const QStringList navItems = {
        "电脑清理", "进程与启动", "软件管理", "文件检索", "个人资料", "百宝箱", "设置"
    };
    const QStringList navIcons = {
        ":/icons/clean.svg", ":/icons/process.svg", ":/icons/app.svg",
        ":/icons/search.svg", ":/icons/profile.svg", ":/icons/gift.svg",
        ":/icons/settings.svg"
    };
    for (int i = 0; i < navItems.size(); ++i) {
        auto* item = new QListWidgetItem(QIcon(navIcons.at(i)), navItems.at(i));
        nav_->addItem(item);
    }
    nav_->setCurrentRow(0);
    sideLayout->addWidget(nav_, 1);

    // 底部脚注：填充侧栏下方留白，标注版本
    auto* sideFooter = new QLabel("v0.2.0 · 绿色版", sideWidget);
    sideFooter->setObjectName("sideFooter");
    sideLayout->addWidget(sideFooter);

    // ---- 右侧内容堆叠（顺序与左侧导航一一对应）----
    stack_ = new QStackedWidget(this);
    stack_->setObjectName("stackRoot");
    stack_->setProperty("dragHandle", true);   // 右侧内容区空白处可拖动窗口（交互控件除外）
    stack_->addWidget(buildCleanPage());       // 0 电脑清理（常驻）
    stack_->addWidget(buildProcessPage());     // 1 进程与启动（常驻）
    refreshHeroMeta();                          // 初始化 hero 上次扫描 / 防护指标
    // 2~6 独立面板占位，首次切到对应导航行时由 ensureLazyPage 延迟构建，降低常驻内存与启动耗时
    for (int i = 2; i <= 6; ++i) stack_->addWidget(new QWidget(this));

    auto* body = new QWidget(central);
    body->setObjectName("bodyRoot");
    auto* root = new QHBoxLayout(body);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);
    root->addWidget(sideWidget);
    root->addWidget(stack_, 1);
    outer->addWidget(body, 1);
    setCentralWidget(central);

    // 全部子控件装配完成后，统一安装事件过滤器，确保左/上边缘热区不会被子控件吃掉
    installEventFilterOnSubtree(this);

    attachCardShadow(central);

    // ---- 实时防护定时器 ----
    guardTimer = new QTimer(this);
    guardTimer->setInterval(4000);
    connect(guardTimer, &QTimer::timeout, this, &MainWindow::onGuardPoll);

    connect(nav_, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
    connect(btnScan, &QPushButton::clicked, this, &MainWindow::onScan);
    connect(btnSafeClean, &QPushButton::clicked, this, &MainWindow::onSafeClean);
    connect(btnClean, &QPushButton::clicked, this, &MainWindow::onClean);
    connect(btnHistory_, &QPushButton::clicked, this, [this] {
        HistoryDialog dlg(this);
        dlg.exec();
    });
    connect(btnKill, &QPushButton::clicked, this, &MainWindow::onKillProcess);
    connect(btnDisable, &QPushButton::clicked, this, &MainWindow::onDisableStartup);
    connect(btnRefreshProc_, &QPushButton::clicked, this, &MainWindow::onRefreshProcess);
    connect(btnSelectAll, &QPushButton::clicked, this, [this] { onSelectAll(0); });
    connect(btnSelectAllSub, &QPushButton::clicked, this, [this] { onSelectAllSub(0); });
    connect(chkGuard, &QCheckBox::toggled, this, [this](bool on) {
        if (on) { guardTimer->start(); statusLabel->setText("实时防护已开启"); }
        else    { guardTimer->stop();  statusLabel->setText("实时防护已关闭"); }
        refreshHeroMeta();
    });
    connect(comboDim, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this] { refreshChart(); });
    connect(comboDrive, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this] { refreshChart(); });
    connect(comboRisk, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
        std::optional<RiskLevel> level;
        if (idx == 1) level = RiskLevel::Safe;
        else if (idx == 2) level = RiskLevel::Caution;
        else if (idx == 3) level = RiskLevel::Locked;
        modelFile_->setRiskFilter(level);
        refreshSummary();
    });
    connect(comboSort, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
        using S = ResultModel::SortKey;
        switch (idx) {
        case 0: modelFile_->setSort(S::Size, true); break;
        case 1: modelFile_->setSort(S::LastUsed, false); break;
        case 2: modelFile_->setSort(S::Name, false); break;
        }
    });
    connect(searchEdit_, &QLineEdit::textChanged,
            this, [this](const QString& text) { modelFile_->setKeyword(text); });
    connect(modelFile_, &ResultModel::dataChanged, this, [this] { refreshSummary(); });
    // 进程 / 启动表：点击整行同样切换勾选
    connect(tableProc_, &QTableView::clicked, this, [this](const QModelIndex& idx) {
        toggleCheck(modelProc_, idx);
    });
    // 点击整行任意位置即切换该行勾选（含复选框区域与行内文字），
    // 不再依赖单独点指示器。
    connect(tableFile_, &QTableView::clicked, this, [this](const QModelIndex& idx) {
        toggleCheck(modelFile_, idx);
    });
    connect(this, &MainWindow::progressChanged, this, [this](int value) {
        if (ring_) {
            ring_->setValue(value);
            ring_->setCenterText(QString::number(value) + "%");
        }
    });

    refreshDriveCombo();

    // 测试钩子：WEIYA_PAGE=<导航索引>[:<子标签索引>] 启动后直接切到指定页
    const QString pageSpec = qEnvironmentVariable("WEIYA_PAGE");
    if (!pageSpec.isEmpty()) {
        const QStringList parts = pageSpec.split(QLatin1Char(':'));
        const int nav = parts.value(0).toInt();
        if (nav >= 0 && nav < nav_->count()) {
            nav_->setCurrentRow(nav);
            onNavChanged(nav);
            if (parts.size() > 1) {
                if (auto* tabs = qobject_cast<QTabWidget*>(stack_->widget(nav))) {
                    const int tab = parts.value(1).toInt();
                    if (tab >= 0 && tab < tabs->count()) tabs->setCurrentIndex(tab);
                }
            }
        }
    }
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
            QString("系统：%1    机型：%2")
                .arg(info.osCaption, machine));
    }
    titleBox->addWidget(title);
    titleBox->addWidget(sysInfoLabel);
    layout->addLayout(titleBox);

    // 主操作按钮（置于 hero 区）；次要筛选按钮放入工具条
    btnScan      = new QPushButton("开始扫描", this);
    btnScan->setObjectName("primary");
    btnScan->setFixedHeight(36);
    btnClean     = new QPushButton("清理", this);
    btnClean->setFixedHeight(36);
    btnSafeClean = new QPushButton("安全清理", this);
    btnSafeClean->setFixedHeight(36);
    btnSelectAll = new QPushButton("全选", this);
    btnSelectAll->setFixedHeight(34);
    btnHistory_  = new QPushButton("清理记录", this);
    btnHistory_->setFixedHeight(34);
    btnClean->setEnabled(false);

    // 管家式 hero：左侧动态进度球 + 右侧状态文案与主操作按钮
    auto* heroCard = new QFrame;
    heroCard->setObjectName("card");
    auto* heroRow = new QHBoxLayout(heroCard);
    heroRow->setContentsMargins(28, 20, 28, 20);
    heroRow->setSpacing(28);

    ring_ = new ProgressRing(heroCard);
    ring_->setFixedSize(200, 200);
    ring_->setAccentColor(QColor(config_.primary()));
    ring_->setIcon(tintedSvgIcon(":/icons/clean.svg", QColor(config_.primary()), QSize(54, 54)));
    ring_->setCenterText("");
    ring_->setSubText("尚未扫描");
    heroRow->addWidget(ring_, 0, Qt::AlignVCenter);

    auto* heroText = new QVBoxLayout;
    heroText->setSpacing(10);
    heroText->addStretch(1);
    auto* heroTitle = new QLabel("一键体检 · 清理系统垃圾", heroCard);
    heroTitle->setObjectName("heroTitle");
    heroSub_ = new QLabel("点击「开始扫描」检查可清理项，结果与占用分布将在下方展示", heroCard);
    heroSub_->setObjectName("secondary");
    heroSummary_ = new QLabel("", heroCard);
    heroSummary_->setObjectName("heroSummary");
    heroSummary_->setStyleSheet(QString("color: %1;").arg(QColor(config_.primary()).name()));
    heroLastScan_ = new QLabel("上次扫描：暂无记录", heroCard);
    heroLastScan_->setObjectName("heroMeta");
    heroGuard_ = new QLabel("实时防护：未开启", heroCard);
    heroGuard_->setObjectName("heroMeta");
    heroText->addWidget(heroTitle);
    heroText->addWidget(heroSub_);
    heroText->addWidget(heroSummary_);
    auto* metaRow = new QHBoxLayout;
    metaRow->setSpacing(18);
    metaRow->addWidget(heroLastScan_);
    metaRow->addWidget(heroGuard_);
    metaRow->addStretch(1);
    heroText->addLayout(metaRow);
    auto* heroBtns = new QHBoxLayout;
    heroBtns->setSpacing(10);
    heroBtns->addWidget(btnScan);
    heroBtns->addWidget(btnSafeClean);
    heroBtns->addWidget(btnClean);
    heroBtns->addStretch(1);
    heroText->addSpacing(10);
    heroText->addLayout(heroBtns);
    heroRow->addLayout(heroText, 1);
    layout->addWidget(heroCard);

    // 筛选工具条：下拉 + 搜索，右侧为全选 / 清理记录
    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolCol = new QVBoxLayout(toolCard);
    toolCol->setContentsMargins(16, 12, 16, 12);
    toolCol->setSpacing(10);

    comboDim = new QComboBox(this);
    comboDim->addItem("按大类");
    comboDim->addItem("按子类");
    comboDim->addItem("按磁盘");
    comboDim->setFixedWidth(112);
    comboDim->setFixedHeight(34);
    comboDrive = new QComboBox(this);
    comboDrive->addItem("全部磁盘");
    comboDrive->setFixedWidth(112);
    comboDrive->setFixedHeight(34);

    comboRisk = new QComboBox(this);
    comboRisk->addItem("全部风险");
    comboRisk->addItem("可安全清理");
    comboRisk->addItem("谨慎确认");
    comboRisk->addItem("受保护");
    comboRisk->setFixedWidth(112);
    comboRisk->setFixedHeight(34);

    comboSort = new QComboBox(this);
    comboSort->addItem("按大小");
    comboSort->addItem("按最近使用");
    comboSort->addItem("按名称");
    comboSort->setFixedWidth(112);
    comboSort->setFixedHeight(34);

    searchEdit_ = new QLineEdit(this);
    searchEdit_->setPlaceholderText("搜索名称 / 路径…");
    searchEdit_->setMinimumWidth(140);
    searchEdit_->setFixedHeight(34);

    auto* filterRow = new QHBoxLayout;
    filterRow->setSpacing(8);
    filterRow->addWidget(comboDim);
    filterRow->addWidget(comboDrive);
    filterRow->addWidget(comboRisk);
    filterRow->addWidget(comboSort);
    filterRow->addWidget(searchEdit_, 1);
    filterRow->addWidget(btnSelectAll);
    filterRow->addWidget(btnHistory_);

    toolCol->addLayout(filterRow);
    layout->addWidget(toolCard);

    // 结果表 + 饼图
    modelFile_ = new ResultModel(this);
    tableFile_ = new QTableView(this);
    tableFile_->setAlternatingRowColors(true);
    tableFile_->setModel(modelFile_);
    tableFile_->setSelectionBehavior(QAbstractItemView::SelectRows);
    // 多选：勾选行不应被单选模式限制；勾选列只响应指示器点击
    tableFile_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tableFile_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableFile_->horizontalHeader()->setStretchLastSection(true);
    tableFile_->verticalHeader()->hide();
    // 文件类条目无 PID，隐藏 PID 列，避免无意义占位。
    tableFile_->setColumnHidden(ResultModel::Pid, true);
    // 勾选列使用自定义委托：扩大命中热区，指示器位置与状态自绘
    tableFile_->setItemDelegateForColumn(ResultModel::Check,
        new CheckDelegate(QColor(config_.primary()), tableFile_));
    // 路径 / 说明为辅助信息，用弱化色渲染，突出名称列
    auto* muted = new MutedTextDelegate(QColor("#8A9BA9"), tableFile_);
    tableFile_->setItemDelegateForColumn(ResultModel::Path, muted);
    tableFile_->setItemDelegateForColumn(ResultModel::Desc, muted);
    tableFile_->setItemDelegateForColumn(ResultModel::Risk, new RiskDelegate(tableFile_));
    tableFile_->setColumnWidth(ResultModel::Check, 46);
    tableFile_->setColumnWidth(ResultModel::Name, 180);
    tableFile_->setColumnWidth(ResultModel::Category, 96);
    tableFile_->setColumnWidth(ResultModel::Size, 90);
    tableFile_->setColumnWidth(ResultModel::LastUsed, 100);
    tableFile_->setColumnWidth(ResultModel::Advice, 92);
    tableFile_->setColumnWidth(ResultModel::Risk, 104);
    // 行高留足，保证勾选指示器纵向有足够点击空间
    tableFile_->verticalHeader()->setDefaultSectionSize(34);
    auto* hfFile = tableFile_->horizontalHeader();
    hfFile->setSectionResizeMode(ResultModel::Path, QHeaderView::Stretch);
    hfFile->setSectionResizeMode(ResultModel::Desc, QHeaderView::Stretch);

    pie_ = new PieChartWidget(this);
    pie_->setMinimumWidth(280);
    pie_->setAccentColor(QColor(config_.primary()));

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(tableFile_, 1);

    // 空态引导：未扫描时替代表格展示，扫描出结果后自动隐藏
    emptyState_ = new QWidget(tableCard);
    emptyState_->setObjectName("emptyState");
    auto* emptyLayout = new QVBoxLayout(emptyState_);
    emptyLayout->setSpacing(10);
    auto* emptyBadge = new QLabel(emptyState_);
    emptyBadge->setFixedSize(96, 96);
    emptyBadge->setAlignment(Qt::AlignCenter);
    {
        const ThemeConfig cfg = ThemeConfig::load();
        const QColor pc(cfg.primary());
        emptyBadge->setStyleSheet(QString(
            "background-color: rgba(%1, %2, %3, 0.10);"
            "border-radius: 48px;")
                .arg(pc.red()).arg(pc.green()).arg(pc.blue()));
        emptyBadge->setPixmap(tintedSvgIcon(":/icons/clean.svg", pc, QSize(42, 42)));
    }
    auto* emptyTitle = new QLabel("尚未扫描", emptyState_);
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto* emptyHint = new QLabel(
        "点击下方「开始扫描」查找可清理项\n扫描结果与占用分布将在此展示", emptyState_);
    emptyHint->setObjectName("secondary");
    emptyHint->setAlignment(Qt::AlignCenter);
    // 空态内置主操作按钮：一键直达，无需回到操作条
    auto* emptyScan = new QPushButton("开始扫描", emptyState_);
    emptyScan->setObjectName("primary");
    emptyScan->setFixedSize(140, 38);
    connect(emptyScan, &QPushButton::clicked, this, &MainWindow::onScan);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyBadge, 0, Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addSpacing(6);
    emptyLayout->addWidget(emptyScan, 0, Qt::AlignCenter);
    emptyLayout->addStretch(1);
    tableCardLayout->addWidget(emptyState_, 1);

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

    // 底部状态栏：卡片化，状态左、汇总右
    auto* bottomCard = new QFrame;
    bottomCard->setObjectName("statusCard");
    auto* bottom = new QHBoxLayout(bottomCard);
    bottom->setContentsMargins(14, 8, 14, 8);
    statusLabel  = new QLabel("就绪", this);
    statusLabel->setObjectName("secondary");
    summaryLabel = new QLabel("", this);
    bottom->addWidget(statusLabel, 1);
    bottom->addWidget(summaryLabel);
    layout->addWidget(bottomCard);

    updateEmptyState();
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
    toolRow->setContentsMargins(16, 12, 16, 12);
    toolRow->setSpacing(10);

    btnKill    = new QPushButton("结束进程", this);
    btnDisable = new QPushButton("禁用启动项", this);
    btnRefreshProc_ = new QPushButton("刷新进程", this);
    btnRefreshProc_->setObjectName("primary");
    btnKill->setFixedHeight(34);
    btnDisable->setFixedHeight(34);
    btnRefreshProc_->setFixedHeight(34);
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

    modelProc_ = new ResultModel(this);
    tableProc_ = new QTableView(this);
    tableProc_->setAlternatingRowColors(true);
    tableProc_->setModel(modelProc_);
    tableProc_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableProc_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    tableProc_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableProc_->horizontalHeader()->setStretchLastSection(true);
    tableProc_->verticalHeader()->hide();
    tableProc_->setItemDelegateForColumn(ResultModel::Check,
        new CheckDelegate(QColor(config_.primary()), tableProc_));
    auto* mutedProc = new MutedTextDelegate(QColor("#8A9BA9"), tableProc_);
    tableProc_->setItemDelegateForColumn(ResultModel::Path, mutedProc);
    tableProc_->setItemDelegateForColumn(ResultModel::Desc, mutedProc);
    tableProc_->setColumnWidth(ResultModel::Check, 46);
    tableProc_->setColumnWidth(ResultModel::Name, 180);
    tableProc_->setColumnWidth(ResultModel::Pid, 70);
    tableProc_->setColumnWidth(ResultModel::Category, 96);
    tableProc_->setColumnWidth(ResultModel::Size, 90);
    tableProc_->setColumnWidth(ResultModel::LastUsed, 100);
    tableProc_->setColumnWidth(ResultModel::Advice, 92);
    tableProc_->verticalHeader()->setDefaultSectionSize(34);
    auto* hfProc = tableProc_->horizontalHeader();
    hfProc->setSectionResizeMode(ResultModel::Path, QHeaderView::Stretch);
    hfProc->setSectionResizeMode(ResultModel::Desc, QHeaderView::Stretch);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(progressProc_);
    tableCardLayout->addWidget(tableProc_, 1);

    // 空态引导：进程 / 启动项表为空时展示
    procEmptyState_ = new QWidget(tableCard);
    procEmptyState_->setObjectName("emptyState");
    auto* emptyLayout = new QVBoxLayout(procEmptyState_);
    emptyLayout->setSpacing(10);
    auto* emptyBadge = new QLabel(procEmptyState_);
    emptyBadge->setFixedSize(96, 96);
    emptyBadge->setAlignment(Qt::AlignCenter);
    {
        const QColor pc(config_.primary());
        emptyBadge->setStyleSheet(QString(
            "background-color: rgba(%1, %2, %3, 0.10);"
            "border-radius: 48px;")
                .arg(pc.red()).arg(pc.green()).arg(pc.blue()));
        emptyBadge->setPixmap(tintedSvgIcon(":/icons/process.svg", pc, QSize(42, 42)));
    }
    auto* emptyTitle = new QLabel("暂无进程数据", procEmptyState_);
    emptyTitle->setObjectName("emptyTitle");
    emptyTitle->setAlignment(Qt::AlignCenter);
    auto* emptyHint = new QLabel(
        "点击下方「刷新进程」枚举当前后台进程与开机启动项", procEmptyState_);
    emptyHint->setObjectName("secondary");
    emptyHint->setAlignment(Qt::AlignCenter);
    auto* emptyRefresh = new QPushButton("刷新进程", procEmptyState_);
    emptyRefresh->setObjectName("primary");
    emptyRefresh->setFixedSize(140, 38);
    connect(emptyRefresh, &QPushButton::clicked, this, &MainWindow::onRefreshProcess);
    emptyLayout->addStretch(1);
    emptyLayout->addWidget(emptyBadge, 0, Qt::AlignCenter);
    emptyLayout->addWidget(emptyTitle);
    emptyLayout->addWidget(emptyHint);
    emptyLayout->addSpacing(6);
    emptyLayout->addWidget(emptyRefresh, 0, Qt::AlignCenter);
    emptyLayout->addStretch(1);
    tableCardLayout->addWidget(procEmptyState_, 1);
    layout->addWidget(tableCard, 1);

    updateProcessEmptyState();
    return page;
}

QWidget* MainWindow::buildSettingsPage()
{
    auto* page = new QWidget(this);
    auto* layout = new QVBoxLayout(page);
    layout->setContentsMargins(24, 20, 24, 18);
    layout->setSpacing(14);

    auto* card = new QFrame;
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(20, 18, 20, 18);
    cardLayout->setSpacing(6);

    auto* headRow = new QHBoxLayout;
    auto* subTitle = new QLabel("扫描范围与选项", this);
    subTitle->setObjectName("cardTitle");
    auto* headRight = new QHBoxLayout;
    headRight->setSpacing(8);
    auto* hint = new QLabel("取消勾选的分类不参与扫描", this);
    hint->setObjectName("secondary");
    btnSelectAllSub = new QPushButton("全选/取消", this);
    btnSelectAllSub->setFixedHeight(32);
    headRight->addWidget(hint);
    headRight->addWidget(btnSelectAllSub);
    headRow->addWidget(subTitle);
    headRow->addStretch(1);
    headRow->addLayout(headRight);
    cardLayout->addLayout(headRow);

    auto* divider = new QFrame(card);
    divider->setFrameShape(QFrame::HLine);
    divider->setStyleSheet("background: rgba(255,255,255,0.09); max-height: 1px; border: none;");
    cardLayout->addWidget(divider);
    cardLayout->addSpacing(6);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(24);
    grid->setVerticalSpacing(14);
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

void MainWindow::ensureLazyPage(int row)
{
    if (row < 2 || row > 6 || !stack_) return;
    QWidget* real = nullptr;
    switch (row) {
    case 2:
        if (!appPanel_) appPanel_ = new AppPanel(this);
        real = appPanel_;
        break;
    case 3:
        if (!searchPanel_) searchPanel_ = new SearchPanel(this);
        real = searchPanel_;
        break;
    case 4:
        if (!profilePanel_) profilePanel_ = new ProfilePanel(this);
        real = profilePanel_;
        break;
    case 5: {
        if (treasurePanel_) return;  // 已构建过，直接复用
        treasurePanel_ = new TreasurePanel(this);
        auto* scroll = new QScrollArea(this);
        scroll->setObjectName("pageScroll");
        scroll->setWidget(treasurePanel_);
        scroll->setWidgetResizable(true);
        scroll->setFrameShape(QFrame::NoFrame);
        scroll->viewport()->setAutoFillBackground(false);
        scroll->viewport()->setStyleSheet(QStringLiteral("background-color: transparent;"));
        QPalette vp = scroll->viewport()->palette();
        vp.setColor(QPalette::Window, Qt::transparent);
        scroll->viewport()->setPalette(vp);
        scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        real = scroll;
        break;
    }
    case 6: {
        if (appearancePanel_) return;  // 已构建过，直接复用
        auto* tabs = new QTabWidget(this);
        tabs->setObjectName("settingsTabs");
        tabs->addTab(buildSettingsPage(), "扫描设置");
        appearancePanel_ = new AppearancePanel(this);
        tabs->addTab(appearancePanel_, "外观");
        connect(appearancePanel_, &AppearancePanel::themeApplied, this, [this](const ThemeConfig& cfg) {
            config_ = cfg;
            applyTheme(*static_cast<QApplication*>(qApp), cfg);
            if (background_) background_->setTheme(cfg);
            if (pie_) pie_->setAccentColor(QColor(cfg.primary()));
        });
        real = tabs;
        break;
    }
    }
    if (real) {
        QWidget* old = stack_->widget(row);
        if (old && old != real) {
            stack_->insertWidget(row, real);
            stack_->removeWidget(old);
            old->deleteLater();
        }
    }
}

void MainWindow::onNavChanged(int row)
{
    ensureLazyPage(row);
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
    scanCancel_.store(false);
    setWindowTitle("WeiYa - 正在扫描…");
    btnScan->setEnabled(false);
    btnClean->setEnabled(false);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);
    if (ring_) {
        ring_->setBusy(true);
        ring_->setValue(0);
        ring_->setCenterText("0%");
        ring_->setSubText("正在扫描…");
    }
    if (heroSub_) heroSub_->setText("正在扫描系统，请稍候…");
    statusLabel->setText("正在扫描…");

    const QSet<SubCategory> enabled = enabledSubs();
    const QStringList roots = rootsForSelectedDrive();
    const QString selectedDriveName = selectedDrive();

    auto* watcher = new QFutureWatcher<QList<ResultItem>>(this);
    connect(watcher, &QFutureWatcher<QList<ResultItem>>::finished, this, [this, watcher] {
        QList<ResultItem> all = watcher->result();
        // 统一风险分级打标：回填 risk / 理由，并按档位设置默认勾选
        applyRiskAssessment(all);
        QList<ResultItem> fileItems, procItems;
        for (const ResultItem& it : all) {
            if (it.category == Category::RunningProcess || it.category == Category::StartupEntry)
                procItems << it;
            else
                fileItems << it;
        }
        modelFile_->setItems(std::move(fileItems));
        modelProc_->setItems(std::move(procItems));
        updateEmptyState();
        updateProcessEmptyState();

        scanning_ = false;
        setWindowTitle("WeiYa");
        btnScan->setEnabled(true);
        btnClean->setEnabled(true);
        btnKill->setEnabled(true);
        btnDisable->setEnabled(true);
        if (ring_) {
            // 按结果分级着色：存在受保护条目→红，谨慎项较多→黄，其余→绿
            int locked = 0, caution = 0;
            for (const auto& it : modelFile_->visibleItems()) {
                if (it.risk == RiskLevel::Locked) ++locked;
                else if (it.risk == RiskLevel::Caution) ++caution;
            }
            QColor resultColor;
            QString verdict;
            if (locked > 0)      { resultColor = QColor("#FF453A"); verdict = "需关注"; }
            else if (caution >= 5) { resultColor = QColor("#FFB020"); verdict = "可清理"; }
            else                  { resultColor = QColor("#34C759"); verdict = "状态良好"; }
            ring_->setStatus(RingStatus::Done);
            ring_->setStatusColor(resultColor);
            ring_->setBusy(false);
            ring_->setValue(100);
            ring_->setCenterText("✓");
            ring_->setSubText(verdict);
        }
        const int total = modelFile_->totalCount() + modelProc_->totalCount();
        if (heroSub_) heroSub_->setText(QString("扫描完成，共发现 %1 项可清理 / 风险条目").arg(total));
        statusLabel->setText(QString("扫描完成，共 %1 项").arg(total));
        // 持久化上次扫描时间，供 hero 指标展示
        {
            QSettings s("WeiYa", "WeiYa");
            s.setValue("lastScanTime", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm"));
        }
        refreshSummary();
        refreshDriveCombo();
        refreshChart();
        refreshHeroMeta();
        watcher->deleteLater();
    });

    QFuture<QList<ResultItem>> future = QtConcurrent::run([=]() {
        QList<ResultItem> out;

        // 扫描器由 unique_ptr 持有，lambda 结束自动释放，避免每轮扫描泄漏实例。
        std::vector<std::unique_ptr<BaseScanner>> scanners;
        scanners.push_back(std::make_unique<EmptyFolderScanner>());
        scanners.push_back(std::make_unique<JunkFileScanner>());
        scanners.push_back(std::make_unique<LargeFileScanner>());
        scanners.push_back(std::make_unique<DuplicateFileScanner>());
        scanners.push_back(std::make_unique<IdleFileScanner>());
        scanners.push_back(std::make_unique<InstalledAppScanner>());
        scanners.push_back(std::make_unique<ProcessScanner>());
        scanners.push_back(std::make_unique<StartupScanner>());
        scanners.push_back(std::make_unique<ShortcutScanner>());
        scanners.push_back(std::make_unique<ChatCacheScanner>());
        scanners.push_back(std::make_unique<RegOrphanScanner>());
        scanners.push_back(std::make_unique<PrivacyTraceScanner>());

        // 外置阈值配置：大文件 / 重复文件 / 闲置分代 / 软件收录条数
        const rules::ScanThresholds th = rules::loadScanThresholds();

        scanTotal_ = static_cast<int>(scanners.size());
        scanDone_.store(0);
        auto progressCb = [this](int local) {
            const int done = scanDone_.load();
            const int overall = scanTotal_ > 0
                ? (done * 100 + local) / scanTotal_ : 100;
            emit progressChanged(qBound(0, overall, 99));
        };

        for (auto& s : scanners) {
            s->setRoots(roots);
            s->setEnabledSubs(enabled);
            if (auto* lfs = dynamic_cast<LargeFileScanner*>(s.get())) {
                lfs->setMinSizeMB(th.largeFileMinMB);
                lfs->setTopN(th.largeFileTopN);
            } else if (auto* dfs = dynamic_cast<DuplicateFileScanner*>(s.get())) {
                dfs->setMinSizeMB(th.duplicateMinMB);
            } else if (auto* idle = dynamic_cast<IdleFileScanner*>(s.get())) {
                idle->setActiveDays(th.idleActiveDays);
                idle->setLowDays(th.idleLowDays);
                idle->setOldDays(th.idleOldDays);
                idle->setMinSizeMB(th.idleMinMB);
                idle->setTopN(th.idleTopN);
            } else if (auto* ias = dynamic_cast<InstalledAppScanner*>(s.get())) {
                ias->setTopN(th.installedAppTopN);
            }
            // 单扫描器异常隔离：某个扫描器失败不拖垮整轮扫描。
            try {
                s->scan(out, progressCb);
            } catch (const std::exception& e) {
                qWarning("scanner %s failed: %s", typeid(*s).name(), e.what());
            } catch (...) {
                qWarning("scanner %s failed: unknown exception", typeid(*s).name());
            }
            scanDone_.fetch_add(1);
            if (scanCancel_.load()) break;  // 收到取消请求：跳过剩余扫描器
        }

        // 结果条数兜底：极端全盘扫描避免条目无限膨胀压垮模型与表格。
        constexpr int kMaxResultItems = 20000;
        if (out.size() > kMaxResultItems) out.erase(out.begin() + kMaxResultItems, out.end());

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
        auto* m = dc::makeMessageBox("information", this, "提示", "请先勾选要清理的项目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec();
        delete m;
        return;
    }

    const qint64 freed = modelFile_->selectedSize();
    int regOrphans = 0;
    for (const ResultItem& it : sel) {
        if (it.subCategory == SubCategory::RegOrphan) ++regOrphans;
    }
    QString note;
    if (regOrphans > 0) {
        note = QString("\n其中含 %1 项注册表卸载残留：删除前会自动导出 .reg 备份，可在备份目录中恢复。")
                   .arg(regOrphans);
    }
    auto* confirm = dc::makeMessageBox("question", this, "确认清理",
        QString("将清理勾选的 %1 项，预计释放 %2。%3\n文件会先移入回收站（可从回收站恢复），是否继续？")
            .arg(sel.size()).arg(fsutil::formatSize(freed)).arg(note),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    const int ret = confirm->exec();
    delete confirm;
    if (ret != QMessageBox::Yes) return;

    Cleaner cleaner;
    CleanReport report = cleaner.clean(sel);
    CleanHistory::append(report, sel);

    // 失败项附归因建议（占用 / 权限 / 不存在 / 保护）
    QString failDetail;
    if (!report.failedPaths.isEmpty()) {
        QStringList lines;
        for (int i = 0; i < report.failedPaths.size(); ++i) {
            const QString reason = i < report.failedReasons.size()
                ? report.failedReasons[i] : QStringLiteral("清理失败");
            lines << QStringLiteral("· %1\n  %2").arg(report.failedPaths[i], reason);
        }
        failDetail = "失败项：\n" + lines.join("\n");
    }

    auto* done = dc::makeMessageBox("information", this, "清理完成",
        QString("成功清理 %1 项，释放 %2；失败 %3 项。\n%4")
            .arg(report.success)
            .arg(fsutil::formatSize(report.freedBytes))
            .arg(report.failed)
            .arg(failDetail),
        QMessageBox::Ok, QMessageBox::Ok);
    done->exec();
    delete done;

    onScan();
}

// 一键安全清理：只勾选并清理 Safe 档（可再生缓存等），跳过谨慎/受保护项
void MainWindow::onSafeClean()
{
    QList<ResultItem> safe;
    for (const ResultItem& it : modelFile_->visibleItems()) {
        if (it.risk == RiskLevel::Safe) safe << it;
    }
    if (safe.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示",
            "当前没有可安全清理的项目。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    const qint64 freed = std::accumulate(safe.begin(), safe.end(), qint64(0),
        [](qint64 s, const ResultItem& it) { return s + it.sizeBytes; });

    auto* confirm = dc::makeMessageBox("question", this, "一键安全清理",
        QString("将清理 %1 项可再生缓存（共 %2），不影响账号、书签与个人文件。\n是否继续？")
            .arg(safe.size()).arg(fsutil::formatSize(freed)),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    const int ret = confirm->exec();
    delete confirm;
    if (ret != QMessageBox::Yes) return;

    Cleaner cleaner;
    CleanReport report = cleaner.clean(safe);
    CleanHistory::append(report, safe);

    QString failDetail;
    if (!report.failedPaths.isEmpty()) {
        QStringList lines;
        for (int i = 0; i < report.failedPaths.size(); ++i) {
            const QString reason = i < report.failedReasons.size()
                ? report.failedReasons[i] : QStringLiteral("清理失败");
            lines << QStringLiteral("· %1\n  %2").arg(report.failedPaths[i], reason);
        }
        failDetail = "失败项：\n" + lines.join("\n");
    }
    auto* done = dc::makeMessageBox("information", this, "清理完成",
        QString("成功清理 %1 项，释放 %2；失败 %3 项。\n%4")
            .arg(report.success).arg(fsutil::formatSize(report.freedBytes))
            .arg(report.failed).arg(failDetail),
        QMessageBox::Ok, QMessageBox::Ok);
    done->exec();
    delete done;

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
        const QString text = sel.isEmpty()
            ? "请先勾选要结束的进程。"
            : "勾选的条目不是运行进程，请在分类为「运行进程」的行勾选后再结束。";
        auto* m = dc::makeMessageBox("information", this, "提示", text, QMessageBox::Ok, QMessageBox::Ok);
        m->exec();
        delete m;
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
        // 使用进程树结束：子进程一并退出，避免代理类进程被守护重启。
        const QStringList pids = it.allPids.isEmpty()
            ? QStringList{ QString::number(it.pid) } : it.allPids;
        for (const QString& p : pids) {
            const quint64 pid = p.toULongLong();
            if (cleaner.killProcessTree(pid)) {
                ++ok;
                appendLog(QString("已结束进程：%1（PID %2）").arg(it.description).arg(pid));
            } else {
                ++fail;
                appendLog(QString("结束失败：%1（PID %2）").arg(it.description).arg(pid));
            }
        }
    }

    auto* m2 = dc::makeMessageBox("information", this, "结束进程",
        QString("成功结束 %1 个，失败 %2 个。").arg(ok).arg(fail),
        QMessageBox::Ok, QMessageBox::Ok);
    m2->exec();
    delete m2;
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
        const QString text = sel.isEmpty()
            ? "请先勾选要禁用的启动项。"
            : "勾选的条目不是启动项，请在分类为「启动项」的行勾选后再禁用。";
        auto* m = dc::makeMessageBox("information", this, "提示", text, QMessageBox::Ok, QMessageBox::Ok);
        m->exec();
        delete m;
        return;
    }

    Cleaner cleaner;
    CleanReport report = cleaner.disableStartups(startups);

    for (const QString& p : report.failedPaths) {
        appendLog(QString("禁用失败：%1").arg(p));
    }

    auto* m3 = dc::makeMessageBox("information", this, "禁用启动项",
        QString("成功禁用 %1 项，失败 %2 项。\n启动文件夹项已移入备份目录；"
                "服务与计划任务保留定义并记录备份，可随时恢复。")
            .arg(report.success).arg(report.failed),
        QMessageBox::Ok, QMessageBox::Ok);
    m3->exec();
    delete m3;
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
        QTimer::singleShot(600, progressProc_, &QWidget::hide);
        updateProcessEmptyState();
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

void MainWindow::toggleCheck(ResultModel* model, const QModelIndex& idx)
{
    if (!model || !idx.isValid()) return;
    const auto cur = static_cast<Qt::CheckState>(
        model->data(model->index(idx.row(), ResultModel::Check), Qt::CheckStateRole).toInt());
    const Qt::CheckState next = (cur == Qt::Checked) ? Qt::Unchecked : Qt::Checked;
    model->setData(model->index(idx.row(), ResultModel::Check), next, Qt::CheckStateRole);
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

void MainWindow::updateEmptyState()
{
    // 空态与结果表互斥：有条目显示表格，无条目显示引导空态
    if (emptyState_ && modelFile_) {
        const bool empty = modelFile_->totalCount() == 0;
        emptyState_->setVisible(empty);
        if (tableFile_) tableFile_->setVisible(!empty);
    }
}

void MainWindow::updateProcessEmptyState()
{
    if (procEmptyState_ && modelProc_) {
        const bool empty = modelProc_->totalCount() == 0;
        procEmptyState_->setVisible(empty);
        if (tableProc_) tableProc_->setVisible(!empty);
    }
}

void MainWindow::refreshSummary()
{
    const int sel = modelFile_->selectedItems().size();
    const QString size = fsutil::formatSize(modelFile_->selectedSize());
    summaryLabel->setText(QString("已选 %1 项，预计释放 %2").arg(sel).arg(size));
    if (heroSummary_) {
        heroSummary_->setText(sel > 0
            ? QString("已选 %1 项，预计可释放 %2").arg(sel).arg(size)
            : QString("勾选列表中的条目后，即可安全清理"));
    }
}

void MainWindow::refreshHeroMeta()
{
    if (heroLastScan_) {
        QSettings s("WeiYa", "WeiYa");
        const QString t = s.value("lastScanTime").toString();
        heroLastScan_->setText(t.isEmpty() ? "上次扫描：暂无记录" : QString("上次扫描：%1").arg(t));
    }
    if (heroGuard_ && chkGuard) {
        const bool on = chkGuard->isChecked();
        heroGuard_->setText(on ? "实时防护：已开启" : "实时防护：未开启");
        heroGuard_->setStyleSheet(on ? "color:#34C759;" : "color:#8A9BA9;");
    }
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

namespace {
// 边缘命中热区宽度（像素）
constexpr int kResizeMargin = 8;
} // namespace

int MainWindow::edgeAt(const QPoint& pos) const
{
    if (isMaximized()) return 0;
    int edges = 0;
    const QRect r = rect();
    if (pos.x() <= kResizeMargin)                 edges |= Qt::LeftEdge;
    if (pos.x() >= r.width()  - kResizeMargin)     edges |= Qt::RightEdge;
    if (pos.y() <= kResizeMargin)                 edges |= Qt::TopEdge;
    if (pos.y() >= r.height() - kResizeMargin)    edges |= Qt::BottomEdge;
    return edges;
}

void MainWindow::updateResizeCursor(int edges, QWidget* target)
{
    Qt::CursorShape shape = Qt::ArrowCursor;
    if (edges) {
        const bool h = (edges & (Qt::LeftEdge | Qt::RightEdge)) != 0;
        const bool v = (edges & (Qt::TopEdge | Qt::BottomEdge)) != 0;
        if (h && v)      shape = Qt::SizeFDiagCursor;
        else if (h)      shape = Qt::SizeHorCursor;
        else if (v)      shape = Qt::SizeVerCursor;
    }
    // 悬停在子控件上时，子控件光标会覆盖主窗口光标，必须两边都设
    setCursor(shape);
    if (target && target != this) target->setCursor(shape);
}

void MainWindow::doResize(const QPoint& globalPos)
{
    if (resizeEdges_ == 0) return;
    QRect g = resizeStartGeom_;
    const QPoint delta = globalPos - resizeStartGlobal_;

    if (resizeEdges_ & Qt::LeftEdge) {
        const int newX = g.left() + delta.x();
        const int newW = g.right() - newX;
        if (newW >= minimumWidth()) { g.setLeft(newX); }
    }
    if (resizeEdges_ & Qt::RightEdge) {
        const int newW = resizeStartGeom_.width() + delta.x();
        if (newW >= minimumWidth()) g.setRight(resizeStartGeom_.right() + delta.x());
    }
    if (resizeEdges_ & Qt::TopEdge) {
        const int newY = g.top() + delta.y();
        const int newH = g.bottom() - newY;
        if (newH >= minimumHeight()) { g.setTop(newY); }
    }
    if (resizeEdges_ & Qt::BottomEdge) {
        const int newH = resizeStartGeom_.height() + delta.y();
        if (newH >= minimumHeight()) g.setBottom(resizeStartGeom_.bottom() + delta.y());
    }
    setGeometry(g);
}

QPoint MainWindow::windowPos(QObject* obj, QMouseEvent* ev) const
{
    // 事件来自子控件时，把指针位置映射到主窗口坐标；否则直接用事件坐标
    if (auto* w = qobject_cast<QWidget*>(obj)) {
        if (w != this) return w->mapTo(this, ev->position().toPoint());
    }
    return ev->position().toPoint();
}

void MainWindow::installEventFilterOnSubtree(QObject* root)
{
    if (!root) return;
    if (root != this) {
        root->installEventFilter(this);
        // 子控件也必须开启鼠标跟踪，否则无按键时不派发 MouseMove，悬停光标更新不到
        if (auto* w = qobject_cast<QWidget*>(root)) w->setMouseTracking(true);
    }
    const auto children = root->children();
    for (QObject* c : children) installEventFilterOnSubtree(c);
}

bool MainWindow::handleResizeEvent(QObject* obj, QMouseEvent* ev)
{
    if (isMaximized()) return false;

    // 正在缩放：press/release/move 都优先交给缩放逻辑，不让子控件抢事件
    if (resizing_) {
        if (ev->type() == QEvent::MouseMove) {
            doResize(ev->globalPosition().toPoint());
            ev->accept();
            return true;
        }
        if (ev->type() == QEvent::MouseButtonRelease) {
            resizing_ = false;
            resizeEdges_ = 0;
            updateResizeCursor(0);
            ev->accept();
            return true;
        }
        return false;
    }

    const QPoint pos = windowPos(obj, ev);
    const int edges = edgeAt(pos);
    auto* target = qobject_cast<QWidget*>(obj);

    if (ev->type() == QEvent::MouseButtonPress && ev->button() == Qt::LeftButton && edges) {
        resizeEdges_ = edges;
        resizing_ = true;
        resizeStartGeom_ = frameGeometry();
        resizeStartGlobal_ = ev->globalPosition().toPoint();
        ev->accept();
        return true;
    }

    if (ev->type() == QEvent::MouseMove && !ev->buttons()) {
        // 悬停：命中边缘把缩放光标设到目标子控件上，离开边缘复位其光标
        updateResizeCursor(edges, target);
    }
    return false;
}

bool MainWindow::eventFilter(QObject* obj, QEvent* ev)
{
    if (ev->type() == QEvent::MouseButtonPress || ev->type() == QEvent::MouseMove ||
        ev->type() == QEvent::MouseButtonRelease) {
        if (auto* me = static_cast<QMouseEvent*>(ev)) {
            if (handleResizeEvent(obj, me)) return true;
        }
    }
    return QMainWindow::eventFilter(obj, ev);
}

bool MainWindow::isDragHandle(QWidget* w) const
{
    // 明确可交互的控件不参与窗口拖动（避免拖动时误触按钮 / 滚动列表 / 输入框等）
    static const QSet<QString> kInteractive = {
        QStringLiteral("QPushButton"), QStringLiteral("QToolButton"), QStringLiteral("QAbstractButton"),
        QStringLiteral("QLineEdit"), QStringLiteral("QTextEdit"), QStringLiteral("QPlainTextEdit"),
        QStringLiteral("QTextBrowser"), QStringLiteral("QComboBox"), QStringLiteral("QCheckBox"),
        QStringLiteral("QRadioButton"), QStringLiteral("QSlider"), QStringLiteral("QSpinBox"),
        QStringLiteral("QDoubleSpinBox"), QStringLiteral("QDial"),
        QStringLiteral("QListWidget"), QStringLiteral("QTreeWidget"), QStringLiteral("QTableWidget"),
        QStringLiteral("QListView"), QStringLiteral("QTreeView"), QStringLiteral("QTableView"),
        QStringLiteral("QAbstractItemView"), QStringLiteral("QScrollBar"), QStringLiteral("QTabBar"),
        QStringLiteral("QSplitter"), QStringLiteral("QMenu"), QStringLiteral("QMenuBar"),
        QStringLiteral("QScrollArea")
    };

    bool handle = false;
    while (w) {
        if (kInteractive.contains(QString::fromLatin1(w->metaObject()->className()))) return false;
        if (w->property("dragHandle").toBool()) handle = true;
        w = w->parentWidget();
    }
    return handle;
}

void MainWindow::mousePressEvent(QMouseEvent* ev)
{
    if (ev->button() == Qt::LeftButton) {
        const QPoint pos = ev->position().toPoint();
        QWidget* w = childAt(pos);
        if (isDragHandle(w)) {
            dragActive_ = true;
            dragPos_ = ev->globalPosition().toPoint() - frameGeometry().topLeft();
            ev->accept();
            return;
        }
    }
    QMainWindow::mousePressEvent(ev);
}

void MainWindow::mouseMoveEvent(QMouseEvent* ev)
{
    if (resizing_ && (ev->buttons() & Qt::LeftButton)) {
        doResize(ev->globalPosition().toPoint());
        ev->accept();
        return;
    }
    if (dragActive_ && (ev->buttons() & Qt::LeftButton)) {
        // 最大化状态下拖动先还原，再按指针位置移动。
        if (isMaximized()) {
            showNormal();
            const double ratio = ev->position().x() / double(width());
            dragPos_ = QPoint(int(width() * ratio), 0);
        }
        move(ev->globalPosition().toPoint() - dragPos_);
        ev->accept();
        return;
    }
    QMainWindow::mouseMoveEvent(ev);
}

void MainWindow::mouseReleaseEvent(QMouseEvent* ev)
{
    dragActive_ = false;
    resizing_ = false;
    resizeEdges_ = 0;
    updateResizeCursor(0);
    QMainWindow::mouseReleaseEvent(ev);
}

void MainWindow::mouseDoubleClickEvent(QMouseEvent* ev)
{
    if (ev->button() == Qt::LeftButton && isDragHandle(childAt(ev->position().toPoint()))) {
        btnMax_->click();
        return;
    }
    QMainWindow::mouseDoubleClickEvent(ev);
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

void MainWindow::buildTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) return;
    trayIcon_ = new QSystemTrayIcon(this);
    trayIcon_->setIcon(QIcon(QStringLiteral(":/icons/app_icon.png")));
    trayIcon_->setToolTip(QStringLiteral("WeiYa"));
    trayMenu_ = new QMenu(this);
    connect(trayMenu_, &QMenu::aboutToShow, this, &MainWindow::onTrayAboutToShow);
    trayIcon_->setContextMenu(trayMenu_);
    connect(trayIcon_, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::DoubleClick) showFromTray();
            });
    trayIcon_->show();
}

void MainWindow::refreshTrayMenu()
{
    if (!trayMenu_) return;
    trayMenu_->clear();

    auto* actShow = trayMenu_->addAction(QStringLiteral("打开主窗口"));
    connect(actShow, &QAction::triggered, this, &MainWindow::showFromTray);

    actFloating_ = trayMenu_->addAction(QStringLiteral("桌面挂件"));
    actFloating_->setCheckable(true);
    actFloating_->setChecked(floating_ != nullptr);
    connect(actFloating_, &QAction::toggled, this, &MainWindow::onToggleFloating);

    actAutoStart_ = trayMenu_->addAction(QStringLiteral("开机自启"));
    actAutoStart_->setCheckable(true);
    actAutoStart_->setChecked(treasure::isAutoStart());
    connect(actAutoStart_, &QAction::toggled, this, &MainWindow::onToggleAutoStart);

    auto* actUpdate = trayMenu_->addAction(QStringLiteral("检查更新"));
    connect(actUpdate, &QAction::triggered, this, &MainWindow::onCheckUpdate);

    HostsManagerWidget* hostWidget =
        treasurePanel_ ? treasurePanel_->findChild<HostsManagerWidget*>() : nullptr;
    QList<treasure::HostScheme> schemes;
    if (hostWidget) {
        schemes = hostWidget->schemesSnapshot();
    } else {
        schemes = treasure::loadSchemeSnapshot();
    }
    if (!schemes.isEmpty()) {
        trayMenu_->addSeparator();
        auto* schemeMenu = trayMenu_->addMenu(QStringLiteral("Hosts 方案"));
        for (const auto& s : schemes) {
            auto* act = schemeMenu->addAction(s.name);
            act->setCheckable(true);
            act->setChecked(s.enabled);
            const QString id = s.id;
            connect(act, &QAction::toggled, this, [hostWidget, id](bool on) {
                if (hostWidget) hostWidget->setSchemeEnabled(id, on);
            });
        }
    }

    trayMenu_->addSeparator();
    auto* actQuit = trayMenu_->addAction(QStringLiteral("退出"));
    connect(actQuit, &QAction::triggered, this, &QApplication::quit);
}

void MainWindow::onTrayAboutToShow()
{
    refreshTrayMenu();
}

void MainWindow::showFromTray()
{
    showNormal();
    raise();
    activateWindow();
}

void MainWindow::onToggleFloating()
{
    if (actFloating_->isChecked()) {
        if (!floating_) {
            floating_ = new FloatingWidget();
            floating_->show();
        }
    } else {
        if (floating_) {
            floating_->close();
            floating_->deleteLater();
            floating_ = nullptr;
        }
    }
}

void MainWindow::onToggleAutoStart(bool on)
{
    treasure::setAutoStart(on);
}

void MainWindow::onCheckUpdate()
{
    if (!checker_) {
        checker_ = new treasure::UpdateChecker(this);
        connect(checker_, &treasure::UpdateChecker::finished, this, [this](const treasure::UpdateInfo& info) {
            if (!info.error.isEmpty()) {
                makeMessageBox("warning", this, QStringLiteral("检查更新"),
                               QStringLiteral("检查更新失败：%1").arg(info.error))->exec();
                return;
            }
            if (info.hasUpdate) {
                auto* box = makeMessageBox("question", this, QStringLiteral("发现更新"),
                    QStringLiteral("最新版本 %1，是否前往下载？").arg(info.latestVersion));
                if (box->exec() == QMessageBox::Yes) {
                    QDesktopServices::openUrl(QUrl(info.url));
                }
            } else {
                makeMessageBox("information", this, QStringLiteral("检查更新"),
                               QStringLiteral("当前已是最新版本"))->exec();
            }
        });
    }
    checker_->check(QStringLiteral("2.4.0"));
}

void MainWindow::closeEvent(QCloseEvent* ev)
{
    scanCancel_.store(true);  // 通知后台扫描尽快退出剩余扫描器
    // 关闭主窗口时最小化到托盘（托盘菜单「退出」真正结束进程）
    if (trayIcon_ && trayIcon_->isVisible()) {
        hide();
        ev->ignore();
        return;
    }
    QMainWindow::closeEvent(ev);
}

} // namespace dc
