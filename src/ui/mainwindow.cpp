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
#include "sizedelegate.h"
#include "groupheaderdelegate.h"
#include "filesystemutil.h"
#include "riskassessor.h"
#include "feedbackstore.h"
#include "healthreport.h"
#include "automainconfig.h"
#include "systeminfo.h"
#include "systemmetrics.h"
#include "metricminichart.h"
#include "dirsnapshot.h"
#include "dirchangedialog.h"
#include "treemapwidget.h"
#include "processtreepanel.h"
#include "historytrendchart.h"
#include "cleaner/cleanhistory.h"
#include "cleaner/cleaner.h"
#include "cleaner/cleanhistory.h"
#include "common/ruleconfig.h"
#include "automainconfig.h"

#include <QLoggingCategory>
#include <QMutex>
#include <QMutexLocker>
#include <QtConcurrent>
#include <QFutureSynchronizer>
Q_LOGGING_CATEGORY(weiyaScan, "weiya.scan")

#include <QSizePolicy>

#include "scanner/basescanner.h"
#include "scanner/emptyfolderscanner.h"
#include "scanner/junkfilescanner.h"
#include "scanner/largefilescanner.h"
#include "scanner/duplicatefilescanner.h"
#include "scanner/similarimagescanner.h"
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
#include "navdelegate.h"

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
#include <QFileInfo>
#include <QProcess>
#include <QSvgRenderer>
#include <QPainter>
#include <utility>
#include <QListWidgetItem>
#include <QStackedWidget>
#include <QTabWidget>
#include <QAction>
#include <QDesktopServices>
#include <QMenu>
#include <QClipboard>
#include <QShortcut>
#include <QKeySequence>
#ifdef _WIN32
#include <windows.h>
#endif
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
    {SubCategory::SimilarImage,   false},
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
    buildToast();
    setupAutoMainTimer();
    buildTray();
    setupShortcuts();
    setWindowTitle("WeiYa");
    resize(1280, 800);
}

void MainWindow::buildToast()
{
    toast_ = new QLabel(this);
    toast_->setObjectName("toast");
    toast_->setAlignment(Qt::AlignCenter);
    toast_->setWordWrap(true);
    toast_->setVisible(false);
    toast_->setMargin(12);
    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, this, [this] { if (toast_) toast_->hide(); });
}

void MainWindow::showToast(const QString& message, bool ok)
{
    if (!toast_) return;
    toast_->setText(message);
    toast_->setProperty("ok", ok);
    toast_->style()->unpolish(toast_);
    toast_->style()->polish(toast_);
    toast_->adjustSize();
    // 水平居中、底部安全区上方
    int x = (width() - toast_->width()) / 2;
    int y = height() - toast_->height() - 56;
    toast_->move(x, qMax(24, y));
    toast_->raise();
    toast_->show();
    toastTimer_->start(2600);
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
    // 侧栏两级缩进：分组头顶格，下级条目右缩进，由导航委托统一绘制
    {
        const QColor navText = QApplication::palette().color(QPalette::Text);
        const QColor navGroup = config_.isLight() ? QColor("#6B7D8D") : QColor("#8A9BAC");
        nav_->setItemDelegate(new dc::NavDelegate(navText, navGroup, this));
    }
    // 导航按「存储 / 隐私 / 系统工具」分段；分组头不可选，导航项 UserRole 存 stack 索引，
    // 避免分组头与 stack 页索引错位。
    struct NavEntry { QString label; QString icon; int stack; };
    struct NavGroup { QString title; QString icon; QList<NavEntry> entries; };
    const QList<NavGroup> navGroups = {
        { QStringLiteral("存储"), ":/icons/clean.svg", {
            { QStringLiteral("电脑清理"),   ":/icons/clean.svg",    0 },
            { QStringLiteral("进程与启动"), ":/icons/process.svg", 1 },
            { QStringLiteral("软件管理"),   ":/icons/app.svg",      2 },
            { QStringLiteral("文件检索"),    ":/icons/search.svg",   3 },
        }},
        { QStringLiteral("隐私"), ":/icons/profile.svg", {
            { QStringLiteral("个人资料"),   ":/icons/profile.svg", 4 },
        }},
        { QStringLiteral("系统工具"), ":/icons/settings.svg", {
            { QStringLiteral("百宝箱"),      ":/icons/gift.svg",    5 },
            { QStringLiteral("设置"),       ":/icons/settings.svg", 6 },
        }},
    };
    const QColor groupColor = config_.isLight() ? QColor("#6B7D8D") : QColor("#8A9BAC");
    for (const NavGroup& g : navGroups) {
        // 分组头：原生条目 + 小图标 + 弱化标题，与下方导航条目拉开层级
        auto* gh = new QListWidgetItem(
            QIcon(tintedSvgIcon(g.icon, groupColor, QSize(15, 15))), g.title);
        gh->setFlags(Qt::NoItemFlags);
        gh->setData(Qt::UserRole + 1, 0); // 0 = 分组头
        gh->setForeground(groupColor);
        QFont ghFont = gh->font();
        ghFont.setPointSize(11);
        ghFont.setBold(true);
        gh->setFont(ghFont);
        gh->setData(Qt::UserRole + 2, QStringLiteral("groupHeader"));
        nav_->addItem(gh);
        for (const NavEntry& e : g.entries) {
            auto* it = new QListWidgetItem(QIcon(e.icon), e.label);
            it->setData(Qt::UserRole, e.stack);
            it->setData(Qt::UserRole + 1, 1); // 1 = 导航项
            nav_->addItem(it);
        }
    }
    // 默认落到第一个导航项（电脑清理），跳过分组头。
    for (int i = 0; i < nav_->count(); ++i) {
        if (nav_->item(i)->data(Qt::UserRole + 1).toInt() == 1) {
            nav_->setCurrentRow(i);
            break;
        }
    }
    sideLayout->addWidget(nav_, 1);

    // 侧栏底部独立留白条：填满菜单列表到脚注之间的空余，作为可靠的拖动手柄。
    // QListWidget 自身的空白占位会吃鼠标事件，无法靠它做拖动区，故用独立 Expanding 空白条承接。
    auto* sideSpacer = new QWidget(sideWidget);
    sideSpacer->setObjectName("sideSpacer");
    sideSpacer->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);
    sideSpacer->setProperty("dragHandle", true);
    sideLayout->addWidget(sideSpacer);

    // 底部脚注：标注版本
    auto* sideFooter = new QLabel("v0.4.0 · 绿色版", sideWidget);
    sideFooter->setObjectName("sideFooter");
    sideFooter->setProperty("dragHandle", true);   // 脚注空白处同样可拖动窗口
    sideFooter->setAlignment(Qt::AlignCenter);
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

    // ---- 首页设备状态采样定时器（CPU/内存/磁盘/网络）----
    sampler_ = new MetricsSampler();
    metricTimer_ = new QTimer(this);
    metricTimer_->setInterval(2000);
    connect(metricTimer_, &QTimer::timeout, this, &MainWindow::refreshMetrics);
    metricTimer_->start();
    refreshMetrics();

    connect(nav_, &QListWidget::currentRowChanged, this, &MainWindow::onNavChanged);
    connect(btnScan, &QPushButton::clicked, this, &MainWindow::onScan);
    connect(btnSafeClean, &QPushButton::clicked, this, &MainWindow::onSafeClean);
    connect(btnRecommend, &QPushButton::clicked, this, &MainWindow::onRecommend);
    connect(btnClean, &QPushButton::clicked, this, &MainWindow::onClean);
    connect(btnHistory_, &QPushButton::clicked, this, [this] {
        HistoryDialog dlg(this);
        dlg.exec();
    });
    connect(btnReport_, &QPushButton::clicked, this, [this] {
        if (!modelFile_ || modelFile_->totalCount() == 0) {
            showToast("暂无扫描结果，请先开始扫描", false);
            return;
        }
        const QString path = HealthReport::exportToFile(modelFile_->itemsConst(), this);
        if (!path.isEmpty()) showToast("体检报告已导出：" + path, true);
    });
    connect(btnDirChange_, &QPushButton::clicked, this, [this] {
        if (lastDirChanges_.isEmpty()) { showToast("暂无空间变化数据，请先扫描", false); return; }
        DirChangeDialog dlg(lastDirChanges_, this);
        dlg.exec();
    });
    connect(btnKill, &QPushButton::clicked, this, &MainWindow::onKillProcess);
    connect(btnDisable, &QPushButton::clicked, this, &MainWindow::onDisableStartup);
    connect(btnRefreshProc_, &QPushButton::clicked, this, &MainWindow::onRefreshProcess);
    connect(btnSelectAll, &QPushButton::clicked, this, [this] { onSelectAll(0); });
    connect(btnSelectAllSub, &QPushButton::clicked, this, [this] { onSelectAllSub(0); });
    connect(chkGuard, &QCheckBox::toggled, this, [this](bool on) {
        if (on) { guardTimer->start(); statusLabel->setText("后台守护已开启"); }
        else    { guardTimer->stop();  statusLabel->setText("后台守护已关闭"); }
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
    // 过滤 / 排序 / 关键词导致可见集变化时，同步刷新三笔账概览卡与健康分。
    connect(modelFile_, &ResultModel::visibleChanged, this, [this] { refreshOverview(); });
    // 进程 / 启动表：点击整行同样切换勾选
    connect(tableProc_, &QTableView::clicked, this, [this](const QModelIndex& idx) {
        toggleCheck(modelProc_, idx);
    });
    // 点击整行任意位置即切换该行勾选（含复选框区域与行内文字），
    // 不再依赖单独点指示器。
    connect(tableFile_, &QTableView::clicked, this, [this](const QModelIndex& idx) {
        // 分组头点击：展开 / 收起该分组；条目行点击：切换勾选。
        if (modelFile_->data(idx, ResultModel::RowTypeRole).toInt() == 1) {
            modelFile_->toggleGroup(idx.row());
            return;
        }
        toggleCheck(modelFile_, idx);
    });
    connect(this, &MainWindow::progressChanged, this, [this](int value) {
        scanProgress_ = value;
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
        const int target = parts.value(0).toInt();
        for (int r = 0; r < nav_->count(); ++r) {
            if (nav_->item(r)->data(Qt::UserRole).toInt() == target) {
                nav_->setCurrentRow(r);
                onNavChanged(r);
                if (parts.size() > 1) {
                    if (auto* tabs = qobject_cast<QTabWidget*>(stack_->widget(target))) {
                        const int tab = parts.value(1).toInt();
                        if (tab >= 0 && tab < tabs->count()) tabs->setCurrentIndex(tab);
                    }
                }
                break;
            }
        }
    }
}

QWidget* MainWindow::buildCleanPage()
{
    auto* page = new QScrollArea(this);
    page->setObjectName("pageScroll");
    page->setWidgetResizable(true);
    page->setFrameShape(QFrame::NoFrame);
    page->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget;
    auto* layout = new QVBoxLayout(content);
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
    btnClean     = new QPushButton("清理所选", this);
    btnClean->setObjectName("danger");
    btnClean->setFixedHeight(36);
    btnSafeClean = new QPushButton("一键安全清理", this);
    btnSafeClean->setObjectName("primary");
    btnSafeClean->setFixedHeight(36);
    btnRecommend = new QPushButton("推荐清理", this);
    btnRecommend->setFixedHeight(36);
    btnSelectAll = new QPushButton("全选", this);
    btnSelectAll->setFixedHeight(34);
    btnHistory_  = new QPushButton("清理记录", this);
    btnHistory_->setFixedHeight(34);
    btnReport_   = new QPushButton("体检报告", this);
    btnReport_->setFixedHeight(34);
    btnDirChange_ = new QPushButton("空间变化", this);
    btnDirChange_->setFixedHeight(34);
    btnClean->setEnabled(false);
    btnSafeClean->setEnabled(false);
    btnRecommend->setEnabled(false);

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
    heroGuard_ = new QLabel("后台守护：未开启", heroCard);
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

    // 三笔账概览卡：可释放 / 待确认 / 受保护（条数 + 体量）
    auto* statRow = new QHBoxLayout;
    statRow->setSpacing(12);
    auto makeStatCard = [this](const QString& title, const QColor& accent,
                               QLabel*& countLb, QLabel*& sizeLb) {
        auto* card = new QFrame;
        card->setObjectName("statCard");
        auto* col = new QVBoxLayout(card);
        col->setContentsMargins(14, 12, 14, 12);
        col->setSpacing(6);
        auto* titleLb = new QLabel(title, card);
        titleLb->setObjectName("statTitle");
        titleLb->setStyleSheet(QString("color: %1;").arg(accent.name()));
        countLb = new QLabel("0 项", card);
        countLb->setObjectName("statCount");
        sizeLb = new QLabel("0 B", card);
        sizeLb->setObjectName("statSize");
        col->addWidget(titleLb);
        col->addWidget(countLb);
        col->addWidget(sizeLb);
        return card;
    };
    statRow->addWidget(makeStatCard("可释放缓存", QColor("#34C759"), cardReleaseCount_, cardReleaseSize_));
    statRow->addWidget(makeStatCard("待确认", QColor("#FFB020"), cardCautionCount_, cardCautionSize_));
    statRow->addWidget(makeStatCard("受保护", QColor("#FF453A"), cardLockedCount_, cardLockedSize_));
    heroText->addLayout(statRow);

    auto* heroBtns = new QHBoxLayout;
    heroBtns->setSpacing(10);
    // 主次分层：一键安全清理为主按钮，扫描/推荐为次要，清理所选为危险操作次按钮。
    heroBtns->addWidget(btnSafeClean);
    heroBtns->addWidget(btnScan);
    heroBtns->addWidget(btnRecommend);
    heroBtns->addWidget(btnClean);
    heroBtns->addStretch(1);
    heroText->addSpacing(10);
    heroText->addLayout(heroBtns);

    // 清理进度行：默认隐藏，清理进行中展示进度条与当前处理项。
    auto* cleanRow = new QHBoxLayout;
    cleanRow->setSpacing(10);
    cleanProgress_ = new AnimatedProgressBar(heroCard);
    cleanProgress_->setRange(0, 100);
    cleanProgress_->setValue(0);
    cleanProgress_->setTextVisible(false);
    cleanProgress_->setFixedHeight(8);
    cleanStatus_ = new QLabel("", heroCard);
    cleanStatus_->setObjectName("secondary");
    cleanRow->addWidget(cleanProgress_, 1);
    cleanRow->addWidget(cleanStatus_);
    cleanRow->setContentsMargins(0, 4, 0, 0);
    cleanProgress_->hide();
    cleanStatus_->hide();
    heroText->addLayout(cleanRow);

    heroRow->addLayout(heroText, 1);
    layout->addWidget(heroCard);

    // 首页信息双列网格：左列 2×2 设备状态卡，右列清理历史趋势（借鉴 Argus / MangoDisk 首页）。
    auto makeMetricCard = [this](const QString& title, const QColor& accent,
                                 QLabel*& valueLb, QLabel*& subLb, MetricMiniChart*& chart,
                                 const QColor& line) {
        auto* card = new QFrame;
        card->setObjectName("statCard");
        auto* col = new QVBoxLayout(card);
        col->setContentsMargins(14, 12, 14, 10);
        col->setSpacing(4);
        auto* titleLb = new QLabel(title, card);
        titleLb->setObjectName("statTitle");
        titleLb->setStyleSheet(QString("color: %1;").arg(accent.name()));
        valueLb = new QLabel("--", card);
        valueLb->setObjectName("statCount");
        subLb = new QLabel("", card);
        subLb->setObjectName("statSize");
        chart = new MetricMiniChart(card);
        chart->setColor(line, QColor(line.red(), line.green(), line.blue(), 60));
        col->addWidget(titleLb);
        col->addWidget(valueLb);
        col->addWidget(subLb);
        col->addWidget(chart);
        return card;
    };

    auto* infoRow = new QHBoxLayout;
    infoRow->setSpacing(12);
    auto* leftGrid = new QGridLayout;
    leftGrid->setSpacing(12);
    leftGrid->addWidget(makeMetricCard("CPU 占用", QColor("#5AA0FF"), metricCpuValue_, metricCpuSub_, metricCpuChart_, QColor("#5AA0FF")), 0, 0);
    leftGrid->addWidget(makeMetricCard("内存占用", QColor("#40C882"), metricMemValue_, metricMemSub_, metricMemChart_, QColor("#40C882")), 0, 1);
    leftGrid->addWidget(makeMetricCard("系统盘占用", QColor("#B08CFF"), metricDiskValue_, metricDiskSub_, metricDiskChart_, QColor("#B08CFF")), 1, 0);
    leftGrid->addWidget(makeMetricCard("网络速率", QColor("#48C9E0"), metricNetValue_, metricNetSub_, metricNetChart_, QColor("#48C9E0")), 1, 1);

    // 清理历史趋势：近 N 次释放空间曲线（数据来自 clean-history.json）。
    auto* trendCard = new QFrame;
    trendCard->setObjectName("card");
    auto* trendCol = new QVBoxLayout(trendCard);
    trendCol->setContentsMargins(16, 12, 16, 12);
    trendCol->setSpacing(6);
    auto* trendTitle = new QLabel("清理历史趋势", trendCard);
    trendTitle->setObjectName("statTitle");
    trendChart_ = new HistoryTrendChart(trendCard);
    trendChart_->setMinimumHeight(110);
    trendCol->addWidget(trendTitle);
    trendCol->addWidget(trendChart_);

    infoRow->addLayout(leftGrid, 3);
    infoRow->addWidget(trendCard, 2);
    layout->addLayout(infoRow);
    refreshTrendChart();


    // 筛选工具条：下拉 + 搜索，右侧为全选 / 清理记录
    auto* toolCard = new QFrame;
    toolCard->setObjectName("card");
    auto* toolCol = new QVBoxLayout(toolCard);
    toolCol->setContentsMargins(16, 12, 16, 12);
    toolCol->setSpacing(10);

    comboDim = new QComboBox(this);
    comboDim->addItem("按大类");
    comboDim->addItem("按子类");
    comboDim->addItem("按应用");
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
    filterRow->addWidget(btnReport_);
    filterRow->addWidget(btnDirChange_);
    filterRow->addWidget(btnHistory_);

    toolCol->addLayout(filterRow);

    // 深清理分组药丸行：8 个可读大类，色点 + 名称 + 预估体量 / 条数
    groupRow_ = new QHBoxLayout;
    groupRow_->setSpacing(8);
    groupRow_->setContentsMargins(0, 0, 0, 0);
    toolCol->addLayout(groupRow_);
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
    // 名称列：分组头行用三角箭头 + 加粗标题的专用委托，普通条目走默认渲染。
    tableFile_->setItemDelegateForColumn(ResultModel::Name,
        new GroupHeaderDelegate(QColor(config_.primary()), tableFile_));
    // 大小列：文字 + 归一化占用条
    tableFile_->setItemDelegateForColumn(ResultModel::Size,
        new SizeDelegate(QColor(config_.primary()), tableFile_));
    // 路径 / 说明为辅助信息，用弱化色渲染，突出名称列
    auto* muted = new MutedTextDelegate(
        config_.isLight() ? QColor("#5A6B7B") : QColor("#8A9BA9"), tableFile_);
    tableFile_->setItemDelegateForColumn(ResultModel::Path, muted);
    tableFile_->setItemDelegateForColumn(ResultModel::Desc, muted);
    tableFile_->setItemDelegateForColumn(ResultModel::Risk, new RiskDelegate(tableFile_));
    tableFile_->setColumnWidth(ResultModel::Check, 46);
    tableFile_->setColumnWidth(ResultModel::Name, 180);
    tableFile_->setColumnWidth(ResultModel::Category, 96);
    tableFile_->setColumnWidth(ResultModel::Size, 110);
    tableFile_->setColumnWidth(ResultModel::LastUsed, 100);
    tableFile_->setColumnWidth(ResultModel::Advice, 92);
    tableFile_->setColumnWidth(ResultModel::Risk, 104);
    // 行高留足，保证勾选指示器纵向有足够点击空间
    tableFile_->verticalHeader()->setDefaultSectionSize(34);
    auto* hfFile = tableFile_->horizontalHeader();
    hfFile->setSectionResizeMode(ResultModel::Path, QHeaderView::Stretch);
    hfFile->setSectionResizeMode(ResultModel::Desc, QHeaderView::Stretch);

    // 行操作右键菜单：打开所在目录 / 复制路径 / 反馈标记。
    tableFile_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(tableFile_, &QTableView::customContextMenuRequested,
            this, &MainWindow::onFileContextMenu);

    pie_ = new PieChartWidget(this);
    pie_->setMinimumWidth(280);
    pie_->setAccentColor(QColor(config_.primary()));
    treemap_ = new TreemapWidget(this);
    chartStack_ = new QStackedWidget(this);
    chartStack_->addWidget(pie_);
    chartStack_->addWidget(treemap_);
    btnChartMode_ = new QPushButton("矩形图", this);
    btnChartMode_->setFixedHeight(28);
    btnChartMode_->setFlat(true);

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
    auto* modeRow = new QHBoxLayout;
    modeRow->addStretch(1);
    modeRow->addWidget(btnChartMode_);
    pieCardLayout->addLayout(modeRow);
    pieCardLayout->addWidget(chartStack_, 1);
    connect(btnChartMode_, &QPushButton::clicked, this, [this] {
        chartAsTree_ = !chartAsTree_;
        chartStack_->setCurrentWidget(chartAsTree_ ? static_cast<QWidget*>(treemap_)
                                                    : static_cast<QWidget*>(pie_));
        btnChartMode_->setText(chartAsTree_ ? "环形图" : "矩形图");
    });

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(tableCard);
    splitter->addWidget(pieCard);
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 0);
    // 滚动页内拆分器按内容高度排布，保底最小高度，避免结果表被压得过矮
    splitter->setMinimumHeight(360);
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
    page->setWidget(content);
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
    btnProcList_ = new QPushButton("列表", this);
    btnProcTree_ = new QPushButton("进程树", this);
    btnProcList_->setCheckable(true);
    btnProcTree_->setCheckable(true);
    btnProcList_->setChecked(true);
    btnProcList_->setFixedHeight(34);
    btnProcTree_->setFixedHeight(34);
    btnKill->setFixedHeight(34);
    btnDisable->setFixedHeight(34);
    btnRefreshProc_->setFixedHeight(34);
    chkGuard   = new QCheckBox("后台常驻守护（自动结束可禁用候选）", this);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);

    toolRow->addWidget(btnKill);
    toolRow->addWidget(btnDisable);
    toolRow->addWidget(btnRefreshProc_);
    toolRow->addWidget(btnProcList_);
    toolRow->addWidget(btnProcTree_);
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
    auto* mutedProc = new MutedTextDelegate(
        config_.isLight() ? QColor("#5A6B7B") : QColor("#8A9BA9"), tableProc_);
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

    // 列表 / 进程树双视图切换：页 0 为既有聚合表，页 1 为父子层级树 + 详情。
    procStack_ = new QStackedWidget(this);
    procStack_->addWidget(tableProc_);
    procTreePanel_ = new ProcessTreePanel(this);
    procStack_->addWidget(procTreePanel_);

    auto* tableCard = new QFrame;
    tableCard->setObjectName("card");
    auto* tableCardLayout = new QVBoxLayout(tableCard);
    tableCardLayout->setContentsMargins(12, 12, 12, 12);
    tableCardLayout->addWidget(progressProc_);
    tableCardLayout->addWidget(procStack_, 1);

    connect(btnProcList_, &QPushButton::clicked, this, [this] {
        btnProcList_->setChecked(true);
        btnProcTree_->setChecked(false);
        procStack_->setCurrentWidget(tableProc_);
    });
    connect(btnProcTree_, &QPushButton::clicked, this, [this] {
        btnProcTree_->setChecked(true);
        btnProcList_->setChecked(false);
        procStack_->setCurrentWidget(procTreePanel_);
        procTreePanel_->refresh();
    });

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
    divider->setStyleSheet("background: rgba(128,140,150,0.25); max-height: 1px; border: none;");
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

    // 定时空闲自动维护：只清 Safe 档可再生缓存，不碰谨慎/受保护项。
    auto* autoCard = new QFrame;
    autoCard->setObjectName("card");
    auto* autoLayout = new QVBoxLayout(autoCard);
    autoLayout->setContentsMargins(20, 18, 20, 18);
    autoLayout->setSpacing(10);
    auto* autoTitle = new QLabel("定时自动维护", this);
    autoTitle->setObjectName("cardTitle");
    autoLayout->addWidget(autoTitle);
    auto* autoHint = new QLabel("空闲时段自动清理可再生缓存（不触碰个人资料、大文件、重复与闲置文件）。", this);
    autoHint->setObjectName("secondary");
    autoHint->setWordWrap(true);
    autoLayout->addWidget(autoHint);

    auto* autoRow = new QHBoxLayout;
    autoRow->setSpacing(10);
    chkAutoMain_ = new QCheckBox("开启定时维护", this);
    spinAutoMain_ = new QSpinBox(this);
    spinAutoMain_->setSuffix(" 分钟");
    spinAutoMain_->setRange(15, 1440);
    spinAutoMain_->setFixedWidth(120);
    auto* intervalLabel = new QLabel("触发间隔", this);
    autoRow->addWidget(chkAutoMain_);
    autoRow->addWidget(intervalLabel);
    autoRow->addWidget(spinAutoMain_);
    autoRow->addStretch(1);
    autoLayout->addLayout(autoRow);
    layout->addWidget(autoCard);

    // 快捷键一览：应用内快捷键 + 全局热键。
    auto* keyCard = new QFrame;
    keyCard->setObjectName("card");
    auto* keyLayout = new QVBoxLayout(keyCard);
    keyLayout->setContentsMargins(20, 18, 20, 18);
    keyLayout->setSpacing(10);
    auto* keyTitle = new QLabel("快捷键", this);
    keyTitle->setObjectName("cardTitle");
    keyLayout->addWidget(keyTitle);

    auto* keyGrid = new QGridLayout;
    keyGrid->setHorizontalSpacing(24);
    keyGrid->setVerticalSpacing(8);
    struct KeyRow { QString seq; QString desc; };
    const QList<KeyRow> keys = {
        { QStringLiteral("Ctrl+R"),       QStringLiteral("开始扫描") },
        { QStringLiteral("Ctrl+Shift+C"),  QStringLiteral("一键安全清理") },
        { QStringLiteral("Esc"),           QStringLiteral("隐藏到托盘") },
        { QStringLiteral("Alt+Shift+W"),   QStringLiteral("全局热键：显示 / 隐藏主窗口") },
    };
    for (int i = 0; i < keys.size(); ++i) {
        auto* seq = new QLabel(keys[i].seq, this);
        seq->setStyleSheet("font-weight: 600;");
        auto* desc = new QLabel(keys[i].desc, this);
        desc->setObjectName("secondary");
        keyGrid->addWidget(seq, i, 0);
        keyGrid->addWidget(desc, i, 1);
    }
    keyLayout->addLayout(keyGrid);
    layout->addWidget(keyCard);

    layout->addStretch(1);

    // 载入已保存的自动维护偏好
    const automain::Config acfg = automain::Config::load();
    chkAutoMain_->setChecked(acfg.enabled);
    spinAutoMain_->setValue(acfg.intervalMinutes);

    connect(chkAutoMain_, &QCheckBox::toggled, this, [this](bool on) {
        automain::Config c = automain::Config::load();
        c.enabled = on;
        c.intervalMinutes = spinAutoMain_->value();
        c.save();
        setupAutoMainTimer();
    });
    connect(spinAutoMain_, qOverload<int>(&QSpinBox::valueChanged), this, [this](int v) {
        automain::Config c = automain::Config::load();
        c.intervalMinutes = v;
        c.save();
        setupAutoMainTimer();
    });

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
    QListWidgetItem* it = nav_->item(row);
    if (!it) return;
    // 分组头不可选、不参与页切换；导航项经 UserRole 取 stack 索引。
    if (it->data(Qt::UserRole + 1).toInt() == 0) return;
    const int stackIdx = it->data(Qt::UserRole).toInt();
    ensureLazyPage(stackIdx);
    if (stack_) stack_->setCurrentIndex(stackIdx);
    // 切回电脑清理页时还原后台扫描的进度环 / 按钮状态；后台任务本身一直在跑，
    // 不会因页面切换而暂停或丢失进度。
    if (stackIdx == 0) restoreScanUi();
    // 切回清理页后兜底重启进度环动画：showEvent 的可见性判定时序可能滞后，
    // 这里在页面切换完成后主动再刷新一次定时器状态，确保忙碌态扫光持续转动。
    if (ring_) ring_->refreshTimer();
    if (searchPanel_ && stack_->currentWidget() == searchPanel_) {
        searchPanel_->rebuildIfEmpty();
    }
    if (appPanel_ && stack_->currentWidget() == appPanel_) {
        appPanel_->refreshIfEmpty();
    }
}

void MainWindow::restoreScanUi()
{
    if (!scanning_) return;
    if (ring_) {
        ring_->setBusy(true);
        ring_->setValue(scanProgress_);
        ring_->setCenterText(QString::number(scanProgress_) + "%");
        ring_->setSubText(scanStatusText_.isEmpty() ? "正在扫描…" : scanStatusText_);
    }
    if (heroSub_) heroSub_->setText(scanStatusText_.isEmpty()
        ? "正在扫描系统，请稍候…" : scanStatusText_);
    if (btnScan) btnScan->setEnabled(false);
    if (btnClean) btnClean->setEnabled(false);
    if (btnSafeClean) btnSafeClean->setEnabled(false);
    if (btnRecommend) btnRecommend->setEnabled(false);
    if (btnKill) btnKill->setEnabled(false);
    if (btnDisable) btnDisable->setEnabled(false);
    // 扫描进行中模型仍为空：显示「扫描中」引导态，隐藏初始「尚未扫描」空态，避免误判卡住。
    if (emptyState_) {
        emptyState_->setVisible(false);
        if (tableFile_) tableFile_->setVisible(false);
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
    btnSafeClean->setEnabled(false);
    btnRecommend->setEnabled(false);
    btnKill->setEnabled(false);
    btnDisable->setEnabled(false);
    if (ring_) {
        ring_->setBusy(true);
        ring_->setValue(0);
        ring_->setCenterText("0%");
        ring_->setSubText("正在扫描…");
    }
    if (heroSub_) heroSub_->setText("正在扫描系统，请稍候…");
    scanStatusText_ = "正在扫描系统，请稍候…";
    scanProgress_ = 0;
    statusLabel->setText("正在扫描…");

    const QSet<SubCategory> enabled = enabledSubs();
    const QStringList roots = rootsForSelectedDrive();
    const QString selectedDriveName = selectedDrive();

    // 结果在 UI 线程落地：scanFinished 经队列连接回到本线程，避免跨线程直接写模型。
    connect(this, &MainWindow::scanFinished, this, [this](QList<ResultItem> all) {
        applyRiskAssessment(all);
        QList<ResultItem> fileItems, procItems;
        for (const ResultItem& it : all) {
            if (it.category == Category::RunningProcess || it.category == Category::StartupEntry)
                procItems << it;
            else
                fileItems << it;
        }
        // 目录占用快照：与上次扫描对比生成目录变化清单，并落盘本次快照
        {
            const auto prevSnap = DirSnapshot::load();
            const auto curSnap  = DirSnapshot::aggregate(all);
            lastDirChanges_ = DirSnapshot::diff(prevSnap, curSnap);
            DirSnapshot::save(curSnap);
        }
        modelFile_->setItems(std::move(fileItems));
        modelProc_->setItems(std::move(procItems));
        updateEmptyState();
        updateProcessEmptyState();

        scanning_ = false;
        scanProgress_ = 100;
        scanStatusText_.clear();
        setWindowTitle("WeiYa");
        btnScan->setEnabled(true);
        btnClean->setEnabled(true);
        btnSafeClean->setEnabled(true);
        btnRecommend->setEnabled(true);
        btnKill->setEnabled(true);
        btnDisable->setEnabled(true);
        refreshSummary();
        refreshDriveCombo();
        refreshChart();
        refreshHeroMeta();
        const int total = modelFile_->totalCount() + modelProc_->totalCount();
        if (heroSub_) heroSub_->setText(QString("扫描完成，共发现 %1 项可清理 / 风险条目").arg(total));
        statusLabel->setText(QString("扫描完成，共 %1 项").arg(total));
        // 持久化上次扫描时间，供 hero 指标展示
        {
            QSettings s("WeiYa", "WeiYa");
            s.setValue("lastScanTime", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm"));
        }
        // 概览卡与健康分由 refreshSummary 内的 refreshOverview 统一刷新；
        // 此处再按结果分级着色进度环（覆盖扫描中/完成态）。
        if (ring_) {
            int locked = 0, caution = 0;
            for (const auto& it : modelFile_->visibleItems()) {
                if (it.risk == RiskLevel::Locked) ++locked;
                else if (it.risk == RiskLevel::Caution) ++caution;
            }
            QColor resultColor;
            if (locked > 0)       resultColor = QColor("#FF453A");
            else if (caution >= 5) resultColor = QColor("#FFB020");
            else                   resultColor = QColor("#34C759");
            ring_->setStatus(RingStatus::Done);
            ring_->setStatusColor(resultColor);
            ring_->setBusy(false);
        }

        // 扫描线程回收：finished 后 deleteLater 退出线程，避免重复扫描时堆积。
        if (scanThread_) {
            scanThread_->quit();
            scanThread_->wait(1500);
            scanThread_->deleteLater();
            scanThread_ = nullptr;
        }
    }, Qt::QueuedConnection);

    // 独立 QThread 承载扫描器：不占用线程池，切页 / 切走面板不会暂停或回收。
    scanThread_ = new QThread(this);
    auto* worker = new QObject();
    worker->moveToThread(scanThread_);

    connect(scanThread_, &QThread::started, worker, [this, enabled, roots, selectedDriveName]() {
        QList<ResultItem> out;
        const QStringList userRoots = fsutil::listUserScanRoots();

        // 扫描器槽位（扫描器实例 / 进度权重 / 展示名 / 是否遍历型）。
        // 用 QObject* 静态容器承载，规避 g++ 对嵌套局部结构体在模板 lambda 中的解析问题。
        std::vector<std::unique_ptr<BaseScanner>> scanners;
        std::vector<int> weights;
        QStringList names;
        QList<bool> traverse;
        auto addSlot = [&](std::unique_ptr<BaseScanner> s, int w, const QString n, bool trav) {
            scanners.push_back(std::move(s));
            weights.push_back(w);
            names.push_back(n);
            traverse.append(trav);
        };
        addSlot(std::make_unique<EmptyFolderScanner>(),   6,  QStringLiteral("空文件夹"),   true);
        addSlot(std::make_unique<JunkFileScanner>(),     10,  QStringLiteral("垃圾文件"),   false);
        addSlot(std::make_unique<LargeFileScanner>(),    14,  QStringLiteral("大文件"),     true);
        addSlot(std::make_unique<DuplicateFileScanner>(), 18,  QStringLiteral("重复文件"),   true);
        addSlot(std::make_unique<SimilarImageScanner>(), 8,   QStringLiteral("相似图片"),   true);
        addSlot(std::make_unique<IdleFileScanner>(),     14,  QStringLiteral("闲置文件"),   true);
        addSlot(std::make_unique<InstalledAppScanner>(),  10,  QStringLiteral("已装软件"),   false);
        addSlot(std::make_unique<ProcessScanner>(),      3,  QStringLiteral("运行进程"),   false);
        addSlot(std::make_unique<StartupScanner>(),      4,  QStringLiteral("启动项"),     false);
        addSlot(std::make_unique<ShortcutScanner>(),     3,  QStringLiteral("失效快捷方式"), false);
        addSlot(std::make_unique<ChatCacheScanner>(),    6,  QStringLiteral("聊天缓存"),   false);
        addSlot(std::make_unique<RegOrphanScanner>(),    3,  QStringLiteral("注册表残留"), false);
        addSlot(std::make_unique<PrivacyTraceScanner>(), 3,  QStringLiteral("隐私痕迹"),   false);

        // 外置阈值配置：大文件 / 重复文件 / 闲置分代 / 软件收录条数
        const rules::ScanThresholds th = rules::loadScanThresholds();

        scanTotal_ = static_cast<int>(scanners.size());
        scanDone_.store(0);
        int totalWeight = 0;
        for (const int w : weights) totalWeight += w;
        std::atomic<int> doneWeight{0};

        auto progressCb = [this, &doneWeight, &weights, totalWeight](int slotIdx, int local) {
            const int w = weights[slotIdx];
            const int overall = totalWeight > 0
                ? (doneWeight.load() + w * qBound(0, local, 100) / 100) * 100 / totalWeight : 100;
            emit progressChanged(qBound(0, overall, 99));
            if (ring_) ring_->setSubText(scanStatusText_);
            if (heroSub_) heroSub_->setText(scanStatusText_);
        };

        auto runOne = [&](int idx) {
            BaseScanner* s = scanners[idx].get();
            qCInfo(weiyaScan).noquote() << ">> scanner" << idx << typeid(*s).name();
            scanStatusText_ = QStringLiteral("正在扫描：%1").arg(names[idx]);
            s->setRoots(traverse[idx] ? userRoots : roots);
            s->setEnabledSubs(enabled);
            if (auto* lfs = dynamic_cast<LargeFileScanner*>(s)) {
                lfs->setMinSizeMB(th.largeFileMinMB);
                lfs->setTopN(th.largeFileTopN);
            } else if (auto* dfs = dynamic_cast<DuplicateFileScanner*>(s)) {
                dfs->setMinSizeMB(th.duplicateMinMB);
            } else if (auto* idle = dynamic_cast<IdleFileScanner*>(s)) {
                idle->setActiveDays(th.idleActiveDays);
                idle->setLowDays(th.idleLowDays);
                idle->setOldDays(th.idleOldDays);
                idle->setMinSizeMB(th.idleMinMB);
                idle->setTopN(th.idleTopN);
            } else if (auto* ias = dynamic_cast<InstalledAppScanner*>(s)) {
                ias->setTopN(th.installedAppTopN);
            }
            QList<ResultItem> localOut;
            const qint64 t0 = QDateTime::currentMSecsSinceEpoch();
            try {
                s->scan(localOut, [&](int local) { progressCb(idx, local); });
            } catch (const std::exception& e) {
                qWarning("scanner %s failed: %s", typeid(*s).name(), e.what());
            } catch (...) {
                qWarning("scanner %s failed: unknown exception", typeid(*s).name());
            }
            const qint64 ms = QDateTime::currentMSecsSinceEpoch() - t0;
            qCInfo(weiyaScan).noquote() << "scanner" << idx
                << typeid(*s).name() << "elapsed_ms" << ms;
            {
                QMutexLocker lk(&outMutex_);
                out += localOut;
            }
            doneWeight += weights[idx];
            scanDone_.fetch_add(1);
            emit progressChanged(totalWeight > 0 ? doneWeight.load() * 100 / totalWeight : 100);
        };

        // 遍历型扫描器并行跑（CPU 密集、相互独立），其余枚举型保持顺序；
        // 并行组与串行组之间用栅栏汇合，保证结果合并顺序稳定。
        QList<int> traverseIdx, serialIdx;
        for (int i = 0; i < scanners.size(); ++i)
            (traverse[i] ? traverseIdx : serialIdx).append(i);

        if (!scanCancel_.load()) {
            QFutureSynchronizer<void> sync;
            for (int i : traverseIdx)
                sync.addFuture(QtConcurrent::run([&, i] { runOne(i); }));
            sync.waitForFinished();
        }
        for (int i : serialIdx) {
            if (scanCancel_.load()) break;
            runOne(i);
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

        emit scanFinished(out);
    });

    connect(scanThread_, &QThread::finished, worker, &QObject::deleteLater);
    scanThread_->start();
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

    // 清理前采样所选条目所在卷的可用空间，用于复盘磁盘占用变化。
    const qint64 beforeFree = fsutil::freeBytes(fsutil::driveRoot(sel.isEmpty() ? QString() : sel.first().path));

    startClean(sel, beforeFree, false);
}

void MainWindow::startClean(QList<ResultItem> items, qint64 beforeFree, bool safeOnly)
{
    if (cleaning_) return;
    cleaning_ = true;

    if (btnClean) btnClean->setEnabled(false);
    if (btnSafeClean) btnSafeClean->setEnabled(false);
    if (btnScan) btnScan->setEnabled(false);
    if (btnRecommend) btnRecommend->setEnabled(false);
    if (cleanProgress_) { cleanProgress_->show(); cleanProgress_->setValue(0); }
    if (cleanStatus_) { cleanStatus_->show(); cleanStatus_->setText(QStringLiteral("正在清理…")); }

    cleanThread_ = new QThread(this);
    auto* worker = new QObject();
    worker->moveToThread(cleanThread_);

    connect(cleanThread_, &QThread::started, worker, [this, items, beforeFree, safeOnly]() {
        Cleaner cleaner;
        const CleanReport report = cleaner.clean(items, [this](int done, int total, const QString& cur) {
            emit cleanProgress(done, total, cur);
        });
        emit cleanDone(report, items, beforeFree, safeOnly);
    });
    connect(this, &MainWindow::cleanProgress, this, [this](int done, int total, const QString& cur) {
        const int pct = total > 0 ? done * 100 / total : 100;
        if (cleanProgress_) cleanProgress_->setValue(pct);
        if (cleanStatus_) {
            cleanStatus_->setText(total > 0
                ? QStringLiteral("正在清理 %1/%2").arg(done).arg(total)
                : QStringLiteral("正在清理…"));
            if (!cur.isEmpty()) cleanStatus_->setToolTip(cur);
        }
    });
    connect(this, &MainWindow::cleanDone, this, &MainWindow::onCleanDone);
    connect(cleanThread_, &QThread::finished, worker, &QObject::deleteLater);
    connect(cleanThread_, &QThread::finished, cleanThread_, &QObject::deleteLater);
    cleanThread_->start();
}

void MainWindow::onCleanDone(CleanReport report, QList<ResultItem> items, qint64 beforeFree, bool safeOnly)
{
    CleanHistory::append(report, items);
    refreshTrendChart();
    showCleanupReview(report, items, beforeFree);

    const int okN = report.success;
    const int failN = report.failed;
    if (failN == 0)
        showToast(safeOnly
            ? QStringLiteral("安全清理完成，释放 %1").arg(fsutil::formatSize(report.freedBytes))
            : QStringLiteral("已清理 %1 项，释放 %2").arg(okN).arg(fsutil::formatSize(report.freedBytes)), true);
    else
        showToast(QStringLiteral("清理完成：成功 %1 项，失败 %2 项").arg(okN).arg(failN), false);

    cleaning_ = false;
    if (cleanProgress_) cleanProgress_->hide();
    if (cleanStatus_) { cleanStatus_->hide(); cleanStatus_->setToolTip(QString()); }
    cleanThread_ = nullptr;

    onScan();
}

// 清理结果复盘：回收空间、磁盘可用空间变化、成功/失败/保留条目明细。
void MainWindow::showCleanupReview(const CleanReport& report, const QList<ResultItem>& items,
                                  qint64 beforeFree)
{
    // 清理后所在卷可用空间，与清理前采样对比；无法解析卷时不展示差值。
    qint64 afterFree = -1;
    QString root;
    for (const ResultItem& it : items) {
        root = fsutil::driveRoot(it.path);
        if (!root.isEmpty()) { afterFree = fsutil::freeBytes(root); break; }
    }
    QString deltaLine;
    if (beforeFree >= 0 && afterFree >= 0) {
        const qint64 delta = afterFree - beforeFree;
        const QString sign = delta >= 0 ? QStringLiteral("+") : QStringLiteral("-");
        deltaLine = QString("磁盘可用空间：%1 → %2（%3 %4）")
            .arg(fsutil::formatSize(beforeFree), fsutil::formatSize(afterFree),
                 sign, fsutil::formatSize(qAbs(delta)));
    }

    // 按细分类汇总成功 / 失败体量，便于复盘每类回收情况。
    QMap<QString, int> okCount, failCount;
    QMap<QString, qint64> okBytes;
    for (const ResultItem& it : items) {
        const QString name = subCategoryName(it.subCategory);
        if (report.failedPaths.contains(it.path)) {
            ++failCount[name];
        } else {
            ++okCount[name];
            okBytes[name] += it.sizeBytes;
        }
    }

    QStringList groupLines;
    for (auto it = okCount.constBegin(); it != okCount.constEnd(); ++it) {
        groupLines << QString("· %1：%2 项，%3")
            .arg(it.key()).arg(it.value()).arg(fsutil::formatSize(okBytes[it.key()]));
    }
    for (auto it = failCount.constBegin(); it != failCount.constEnd(); ++it) {
        groupLines << QString("· %1：%2 项失败").arg(it.key()).arg(it.value());
    }

    QString failDetail;
    if (!report.failedPaths.isEmpty()) {
        QStringList lines;
        for (int i = 0; i < report.failedPaths.size(); ++i) {
            const QString reason = i < report.failedReasons.size()
                ? report.failedReasons[i] : QStringLiteral("清理失败");
            lines << QStringLiteral("· %1\n  %2").arg(report.failedPaths[i], reason);
        }
        failDetail = "\n失败项：\n" + lines.join("\n");
    }

    const QString body = QString(
        "成功清理 %1 项，释放 %2；失败 %3 项。\n%4\n%5\n%6")
        .arg(report.success)
        .arg(fsutil::formatSize(report.freedBytes))
        .arg(report.failed)
        .arg(deltaLine)
        .arg(groupLines.join("\n"))
        .arg(failDetail);

    auto* done = dc::makeMessageBox("information", this, "清理完成", body,
        QMessageBox::Ok, QMessageBox::Ok);
    done->exec();
    delete done;
}

// 智能推荐选区：勾选系统判定为可安全清理的可再生缓存，展示可释放量与依据，不直接删除。
void MainWindow::onRecommend()
{
    if (!modelFile_) return;
    const auto res = modelFile_->selectRecommended();
    refreshSummary();
    if (res.count == 0) {
        auto* m = dc::makeMessageBox("information", this, "推荐清理",
            "当前没有可安全清理的缓存项；大文件、重复文件、闲置文件等需你逐项确认。",
            QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    auto* m = dc::makeMessageBox("information", this, "已生成推荐清理集",
        QString("已勾选 %1 项可再生缓存，预计可释放 %2。\n这些项目删除后会自动重建，不影响账号、书签与个人文件；确认无误后点击「安全清理」即可。")
            .arg(res.count).arg(fsutil::formatSize(res.bytes)),
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

// 一键安全清理：以推荐集为准（Safe 档可再生缓存），跳过谨慎/受保护项
void MainWindow::onSafeClean()
{
    // 以模型当前勾选为准；若用户未先点「推荐清理」且无勾选，自动按推荐集选区。
    QList<ResultItem> safe;
    for (const ResultItem& it : modelFile_->selectedItems()) {
        if (it.risk == RiskLevel::Safe) safe << it;
    }
    if (safe.isEmpty() && modelFile_->selectedItems().isEmpty()) {
        const auto res = modelFile_->selectRecommended();
        for (const ResultItem& it : modelFile_->visibleItems()) {
            if (it.risk == RiskLevel::Safe) safe << it;
        }
        Q_UNUSED(res);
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

    startClean(safe, -1, true);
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

void MainWindow::setupAutoMainTimer()
{
    if (!autoMainTimer_) {
        autoMainTimer_ = new QTimer(this);
        connect(autoMainTimer_, &QTimer::timeout, this, &MainWindow::onAutoMainTick);
    }
    const automain::Config c = automain::Config::load();
    if (c.enabled) {
        autoMainTimer_->start(c.intervalMinutes * 60 * 1000);
    } else {
        autoMainTimer_->stop();
    }
}

// 定时自动维护：仅对当前结果中 Safe 档、非白名单条目执行安全清理；
// 不重复弹窗复盘，结果以 toast 反馈。后台扫描进行中则跳过本轮。
void MainWindow::onAutoMainTick()
{
    if (scanning_ || !modelFile_) return;
    const automain::Config c = automain::Config::load();
    QList<ResultItem> safe;
    for (const ResultItem& it : modelFile_->visibleItems()) {
        if (it.risk != RiskLevel::Safe) continue;
        if (c.isWhitelisted(ResultModel::feedbackKeyOf(it))) continue;
        safe << it;
    }
    if (safe.isEmpty()) return;

    startClean(safe, -1, true);
}

void MainWindow::onGuardPoll()
{
    // 后台守护：枚举当前进程，结束判定为「可禁用」的自启候选；系统关键 / 未知进程不动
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
            using S = ResultModel::SortKey;
            modelProc_->setSort(S::Necessity, false); // 开机提速看板：低必要性（最可禁用）置顶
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

    // 反馈沉淀：用户手动取消勾选（保留）记 Keep；勾选（倾向清理）记 Remove 倾向。
    const int src = model->sourceRow(idx.row());
    if (src >= 0 && src < model->itemsConst().size()) {
        const ResultItem& it = model->itemsConst().at(src);
        if (next == Qt::Unchecked)
            FeedbackStore::record(ResultModel::feedbackKeyOf(it), FeedbackStore::Keep);
        else
            FeedbackStore::record(ResultModel::feedbackKeyOf(it), FeedbackStore::Remove);
    }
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

void MainWindow::onFileContextMenu(const QPoint& pos)
{
    const QModelIndex idx = tableFile_->indexAt(pos);
    if (!idx.isValid()) return;
    // 分组头行不提供条目操作。
    if (modelFile_->data(idx, ResultModel::RowTypeRole).toInt() == 1) return;
    const int src = modelFile_->sourceRow(idx.row());
    if (src < 0 || src >= modelFile_->itemsConst().size()) return;
    const ResultItem& it = modelFile_->itemsConst().at(src);
    if (it.path.isEmpty()) return;

    QMenu menu(this);
    QAction* actOpen = menu.addAction(QStringLiteral("打开所在目录"));
    QAction* actReveal = menu.addAction(QStringLiteral("在资源管理器中选中"));
    QAction* actCopy = menu.addAction(QStringLiteral("复制路径"));
    menu.addSeparator();
    QAction* actKeep = menu.addAction(QStringLiteral("标记为保留"));
    QAction* actClean = menu.addAction(QStringLiteral("标记为可清理"));

    QAction* chosen = menu.exec(tableFile_->viewport()->mapToGlobal(pos));
    if (!chosen) return;

    const QFileInfo fi(it.path);
    if (chosen == actOpen) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
    } else if (chosen == actReveal) {
#ifdef _WIN32
        QProcess::startDetached("explorer.exe", QStringList{"/select,\"" + it.path + "\""});
#else
        QDesktopServices::openUrl(QUrl::fromLocalFile(fi.absolutePath()));
#endif
    } else if (chosen == actCopy) {
        QApplication::clipboard()->setText(it.path);
        showToast(QStringLiteral("路径已复制"), true);
    } else if (chosen == actKeep) {
        FeedbackStore::record(ResultModel::feedbackKeyOf(it), FeedbackStore::Keep);
        showToast(QStringLiteral("已记录：保留此类条目"), true);
    } else if (chosen == actClean) {
        FeedbackStore::record(ResultModel::feedbackKeyOf(it), FeedbackStore::Remove);
        showToast(QStringLiteral("已记录：可清理此类条目"), true);
    }
}

void MainWindow::refreshTrendChart()
{
    if (!trendChart_) return;
    const QList<CleanHistoryEntry> entries = CleanHistory::load();
    QList<TrendPoint> points;
    for (const CleanHistoryEntry& e : entries) {
        TrendPoint pt;
        pt.time = e.time;
        pt.freedBytes = e.freedBytes;
        points << pt;
    }
    trendChart_->setPoints(points);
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
    refreshOverview();
}

// 健康分 + 三笔账：按风险档聚合当前可见条目条数与体量。
void MainWindow::refreshOverview()
{
    if (!modelFile_) return;
    int safeCount = 0, cautionCount = 0, lockedCount = 0;
    qint64 safeBytes = 0, cautionBytes = 0, lockedBytes = 0;
    for (const ResultItem& it : modelFile_->visibleItems()) {
        switch (it.risk) {
        case RiskLevel::Safe:    ++safeCount;   safeBytes   += it.sizeBytes; break;
        case RiskLevel::Caution: ++cautionCount; cautionBytes += it.sizeBytes; break;
        case RiskLevel::Locked:  ++lockedCount; lockedBytes  += it.sizeBytes; break;
        }
    }
    if (cardReleaseCount_) cardReleaseCount_->setText(QString("%1 项").arg(safeCount));
    if (cardReleaseSize_)  cardReleaseSize_->setText(fsutil::formatSize(safeBytes));
    if (cardCautionCount_) cardCautionCount_->setText(QString("%1 项").arg(cautionCount));
    if (cardCautionSize_)  cardCautionSize_->setText(fsutil::formatSize(cautionBytes));
    if (cardLockedCount_)  cardLockedCount_->setText(QString("%1 项").arg(lockedCount));
    if (cardLockedSize_)   cardLockedSize_->setText(fsutil::formatSize(lockedBytes));

    // 健康分：受保护/谨慎项越多扣分越多，可释放缓存不扣分；0 项时显示良好基线。
    const int total = safeCount + cautionCount + lockedCount;
    int score = 100;
    if (total > 0) {
        score -= qMin(40, cautionCount * 2) + qMin(40, lockedCount * 3);
        score = qBound(0, score, 100);
    }
    if (ring_) {
        ring_->setValue(score);
        ring_->setCenterText(QString::number(score));
        QString verdict;
        if (total == 0)            verdict = "状态良好";
        else if (score >= 80)      verdict = "状态良好";
        else if (score >= 50)      verdict = "建议清理";
        else                       verdict = "需关注";
        ring_->setSubText(verdict);
    }
    refreshGroupBadges();
}

void MainWindow::refreshGroupBadges()
{
    if (!groupRow_ || !modelFile_) return;
    for (QLabel* b : groupBadges_) { b->deleteLater(); }
    groupBadges_.clear();

    const bool badgeLight = config_.isLight();
    const QString badgeBg   = badgeLight ? QStringLiteral("rgba(15,35,55,0.06)")
                                         : QStringLiteral("rgba(255,255,255,0.06)");
    const QString badgeBd   = badgeLight ? QStringLiteral("rgba(15,35,55,0.10)")
                                         : QStringLiteral("rgba(255,255,255,0.10)");
    const QString badgeFg   = badgeLight ? QStringLiteral("#2A3742") : QStringLiteral("#D7E1EA");
    const QString badgeSub  = badgeLight ? QStringLiteral("#5A6B7B")  : QStringLiteral("#8A9BA9");
    const auto slices = modelFile_->slicesByGroup();
    for (const auto& s : slices) {
        if (s.count == 0) continue;
        auto* lb = new QLabel;
        lb->setTextFormat(Qt::RichText);
        lb->setContentsMargins(10, 5, 10, 5);
        lb->setStyleSheet(QString(
            "background-color: %1;"
            "border: 1px solid %2;"
            "border-radius: 10px; color:%3;").arg(badgeBg, badgeBd, badgeFg));
        lb->setText(QString("<span style='color:%1'>●</span> %2  "
                            "<span style='color:%3'>%4 · %5 项</span>")
                    .arg(s.color.name(), s.label, badgeSub,
                         fsutil::formatSize(s.sizeBytes))
                    .arg(s.count));
        groupRow_->addWidget(lb);
        groupBadges_ << lb;
    }
    groupRow_->addStretch(1);
}

void MainWindow::refreshMetrics()
{
    if (!sampler_) return;
    const SystemMetrics m = sampler_->sample(2.0);
    auto push = [](QList<qreal>& h, qreal v) { h.append(v); while (h.size() > 30) h.removeFirst(); };

    push(histCpu_, m.cpuPercent);
    push(histMem_, m.memPercent());
    push(histDisk_, m.diskPercent());
    const qreal netTotal = static_cast<qreal>(m.netRxBps + m.netTxBps);
    push(histNet_, netTotal);

    if (metricCpuValue_) metricCpuValue_->setText(QString("%1%").arg(m.cpuPercent, 0, 'f', 0));
    if (metricCpuSub_)    metricCpuSub_->setText("实时占用");
    if (metricCpuChart_)  metricCpuChart_->setSamples(histCpu_, 100.0);

    if (metricMemValue_) metricMemValue_->setText(QString("%1%").arg(m.memPercent(), 0, 'f', 0));
    if (metricMemSub_)   metricMemSub_->setText(QString("%1 / %2").arg(formatBytes(m.memUsed), formatBytes(m.memTotal)));
    if (metricMemChart_) metricMemChart_->setSamples(histMem_, 100.0);

    if (metricDiskValue_) metricDiskValue_->setText(QString("%1%").arg(m.diskPercent(), 0, 'f', 0));
    if (metricDiskSub_)   metricDiskSub_->setText(QString("%1 / %2").arg(formatBytes(m.diskUsed), formatBytes(m.diskTotal)));
    if (metricDiskChart_) metricDiskChart_->setSamples(histDisk_, 100.0);

    if (metricNetValue_) metricNetValue_->setText(formatBytes(netTotal) + "/s");
    if (metricNetSub_)  metricNetSub_->setText(QString("↓%1/s · ↑%2/s")
                                                .arg(formatBytes(m.netRxBps), formatBytes(m.netTxBps)));
    if (metricNetChart_) metricNetChart_->setSamples(histNet_, 0.0);
}

void MainWindow::refreshHeroMeta(){
    if (heroLastScan_) {
        QSettings s("WeiYa", "WeiYa");
        const QString t = s.value("lastScanTime").toString();
        heroLastScan_->setText(t.isEmpty() ? "上次扫描：暂无记录" : QString("上次扫描：%1").arg(t));
    }
    if (heroGuard_ && chkGuard) {
        const bool on = chkGuard->isChecked();
        heroGuard_->setText(on ? "后台守护：已开启" : "后台守护：未开启");
        heroGuard_->setStyleSheet(on ? "color:#34C759;"
            : config_.isLight() ? "color:#5A6B7B;" : "color:#8A9BA9;");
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
    case 2: slices = modelFile_->slicesByPublisher(drive); break;
    default: slices = modelFile_->slicesByDrive(); break;
    }
    pie_->setSlices(slices, modelFile_->totalSize());
    if (treemap_) treemap_->setSlices(slices);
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
            if (routeDragEvent(obj, me)) return true;
            // 缩放未命中时，把手柄按下接管到拖动逻辑（子控件 press 不会再漏到主窗口）。
            if (me->type() == QEvent::MouseButtonPress && startDragFromEvent(obj, me)) return true;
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

    // 按 objectName 排除交互容器：侧栏菜单列表即便在空白/占位区域也不参与拖动。
    static const QSet<QString> kInteractiveName = {
        QStringLiteral("sideBar")
    };

    const QWidget* cur = w;
    while (cur) {
        if (kInteractive.contains(QString::fromLatin1(cur->metaObject()->className()))) return false;
        if (kInteractiveName.contains(cur->objectName())) return false;
        if (cur->property("dragHandle").toBool()) return true;
        // 主窗口本体始终作为最终拖动手柄：无论 childAt 命中背景容器还是普通空白子控件，
        // 只要没有落在交互控件上，都允许拖动，避免「侧栏/内容区空白按了没反应」。
        if (cur == this) return true;
        cur = cur->parentWidget();
    }
    return false;
}

void MainWindow::mousePressEvent(QMouseEvent* ev)
{
    if (ev->button() == Qt::LeftButton) {
        const QPoint pos = ev->position().toPoint();
        QWidget* w = childAt(pos);
        if (isDragHandle(w)) {
            dragActive_ = true;
            dragPressMs_ = QDateTime::currentMSecsSinceEpoch();
            dragPos_ = ev->globalPosition().toPoint() - frameGeometry().topLeft();
            ev->accept();
            return;
        }
    }
    QMainWindow::mousePressEvent(ev);
}

// 在子控件事件过滤器里统一接管拖动手柄按下：避免子控件（背景容器 / 标签 / 空白）
// 吃掉鼠标按下后，主窗口 mousePressEvent 收不到、导致按住空白无法拖动窗口。
bool MainWindow::startDragFromEvent(QObject* obj, QMouseEvent* ev)
{
    if (ev->type() != QEvent::MouseButtonPress || ev->button() != Qt::LeftButton) return false;
    auto* w = qobject_cast<QWidget*>(obj);
    if (!w) return false;
    if (!isDragHandle(w)) return false;
    dragActive_ = true;
    dragPressMs_ = QDateTime::currentMSecsSinceEpoch();
    dragPos_ = ev->globalPosition().toPoint() - frameGeometry().topLeft();
    ev->accept();
    return true;
}

// 拖动进行中，把后续移动 / 释放也在过滤器层接走，保证窗口随指针移动、松手复位。
bool MainWindow::routeDragEvent(QObject* obj, QMouseEvent* ev)
{
    if (!dragActive_) return false;
    auto* w = qobject_cast<QWidget*>(obj);
    if (w && w->window() != this) return false;   // 属于其他顶层窗口则不干预

    if (ev->type() == QEvent::MouseMove && (ev->buttons() & Qt::LeftButton)) {
        if (resizing_) { doResize(ev->globalPosition().toPoint()); return true; }
        if (isMaximized()) {
            showNormal();
            const double ratio = ev->position().x() / double(width());
            dragPos_ = QPoint(int(width() * ratio), 0);
        }
        move(ev->globalPosition().toPoint() - dragPos_);
        ev->accept();
        return true;
    }
    if (ev->type() == QEvent::MouseButtonRelease) {
        dragActive_ = false;
        resizing_ = false;
        resizeEdges_ = 0;
        updateResizeCursor(0);
        ev->accept();
        return true;
    }
    return false;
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

    auto* actScan = trayMenu_->addAction(QStringLiteral("开始扫描"));
    connect(actScan, &QAction::triggered, this, [this] { showFromTray(); onScan(); });
    auto* actSafe = trayMenu_->addAction(QStringLiteral("一键安全清理"));
    connect(actSafe, &QAction::triggered, this, [this] { showFromTray(); onSafeClean(); });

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

void MainWindow::setupShortcuts()
{
    // 应用内快捷键（窗口聚焦时生效）。
    auto* scScan = new QShortcut(QKeySequence(QStringLiteral("Ctrl+R")), this);
    connect(scScan, &QShortcut::activated, this, &MainWindow::onScan);
    auto* scSafe = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+C")), this);
    connect(scSafe, &QShortcut::activated, this, &MainWindow::onSafeClean);
    auto* scHide = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    connect(scHide, &QShortcut::activated, this, [this] { hide(); });

#ifdef _WIN32
    // 全局热键 Alt+Shift+W：无焦点时切换主窗口显隐（绑定当前线程消息队列）。
    globalHotkeyId_ = 1;
    RegisterHotKey(nullptr, globalHotkeyId_, MOD_ALT | MOD_SHIFT, 'W');
#endif
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
#ifdef _WIN32
    const MSG* msg = static_cast<MSG*>(message);
    if (msg->message == WM_HOTKEY && msg->wParam == static_cast<WPARAM>(globalHotkeyId_)) {
        if (isVisible()) hide();
        else showFromTray();
        if (result) *result = 0;
        return true;
    }
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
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
    checker_->check(QStringLiteral("0.4.0"));
}

void MainWindow::closeEvent(QCloseEvent* ev)
{
    scanCancel_.store(true);  // 通知后台扫描尽快退出剩余扫描器
    // 等待扫描线程退出，避免后台线程在窗口销毁后继续访问 UI 对象
    if (scanThread_) {
        scanThread_->quit();
        scanThread_->wait(1500);
    }
    // 等待清理线程退出
    if (cleanThread_) {
        cleanThread_->quit();
        cleanThread_->wait(1500);
    }
    // 关闭主窗口时最小化到托盘（托盘菜单「退出」真正结束进程）
    if (trayIcon_ && trayIcon_->isVisible()) {
        hide();
        ev->ignore();
        return;
    }
#ifdef _WIN32
    if (globalHotkeyId_) UnregisterHotKey(nullptr, globalHotkeyId_);
#endif
    QMainWindow::closeEvent(ev);
}

} // namespace dc
