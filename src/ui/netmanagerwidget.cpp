#include "netmanagerwidget.h"
#include "trafficchart.h"
#include "apptheme.h"
#include "theme.h"
#include "treasure/netdiagnostics.h"
#include "treasure/hostscanner.h"
#include "treasure/dnsbench.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QDateTime>
#include <QFutureWatcher>
#include <QtConcurrent>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QScrollArea>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSplitter>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QRegularExpression>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <atomic>

namespace dc {

namespace {

QFrame* makeCard(QWidget* parent, QLayout* layout)
{
    auto* card = new QFrame(parent);
    card->setAttribute(Qt::WA_StyledBackground, true);
    card->setObjectName(QStringLiteral("card"));
    layout->addWidget(card);
    return card;
}

} // namespace

NetManagerWidget::NetManagerWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();

    QString err;
    treasure::loadProfiles(profiles_, &err);
    loadStars();

    refreshAdapters();

    monitorTimer_ = new QTimer(this);
    monitorTimer_->setInterval(2000);
    connect(monitorTimer_, &QTimer::timeout, this, &NetManagerWidget::onMonitorTick);
    monitorTimer_->start();
    monitorStartMs_ = QDateTime::currentMSecsSinceEpoch();

    // 载入跨次保留的在线主机历史
    {
        QList<treasure::ScannedHost> hist;
        treasure::loadHostHistory(hist);
        for (const auto& h : hist) hostHistory_[h.ip] = h;
    }
    // 30 秒自动复扫（扫描未在进行中时才触发，避免叠加）
    rescanTimer_ = new QTimer(this);
    rescanTimer_->setInterval(30000);
    connect(rescanTimer_, &QTimer::timeout, this, [this] {
        if (scanWatcher_ && !scanWatcher_->isRunning()) onScanStart();
    });
    rescanTimer_->start();

    reloadProfiles();
}

void NetManagerWidget::elideLabel(QLabel* l, const QString& full, int avail)
{
    l->setProperty("fullText", full);
    l->setProperty("avail", avail);
    l->setText(full);
    if (avail > 20) {
        l->setText(l->fontMetrics().elidedText(full, Qt::ElideRight, avail));
    }
}

bool NetManagerWidget::eventFilter(QObject* o, QEvent* e)
{
    if (e->type() == QEvent::Resize) {
        if (o == adapterList_->viewport()) {
            syncRowWidths();
        } else if (auto* l = qobject_cast<QLabel*>(o)) {
            const QString full = l->property("fullText").toString();
            if (!full.isEmpty() && l->width() > 20) {
                l->setText(l->fontMetrics().elidedText(full, Qt::ElideRight, l->width()));
            }
        }
    }
    return QWidget::eventFilter(o, e);
}

void NetManagerWidget::showEvent(QShowEvent* e)
{
    QWidget::showEvent(e);
    if (!listedOnce_) {
        listedOnce_ = true;
        QTimer::singleShot(0, this, [this] { refreshAdapters(); });
    }
}

void NetManagerWidget::syncRowWidths()
{
    if (!adapterList_) return;
    const int vw = adapterList_->viewport()->width();
    if (vw <= 0) return;
    for (int i = 0; i < adapterList_->count(); ++i) {
        auto* it = adapterList_->item(i);
        const QSize hint = it->sizeHint();
        auto* r = adapterList_->itemWidget(it);
        if (!r) continue;
        // 行相对视口可能残留左缩进，行宽需扣除该缩进，避免右缘溢出到滚动条区
        const int w = vw - r->x();
        it->setSizeHint(QSize(w, hint.height()));
        r->setMinimumWidth(w);
        r->setMaximumWidth(w);
    }
}

void NetManagerWidget::buildUi()
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(16, 14, 16, 14);
    root->setSpacing(14);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setHandleWidth(6);
    splitter->addWidget(buildLeftPanel());

    tabs_ = new QTabWidget(this);
    tabs_->setObjectName(QStringLiteral("settingsTabs"));
    tabs_->addTab(buildIpPage(), QStringLiteral("IP 配置"));
    tabs_->addTab(buildScanPage(), QStringLiteral("主机扫描"));
    tabs_->addTab(buildDiagPage(), QStringLiteral("网络诊断"));
    tabs_->addTab(buildDnsPage(), QStringLiteral("DNS 测速"));
    splitter->addWidget(tabs_);

    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({290, 670});
    root->addWidget(splitter, 1);
}

QWidget* NetManagerWidget::buildLeftPanel()
{
    auto* panel = new QWidget(this);
    leftPanel_ = panel;
    panel->setMinimumWidth(230);
    panel->setMaximumWidth(420);
    auto* col = new QVBoxLayout(panel);
    col->setContentsMargins(0, 0, 0, 0);
    col->setSpacing(14);

    // 网卡列表卡
    auto* listCard = new QFrame(panel);
    listCard->setAttribute(Qt::WA_StyledBackground, true);
    listCard->setObjectName(QStringLiteral("card"));
    auto* listLayout = new QVBoxLayout(listCard);
    listLayout->setContentsMargins(14, 14, 14, 12);
    listLayout->setSpacing(10);

    auto* listHead = new QHBoxLayout;
    auto* listTitle = new QLabel(QStringLiteral("网卡列表"), listCard);
    listTitle->setObjectName(QStringLiteral("cardTitle"));
    listHead->addWidget(listTitle);
    listHead->addStretch();
    refreshBtn_ = new QPushButton(QStringLiteral("刷新"), listCard);
    refreshBtn_->setFixedHeight(30);
    connect(refreshBtn_, &QPushButton::clicked, this, &NetManagerWidget::refreshAdapters);
    listHead->addWidget(refreshBtn_);
    listLayout->addLayout(listHead);

    searchEdit_ = new QLineEdit(listCard);
    searchEdit_->setPlaceholderText(QStringLiteral("搜索网卡名称 / 描述"));
    connect(searchEdit_, &QLineEdit::textChanged, this, [this] { refreshAdapters(); });
    listLayout->addWidget(searchEdit_);

    adapterList_ = new QListWidget(listCard);
    adapterList_->setFrameShape(QFrame::NoFrame);
    adapterList_->setSpacing(6);
    adapterList_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    // 常驻垂直滚动条：避免内容超出后滚动条才出现、视口宽度二次收缩导致右侧按钮被压到滚动条下
    adapterList_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    // 本列表行使用 itemWidget 自绘卡片，覆盖全局 item 的左右 padding，避免行宽被两侧内边距挤压、右侧溢出到滚动条下
    adapterList_->setStyleSheet(QStringLiteral("QListWidget::item { padding: 0; }"));
    connect(adapterList_, &QListWidget::currentRowChanged, this, &NetManagerWidget::selectAdapter);
    adapterList_->viewport()->installEventFilter(this);
    listLayout->addWidget(adapterList_, 1);

    countLabel_ = new QLabel(listCard);
    countLabel_->setObjectName(QStringLiteral("secondary"));
    listLayout->addWidget(countLabel_);

    col->addWidget(listCard, 1);

    // 流量监控卡
    auto* trafCard = new QFrame(panel);
    trafCard->setAttribute(Qt::WA_StyledBackground, true);
    trafCard->setObjectName(QStringLiteral("card"));
    auto* trafLayout = new QVBoxLayout(trafCard);
    trafLayout->setContentsMargins(14, 14, 14, 12);
    trafLayout->setSpacing(10);

    auto* trafHead = new QHBoxLayout;
    auto* trafTitle = new QLabel(QStringLiteral("流量监控"), trafCard);
    trafTitle->setObjectName(QStringLiteral("cardTitle"));
    trafHead->addWidget(trafTitle);
    trafHead->addStretch();
    trafficStateLabel_ = new QLabel(QStringLiteral("● 实时监测"), trafCard);
    trafficStateLabel_->setStyleSheet(QStringLiteral("color: #40C882;"));
    trafHead->addWidget(trafficStateLabel_);
    trafLayout->addLayout(trafHead);

    auto* rateRow = new QHBoxLayout;
    // 上传块
    auto* txBox = new QVBoxLayout;
    auto* txHead = new QHBoxLayout;
    txHead->addWidget(new QLabel(QStringLiteral("↑ 上传"), trafCard));
    txRateLabel_ = new QLabel(QStringLiteral("0 B/s"), trafCard);
    txRateLabel_->setStyleSheet(QStringLiteral("color: #5AA0FF; font-weight: 600;"));
    txHead->addStretch();
    txHead->addWidget(txRateLabel_);
    txBox->addLayout(txHead);
    txChart_ = new TrafficChart(trafCard);
    txChart_->setSingleSeries(true);
    txChart_->setFixedHeight(44);
    txBox->addWidget(txChart_);
    txTotalLabel_ = new QLabel(QStringLiteral("累计 0 B"), trafCard);
    txTotalLabel_->setObjectName(QStringLiteral("secondary"));
    txBox->addWidget(txTotalLabel_);
    rateRow->addLayout(txBox, 1);
    // 下载块
    auto* rxBox = new QVBoxLayout;
    auto* rxHead = new QHBoxLayout;
    rxHead->addWidget(new QLabel(QStringLiteral("↓ 下载"), trafCard));
    rxRateLabel_ = new QLabel(QStringLiteral("0 B/s"), trafCard);
    rxRateLabel_->setStyleSheet(QStringLiteral("color: #40C882; font-weight: 600;"));
    rxHead->addStretch();
    rxHead->addWidget(rxRateLabel_);
    rxBox->addLayout(rxHead);
    rxChart_ = new TrafficChart(trafCard);
    rxChart_->setSingleSeries(false);
    rxChart_->setFixedHeight(44);
    rxBox->addWidget(rxChart_);
    rxTotalLabel_ = new QLabel(QStringLiteral("累计 0 B"), trafCard);
    rxTotalLabel_->setObjectName(QStringLiteral("secondary"));
    rxBox->addWidget(rxTotalLabel_);
    rateRow->addLayout(rxBox, 1);
    trafLayout->addLayout(rateRow);

    durationLabel_ = new QLabel(trafCard);
    durationLabel_->setObjectName(QStringLiteral("secondary"));
    trafLayout->addWidget(durationLabel_);

    col->addWidget(trafCard, 0);
    return panel;
}

void NetManagerWidget::refreshAdapters()
{
    QString err;
    adapters_ = treasure::enumerateAdapters(&err);

    const QString keyword = searchEdit_ ? searchEdit_->text().trimmed().toLower() : QString();
    const QString curGuid = currentAdapter() ? currentAdapter()->guid : QString();

    QList<treasure::AdapterInfo> filtered;
    for (const treasure::AdapterInfo& a : adapters_) {
        if (!keyword.isEmpty() &&
            !a.name.toLower().contains(keyword) && !a.description.toLower().contains(keyword)) {
            continue;
        }
        filtered << a;
    }
    // 星标常用网卡置顶（稳定排序，其余保持原序）
    std::stable_sort(filtered.begin(), filtered.end(), [&](const auto& x, const auto& y) {
        return starred_.contains(x.guid) && !starred_.contains(y.guid);
    });

    adapterList_->blockSignals(true);
    adapterList_->clear();

    int shown = 0;
    int selectRow = -1;
    int upRow = -1;
    // 视口可用宽度估算：卡片内边距 14*2、行内边距左6右12、星标 20、间距 6*2、按钮 52；滚动条常驻，视口宽已扣除滚动条
    const int vpW = adapterList_->viewport()->width() > 120 ? adapterList_->viewport()->width() : 250;
    const int nameAvail = vpW - 28 - 18 - 20 - 12 - 52;
    const int descAvail = vpW - 28 - 18 - 26;
    for (const treasure::AdapterInfo& a : filtered) {
        auto* item = new QListWidgetItem(adapterList_);
        auto* row = new QWidget;
        row->setMinimumWidth(vpW);
        row->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        auto* rowL = new QHBoxLayout(row);
        rowL->setContentsMargins(6, 8, 12, 8);
        rowL->setSpacing(6);
        row->setMinimumHeight(58);

        auto* leftCol = new QVBoxLayout;
        leftCol->setContentsMargins(0, 0, 0, 0);
        leftCol->setSpacing(3);

        auto* top = new QHBoxLayout;
        top->setSpacing(6);
        top->setContentsMargins(0, 0, 0, 0);

        const bool starred = starred_.contains(a.guid);
        auto* starBtn = new QPushButton(starred ? QStringLiteral("★") : QStringLiteral("☆"), row);
        starBtn->setObjectName(QStringLiteral("netStar"));
        starBtn->setFixedSize(20, 20);
        starBtn->setMinimumWidth(20);
        starBtn->setMaximumWidth(20);
        starBtn->setMinimumHeight(20);
        starBtn->setMaximumHeight(20);
        starBtn->setCursor(Qt::PointingHandCursor);
        starBtn->setStyleSheet(QStringLiteral(
            "QPushButton#netStar { border: none; background: transparent; font-size: 13px; padding: 0; "
            "min-width: 20px; max-width: 20px; width: 20px; min-height:20px; max-height:20px; height:20px; "
            "color: %1; }"
            "QPushButton#netStar:hover { color: %1; }")
            .arg(starred ? QStringLiteral("#E8A33D")
                         : (ThemeConfig::load().isLight() ? QStringLiteral("#5A6B7B")
                                                         : QStringLiteral("#7E90A2"))));
        connect(starBtn, &QPushButton::clicked, this, [this, guid = a.guid] { toggleStar(guid); });
        top->addWidget(starBtn, 0, Qt::AlignTop);

        auto* name = new QLabel(row);
        name->setStyleSheet(QStringLiteral("font-weight: 600;"));
        name->setMinimumWidth(0);
        name->setToolTip(a.name);
        name->installEventFilter(this);
        elideLabel(name, a.name, nameAvail);
        top->addWidget(name, 1);
        leftCol->addLayout(top);

        auto* desc = new QLabel(row);
        desc->setObjectName(QStringLiteral("secondary"));
        desc->setMinimumWidth(0);
        desc->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        desc->setIndent(26);
        desc->setToolTip(a.description);
        desc->installEventFilter(this);
        elideLabel(desc, a.description, descAvail);
        leftCol->addWidget(desc);
        rowL->addLayout(leftCol, 1);

        auto* toggleBtn = new QPushButton(a.up ? QStringLiteral("禁用") : QStringLiteral("启用"), row);
        toggleBtn->setObjectName(QStringLiteral("netToggle"));
        toggleBtn->setFixedSize(52, 24);
        // 代码层硬约束双保险，避免全局 QDialog QPushButton 的 min-width/padding 把按钮撑宽撑高
        toggleBtn->setMinimumWidth(52);
        toggleBtn->setMaximumWidth(52);
        toggleBtn->setMinimumHeight(24);
        toggleBtn->setMaximumHeight(24);
        toggleBtn->setCursor(Qt::PointingHandCursor);
        // objectName 选择器特异性高于全局 QDialog QPushButton，确保局部 52x24 与 padding:0 生效
        toggleBtn->setStyleSheet(a.up
            ? QStringLiteral(
                "QPushButton#netToggle { color:#E5484D; background:rgba(229,72,77,.14); font-size:12px; "
                "min-width:52px; max-width:52px; width:52px; min-height:24px; max-height:24px; height:24px; "
                "border:1px solid rgba(229,72,77,.40); border-radius:5px; padding:0; }"
                "QPushButton#netToggle:hover { background:rgba(229,72,77,.24); }")
            : QStringLiteral(
                "QPushButton#netToggle { color:#40C882; background:rgba(64,200,130,.14); font-size:12px; "
                "min-width:52px; max-width:52px; width:52px; min-height:24px; max-height:24px; height:24px; "
                "border:1px solid rgba(64,200,130,.40); border-radius:5px; padding:0; }"
                "QPushButton#netToggle:hover { background:rgba(64,200,130,.24); }"));
        connect(toggleBtn, &QPushButton::clicked, this, [this, a] { toggleEnabled(a); });
        rowL->addWidget(toggleBtn, 0, Qt::AlignVCenter);

        row->setMaximumWidth(vpW);
        item->setData(Qt::UserRole, a.guid);
        const QSize hint = row->sizeHint();
        item->setSizeHint(QSize(vpW, hint.height()));
        adapterList_->addItem(item);
        adapterList_->setItemWidget(item, row);
        if (!curGuid.isEmpty() && a.guid == curGuid) selectRow = shown;
        if (a.up && upRow < 0) upRow = shown;
        ++shown;
    }
    adapterList_->blockSignals(false);
    syncRowWidths();
    countLabel_->setText(QStringLiteral("共 %1 张网卡").arg(shown));

    if (selectRow >= 0) {
        adapterList_->setCurrentRow(selectRow);
    } else if (adapterList_->count() > 0) {
        // 无保留选中时优先选中第一张活动网卡，流量监控初始即有实时数据
        adapterList_->setCurrentRow(upRow >= 0 ? upRow : 0);
    } else {
        currentRow_ = -1;
        reloadDetail();
    }
}

void NetManagerWidget::loadStars()
{
    QSettings s("WeiYa", "WeiYa");
    const QStringList list = s.value("net/starred").toStringList();
    starred_ = QSet<QString>(list.begin(), list.end());
}

void NetManagerWidget::saveStars()
{
    QSettings s("WeiYa", "WeiYa");
    s.setValue("net/starred", QStringList(starred_.values()));
}

void NetManagerWidget::toggleStar(const QString& guid)
{
    if (starred_.contains(guid)) starred_.remove(guid);
    else starred_.insert(guid);
    saveStars();
    refreshAdapters();
}

void NetManagerWidget::toggleEnabled(const treasure::AdapterInfo& a)
{
    const bool enable = !a.up;
    const QString action = enable ? QStringLiteral("启用") : QStringLiteral("禁用");
    auto* box = makeMessageBox("question", this, QStringLiteral("%1网卡").arg(action),
        enable
            ? QStringLiteral("确定启用网卡「%1」？").arg(a.name)
            : QStringLiteral("确定禁用网卡「%1」？\n禁用后该网卡将断开网络连接，确认继续？").arg(a.name));
    if (box->exec() != QMessageBox::Yes) return;

    auto res = treasure::setInterfaceEnabled(a.name, enable);
    if (!res.ok && res.needAdmin) res = treasure::setInterfaceEnabledElevated(a.name, enable);
    makeMessageBox(res.ok ? "information" : "warning", this,
        QStringLiteral("网卡%1").arg(action), res.message)->exec();
    if (res.ok) QTimer::singleShot(800, this, &NetManagerWidget::refreshAdapters);
}

void NetManagerWidget::selectAdapter(int row)
{
    currentRow_ = -1;
    if (row >= 0 && row < adapterList_->count()) {
        const QString guid = adapterList_->item(row)->data(Qt::UserRole).toString();
        for (int i = 0; i < adapters_.size(); ++i) {
            if (adapters_[i].guid == guid) { currentRow_ = i; break; }
        }
    }
    reloadDetail();
    reloadFormFromAdapter();
}

treasure::AdapterInfo* NetManagerWidget::currentAdapter()
{
    if (currentRow_ < 0 || currentRow_ >= adapters_.size()) return nullptr;
    return &adapters_[currentRow_];
}

const treasure::AdapterInfo* NetManagerWidget::currentAdapter() const
{
    if (currentRow_ < 0 || currentRow_ >= adapters_.size()) return nullptr;
    return &adapters_[currentRow_];
}

QWidget* NetManagerWidget::buildIpPage()
{
    auto* page = new QWidget(this);
    auto* outer = new QVBoxLayout(page);
    outer->setContentsMargins(0, 0, 0, 0);
    // IP 页内容纵向偏高，放入垂直滚动区，控件按自然高度排布，避免输入框被卡片内部布局压缩裁切
    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* content = new QWidget;
    auto* root = new QVBoxLayout(content);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);
    outer->addWidget(scroll);

    // 详情卡
    auto* detailCard = new QFrame(page);
    detailCard->setAttribute(Qt::WA_StyledBackground, true);
    detailCard->setObjectName(QStringLiteral("card"));
    auto* detailL = new QVBoxLayout(detailCard);
    detailL->setContentsMargins(16, 12, 16, 12);
    detailL->setSpacing(10);

    auto* head = new QHBoxLayout;
    nameLabel_ = new QLabel(detailCard);
    nameLabel_->setObjectName(QStringLiteral("cardTitle"));
    descLabel_ = new QLabel(detailCard);
    descLabel_->setObjectName(QStringLiteral("secondary"));
    auto* nameCol = new QVBoxLayout;
    nameCol->setSpacing(2);
    nameCol->addWidget(nameLabel_);
    nameCol->addWidget(descLabel_);
    head->addLayout(nameCol, 1);

    auto* seg = new QFrame(detailCard);
    seg->setObjectName(QStringLiteral("segmented"));
    auto* segL = new QHBoxLayout(seg);
    segL->setContentsMargins(4, 4, 4, 4);
    segL->setSpacing(4);
    v4Btn_ = new QPushButton(QStringLiteral("IPv4"), seg);
    v4Btn_->setCheckable(true);
    v4Btn_->setChecked(true);
    v6Btn_ = new QPushButton(QStringLiteral("IPv6"), seg);
    v6Btn_->setCheckable(true);
    segL->addWidget(v4Btn_);
    segL->addWidget(v6Btn_);
    connect(v4Btn_, &QPushButton::toggled, this, [this](bool on) {
        if (on) { v6Btn_->setChecked(false); v6View_ = false; reloadDetail(); }
    });
    connect(v6Btn_, &QPushButton::toggled, this, [this](bool on) {
        if (on) { v4Btn_->setChecked(false); v6View_ = true; reloadDetail(); }
    });
    head->addWidget(seg);
    detailL->addLayout(head);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(6);
    auto addCell = [&](int row, int col, const QString& key, const QString& text) {
        auto* box = new QVBoxLayout;
        box->setSpacing(2);
        auto* k = new QLabel(text, detailCard);
        k->setObjectName(QStringLiteral("secondary"));
        auto* v = new QLabel(detailCard);
        v->setTextInteractionFlags(Qt::TextSelectableByMouse);
        box->addWidget(k);
        box->addWidget(v);
        infoValues_[key] = v;
        grid->addLayout(box, row, col);
    };
    addCell(0, 0, QStringLiteral("mode"),    QStringLiteral("获取方式"));
    addCell(0, 1, QStringLiteral("link"),    QStringLiteral("链路状态"));
    addCell(1, 0, QStringLiteral("ip"),       QStringLiteral("IPv4 地址"));
    addCell(1, 1, QStringLiteral("mask"),    QStringLiteral("子网掩码"));
    addCell(2, 0, QStringLiteral("gateway"), QStringLiteral("默认网关"));
    addCell(2, 1, QStringLiteral("speed"),    QStringLiteral("链路速率"));
    addCell(3, 0, QStringLiteral("dns1"),    QStringLiteral("首选 DNS"));
    addCell(3, 1, QStringLiteral("dns2"),    QStringLiteral("备用 DNS"));
    addCell(4, 0, QStringLiteral("mac"),     QStringLiteral("MAC 地址"));
    detailL->addLayout(grid);
    root->addWidget(detailCard);

    // 下部：表单卡 + 配置库卡
    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(14);
    bottom->addWidget([this]() -> QWidget* {
        auto* card = new QFrame(this);
        card->setAttribute(Qt::WA_StyledBackground, true);
        card->setObjectName(QStringLiteral("card"));
        auto* l = new QVBoxLayout(card);
        l->setContentsMargins(16, 12, 16, 12);
        l->setSpacing(8);

        auto* title = new QLabel(QStringLiteral("IP 配置"), card);
        title->setObjectName(QStringLiteral("cardTitle"));
        l->addWidget(title);

        auto* radioRow = new QHBoxLayout;
        dhcpRadio_ = new QRadioButton(QStringLiteral("DHCP 自动获取"), card);
        staticRadio_ = new QRadioButton(QStringLiteral("固定 IP"), card);
        radioRow->addWidget(dhcpRadio_);
        radioRow->addWidget(staticRadio_);
        radioRow->addStretch();
        l->addLayout(radioRow);
        connect(dhcpRadio_, &QRadioButton::toggled, this, [this](bool on) {
            // DHCP 下框内为系统下发的只读值，用只读态保留正常文字色，避免禁用调色板把文字压得过淡
            ipEdit_->setReadOnly(on); maskEdit_->setReadOnly(on);
            gwEdit_->setReadOnly(on); dns1Edit_->setReadOnly(on);
            dns2Edit_->setReadOnly(on);
        });

        auto* form = new QGridLayout;
        form->setHorizontalSpacing(12);
        form->setVerticalSpacing(8);
        // 标签与对应输入框组成一个竖排单元，标签紧贴自己的框上方，避免分行 grid 间距被挤压导致贴框
        auto makeField = [card](const QString& text, QLineEdit*& ptr) -> QWidget* {
            auto* w = new QWidget(card);
            auto* v = new QVBoxLayout(w);
            v->setContentsMargins(0, 0, 0, 0);
            v->setSpacing(3);
            auto* lab = new QLabel(text, w);
            ptr = new QLineEdit(w);
            ptr->setFixedHeight(34);
            v->addWidget(lab);
            v->addWidget(ptr);
            return w;
        };
        form->addWidget(makeField(QStringLiteral("IP 地址"), ipEdit_), 0, 0);
        form->addWidget(makeField(QStringLiteral("子网掩码"), maskEdit_), 0, 1);
        form->addWidget(makeField(QStringLiteral("默认网关（可选）"), gwEdit_), 1, 0);
        form->addWidget(makeField(QStringLiteral("首选 DNS（可选）"), dns1Edit_), 1, 1);
        form->addWidget(makeField(QStringLiteral("备用 DNS（可选）"), dns2Edit_), 2, 0);
        l->addLayout(form);

        auto* sep = new QLabel(QStringLiteral("仅修改 DNS"), card);
        sep->setObjectName(QStringLiteral("secondary"));
        l->addWidget(sep);
        auto* dnsOnlyRow = new QHBoxLayout;
        onlyDns1Edit_ = new QLineEdit(card);
        onlyDns1Edit_->setPlaceholderText(QStringLiteral("首选 DNS"));
        onlyDns1Edit_->setFixedHeight(34);
        onlyDns2Edit_ = new QLineEdit(card);
        onlyDns2Edit_->setPlaceholderText(QStringLiteral("备用 DNS"));
        onlyDns2Edit_->setFixedHeight(34);
        auto* applyDnsBtn = new QPushButton(QStringLiteral("应用 DNS"), card);
        connect(applyDnsBtn, &QPushButton::clicked, this, &NetManagerWidget::onApplyDnsOnly);
        dnsOnlyRow->addWidget(onlyDns1Edit_, 1);
        dnsOnlyRow->addWidget(onlyDns2Edit_, 1);
        dnsOnlyRow->addWidget(applyDnsBtn, 0);
        l->addLayout(dnsOnlyRow);

        auto* btnRow = new QHBoxLayout;
        auto* applyBtn = new QPushButton(QStringLiteral("应用"), card);
        applyBtn->setObjectName(QStringLiteral("primary"));
        applyBtn->setFixedHeight(32);
        connect(applyBtn, &QPushButton::clicked, this, &NetManagerWidget::onApply);
        auto* saveBtn = new QPushButton(QStringLiteral("保存"), card);
        saveBtn->setFixedHeight(32);
        connect(saveBtn, &QPushButton::clicked, this, &NetManagerWidget::onSaveProfile);
        btnRow->addWidget(applyBtn);
        btnRow->addWidget(saveBtn);
        btnRow->addStretch();
        l->addLayout(btnRow);
        return card;
    }(), 1);

    // 配置库卡
    auto* profileCard = new QFrame(page);
    profileCard->setAttribute(Qt::WA_StyledBackground, true);
    profileCard->setObjectName(QStringLiteral("card"));
    profileCard->setFixedWidth(320);
    auto* pl = new QVBoxLayout(profileCard);
    pl->setContentsMargins(16, 14, 16, 12);
    pl->setSpacing(10);
    auto* pHead = new QHBoxLayout;
    auto* pTitle = new QLabel(QStringLiteral("配置库"), profileCard);
    pTitle->setObjectName(QStringLiteral("cardTitle"));
    pHead->addWidget(pTitle);
    pHead->addStretch();
    auto* addBtn = new QPushButton(QStringLiteral("+ 新增"), profileCard);
    connect(addBtn, &QPushButton::clicked, this, &NetManagerWidget::onAddProfile);
    pHead->addWidget(addBtn);
    pl->addLayout(pHead);
    profileList_ = new QListWidget(profileCard);
    profileList_->setFrameShape(QFrame::NoFrame);
    pl->addWidget(profileList_, 1);
    bottom->addWidget(profileCard, 0);

    root->addLayout(bottom, 1);
    scroll->setWidget(content);
    return page;
}

void NetManagerWidget::reloadDetail()
{
    const treasure::AdapterInfo* a = currentAdapter();
    if (!a) {
        nameLabel_->setText(QStringLiteral("未选择网卡"));
        descLabel_->setText(QString());
        for (auto it = infoValues_.begin(); it != infoValues_.end(); ++it)
            it.value()->setText(QStringLiteral("—"));
        return;
    }

    nameLabel_->setText(a->name);
    descLabel_->setText(a->description);

    const QStringList ips = v6View_
        ? [&] { QStringList l; for (const auto& x : a->v6) l << x.address; return l; }()
        : [&] { QStringList l; for (const auto& x : a->v4) l << x.address; return l; }();
    const QStringList prefixes = v6View_
        ? [&] { QStringList l; for (const auto& x : a->v6) l << x.prefix; return l; }()
        : [&] { QStringList l; for (const auto& x : a->v4) l << x.prefix; return l; }();

    auto set = [&](const QString& key, const QString& val) {
        if (infoValues_.contains(key)) infoValues_[key]->setText(val.isEmpty() ? QStringLiteral("—") : val);
    };
    set(QStringLiteral("mode"),   a->dhcp4 ? QStringLiteral("DHCP") : QStringLiteral("固定 IP"));
    set(QStringLiteral("link"),  a->up ? QStringLiteral("已连接") : QStringLiteral("已禁用"));
    set(QStringLiteral("ip"),     ips.join(QStringLiteral(", ")));
    set(QStringLiteral("mask"),   prefixes.join(QStringLiteral(", ")));
    set(QStringLiteral("gateway"), v6View_ ? a->gateway6 : a->gateway4);
    set(QStringLiteral("speed"),  a->linkSpeed);
    const QStringList dns = v6View_ ? a->dns6 : a->dns4;
    set(QStringLiteral("dns1"),  dns.isEmpty() ? QString() : dns.first());
    set(QStringLiteral("dns2"),  dns.size() > 1 ? dns.at(1) : QString());
    set(QStringLiteral("mac"),    a->mac);
}

void NetManagerWidget::reloadFormFromAdapter()
{
    const treasure::AdapterInfo* a = currentAdapter();
    if (!a) return;
    dhcpRadio_->blockSignals(true);
    staticRadio_->blockSignals(true);
    dhcpRadio_->setChecked(a->dhcp4);
    staticRadio_->setChecked(!a->dhcp4);
    dhcpRadio_->blockSignals(false);
    staticRadio_->blockSignals(false);

    if (!a->v4.isEmpty()) {
        ipEdit_->setText(a->v4.first().address);
        maskEdit_->setText(a->v4.first().prefix);
    } else {
        ipEdit_->clear(); maskEdit_->clear();
    }
    gwEdit_->setText(a->gateway4);
    dns1Edit_->setText(a->dns4.isEmpty() ? QString() : a->dns4.first());
    dns2Edit_->setText(a->dns4.size() > 1 ? a->dns4.at(1) : QString());
    onlyDns1Edit_->setText(dns1Edit_->text());
    onlyDns2Edit_->setText(dns2Edit_->text());
    ipEdit_->setReadOnly(a->dhcp4);
    maskEdit_->setReadOnly(a->dhcp4);
    gwEdit_->setReadOnly(a->dhcp4);
    dns1Edit_->setReadOnly(a->dhcp4);
    dns2Edit_->setReadOnly(a->dhcp4);
}

QString NetManagerWidget::currentTarget() const
{
    const treasure::AdapterInfo* a = currentAdapter();
    if (a && !a->gateway4.isEmpty()) return a->gateway4;
    return QStringLiteral("223.5.5.5");
}

QWidget* NetManagerWidget::buildScanPage()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    auto* tool = new QHBoxLayout;
    segmentEdit_ = new QLineEdit(page);
    segmentEdit_->setPlaceholderText(QStringLiteral("网段起始 IP，如 192.168.5.1"));
    segmentEdit_->setMaximumWidth(220);
    hostSearchEdit_ = new QLineEdit(page);
    hostSearchEdit_->setPlaceholderText(QStringLiteral("按 IP / 主机名搜索"));
    onlineOnlyCheck_ = new QCheckBox(QStringLiteral("仅在线"), page);
    scanBtn_ = new QPushButton(QStringLiteral("开始扫描"), page);
    scanBtn_->setObjectName(QStringLiteral("primary"));
    connect(scanBtn_, &QPushButton::clicked, this, &NetManagerWidget::onScanStart);
    tool->addWidget(segmentEdit_);
    tool->addWidget(hostSearchEdit_, 1);
    tool->addWidget(onlineOnlyCheck_);
    tool->addWidget(scanBtn_);
    root->addLayout(tool);

    hostTable_ = new QTableWidget(page);
    hostTable_->setColumnCount(5);
    hostTable_->setHorizontalHeaderLabels({ QStringLiteral("IP"), QStringLiteral("主机名"),
        QStringLiteral("MAC"), QStringLiteral("状态"), QStringLiteral("最近在线") });
    hostTable_->horizontalHeader()->setStretchLastSection(true);
    hostTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    hostTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    root->addWidget(hostTable_, 1);

    scanWatcher_ = new QFutureWatcher<QList<treasure::ScannedHost>>(this);
    connect(scanWatcher_, &QFutureWatcher<QList<treasure::ScannedHost>>::finished, this, [this] {
        auto hosts = scanWatcher_->result();
        // 与跨次历史合并：本轮在线的更新记录；离线的回填历史主机名 / MAC / 最近在线时间
        for (auto& h : hosts) {
            auto it = hostHistory_.find(h.ip);
            if (h.online) {
                hostHistory_[h.ip] = h;
            } else if (it != hostHistory_.end()) {
                if (h.hostname.isEmpty()) h.hostname = it->hostname;
                if (h.mac.isEmpty()) h.mac = it->mac;
                if (h.lastSeenMs <= 0) h.lastSeenMs = it->lastSeenMs;
            }
        }
        treasure::saveHostHistory(hostHistory_.values());

        hostTable_->setRowCount(0);
        for (const treasure::ScannedHost& h : hosts) {
            const int row = hostTable_->rowCount();
            hostTable_->insertRow(row);
            hostTable_->setItem(row, 0, new QTableWidgetItem(h.ip));
            hostTable_->setItem(row, 1, new QTableWidgetItem(h.hostname));
            hostTable_->setItem(row, 2, new QTableWidgetItem(h.mac));
            auto* st = new QTableWidgetItem(h.online ? QStringLiteral("在线") : QStringLiteral("—"));
            st->setForeground(h.online ? QBrush(QColor("#40C882"))
                : QBrush(ThemeConfig::load().isLight() ? QColor("#5A6B7B") : QColor("#7E90A2")));
            hostTable_->setItem(row, 3, st);
            const QString last = h.lastSeenMs > 0
                ? QDateTime::fromMSecsSinceEpoch(h.lastSeenMs).toString(QStringLiteral("HH:mm:ss"))
                : QString();
            hostTable_->setItem(row, 4, new QTableWidgetItem(last));
        }
        scanBtn_->setText(QStringLiteral("开始扫描"));
    });

    connect(hostSearchEdit_, &QLineEdit::textChanged, this, [this] {
        const QString kw = hostSearchEdit_->text().trimmed().toLower();
        for (int r = 0; r < hostTable_->rowCount(); ++r) {
            const QString ip = hostTable_->item(r, 0)->text().toLower();
            const QString name = hostTable_->item(r, 1)->text().toLower();
            hostTable_->setRowHidden(r, !kw.isEmpty() && !ip.contains(kw) && !name.contains(kw));
        }
    });
    connect(onlineOnlyCheck_, &QCheckBox::toggled, this, [this](bool on) {
        for (int r = 0; r < hostTable_->rowCount(); ++r) {
            const bool online = hostTable_->item(r, 3)->text() == QStringLiteral("在线");
            hostTable_->setRowHidden(r, on && !online);
        }
    });

    return page;
}

QWidget* NetManagerWidget::buildDiagPage()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    auto* tool = new QHBoxLayout;
    auto* cmdBox = new QComboBox(page);
    const auto cmds = treasure::diagnoseCommands();
    for (const auto& c : cmds) cmdBox->addItem(c.title, c.key);
    diagTargetEdit_ = new QLineEdit(page);
    diagTargetEdit_->setPlaceholderText(QStringLiteral("目标（网关 / 域名 / IP，可选）"));
    diagTargetEdit_->setText(currentTarget());
    auto* runBtn = new QPushButton(QStringLiteral("执行"), page);
    runBtn->setObjectName(QStringLiteral("primary"));
    connect(runBtn, &QPushButton::clicked, this, [this, cmdBox] {
        onRunCommand(cmdBox->currentData().toString());
    });
    diagStopBtn_ = new QPushButton(QStringLiteral("停止"), page);
    diagStopBtn_->setEnabled(false);
    connect(diagStopBtn_, &QPushButton::clicked, this, &NetManagerWidget::onStopDiagnostics);
    auto* copyBtn = new QPushButton(QStringLiteral("复制结果"), page);
    connect(copyBtn, &QPushButton::clicked, this, &NetManagerWidget::onCopyDiagnostics);
    tool->addWidget(cmdBox);
    tool->addWidget(diagTargetEdit_, 1);
    tool->addWidget(runBtn);
    tool->addWidget(diagStopBtn_);
    tool->addWidget(copyBtn);
    root->addLayout(tool);

    diagOutput_ = new QPlainTextEdit(page);
    diagOutput_->setReadOnly(true);
    diagOutput_->setPlaceholderText(QStringLiteral("选择命令后点击「执行」，输出将逐行刷新…"));
    root->addWidget(diagOutput_, 1);

    auto* runner = new treasure::DiagnosticsRunner(this);
    runner_ = runner;
    connect(runner, &treasure::DiagnosticsRunner::lineReady, this, [this](const QString& line) {
        appendHighlighted(line);
    });
    connect(runner, &treasure::DiagnosticsRunner::finished, this, [this](bool ok, const QString& tail) {
        diagOutput_->appendPlainText(QStringLiteral("[%1] %2").arg(ok ? QStringLiteral("完成") : QStringLiteral("结束"), tail));
        diagStopBtn_->setEnabled(false);
    });

    return page;
}

QWidget* NetManagerWidget::buildDnsPage()
{
    auto* page = new QWidget(this);
    auto* root = new QVBoxLayout(page);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    auto* tool = new QHBoxLayout;
    tcpCheck_ = new QCheckBox(QStringLiteral("TCP DNS"), page);
    coldCheck_ = new QCheckBox(QStringLiteral("冷查询"), page);
    benchBtn_ = new QPushButton(QStringLiteral("开始测速"), page);
    benchBtn_->setObjectName(QStringLiteral("primary"));
    connect(benchBtn_, &QPushButton::clicked, this, &NetManagerWidget::onBenchStart);
    auto* fillBtn = new QPushButton(QStringLiteral("填入最快主备"), page);
    connect(fillBtn, &QPushButton::clicked, this, &NetManagerWidget::onFillFastestDns);
    tool->addWidget(tcpCheck_);
    tool->addWidget(coldCheck_);
    tool->addStretch();
    tool->addWidget(fillBtn);
    tool->addWidget(benchBtn_);
    root->addLayout(tool);

    dnsTable_ = new QTableWidget(page);
    dnsTable_->setColumnCount(5);
    dnsTable_->setHorizontalHeaderLabels({ QStringLiteral("DNS"), QStringLiteral("名称"),
        QStringLiteral("地区"), QStringLiteral("延迟"), QStringLiteral("状态") });
    dnsTable_->horizontalHeader()->setStretchLastSection(true);
    dnsTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    root->addWidget(dnsTable_, 1);

    benchWatcher_ = new QFutureWatcher<QList<treasure::DnsResult>>(this);
    connect(benchWatcher_, &QFutureWatcher<QList<treasure::DnsResult>>::finished, this, [this] {
        dnsResults_ = benchWatcher_->result();
        std::sort(dnsResults_.begin(), dnsResults_.end(), [](const auto& a, const auto& b) {
            if (a.ok != b.ok) return a.ok;
            return a.latencyMs < b.latencyMs;
        });
        dnsTable_->setRowCount(0);
        for (const auto& r : dnsResults_) {
            const int row = dnsTable_->rowCount();
            dnsTable_->insertRow(row);
            dnsTable_->setItem(row, 0, new QTableWidgetItem(r.provider.ip));
            dnsTable_->setItem(row, 1, new QTableWidgetItem(r.provider.name));
            dnsTable_->setItem(row, 2, new QTableWidgetItem(r.provider.region));
            dnsTable_->setItem(row, 3, new QTableWidgetItem(
                r.ok ? QStringLiteral("%1 ms").arg(r.latencyMs) : QStringLiteral("超时")));
            auto* st = new QTableWidgetItem(r.ok ? QStringLiteral("可用") : QStringLiteral("失败"));
            st->setForeground(r.ok ? QBrush(QColor("#40C882")) : QBrush(QColor("#E5484D")));
            dnsTable_->setItem(row, 4, st);
        }
        benchBtn_->setText(QStringLiteral("开始测速"));
    });

    return page;
}

void NetManagerWidget::onMonitorTick()
{
    QString err;
    const auto snap = treasure::enumerateAdapters(&err);
    const treasure::AdapterInfo* cur = currentAdapter();
    if (!cur) return;

    const auto it = std::find_if(snap.begin(), snap.end(),
        [&](const treasure::AdapterInfo& x) { return x.guid == cur->guid; });
    if (it == snap.end()) return;

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    OctetSnap& last = lastOctets_[cur->guid];

    // 未连接 / 已禁用网卡：速率为 0、清空趋势曲线，状态标注「未连接」，并重置快照避免切回时差分跳变
    if (!it->up) {
        last.sent = it->bytesSent;
        last.recv = it->bytesRecv;
        last.ms = 0;
        history_.reset();
        txChart_->setSamples(history_.samples());
        rxChart_->setSamples(history_.samples());
        txRateLabel_->setText(treasure::formatRate(0));
        rxRateLabel_->setText(treasure::formatRate(0));
        if (trafficStateLabel_) {
            trafficStateLabel_->setText(QStringLiteral("● 未连接"));
            trafficStateLabel_->setStyleSheet(ThemeConfig::load().isLight()
                ? QStringLiteral("color: #5A6B7B;") : QStringLiteral("color: #7E90A2;"));
        }
    } else {
        qint64 txBps = 0, rxBps = 0;
        if (last.ms > 0) {
            const double secs = qMax(1.0, (now - last.ms) / 1000.0);
            txBps = qMax<qint64>(0, (it->bytesSent - last.sent) / static_cast<qint64>(secs));
            rxBps = qMax<qint64>(0, (it->bytesRecv - last.recv) / static_cast<qint64>(secs));
            totalSent_ += qMax<qint64>(0, it->bytesSent - last.sent);
            totalRecv_ += qMax<qint64>(0, it->bytesRecv - last.recv);
        }
        last.sent = it->bytesSent;
        last.recv = it->bytesRecv;
        last.ms = now;

        history_.push(txBps, rxBps);
        txChart_->setSamples(history_.samples());
        rxChart_->setSamples(history_.samples());
        txRateLabel_->setText(treasure::formatRate(txBps));
        rxRateLabel_->setText(treasure::formatRate(rxBps));
        if (trafficStateLabel_) {
            trafficStateLabel_->setText(QStringLiteral("● 实时监测"));
            trafficStateLabel_->setStyleSheet(QStringLiteral("color: #40C882;"));
        }
    }

    txTotalLabel_->setText(QStringLiteral("累计 %1").arg(treasure::formatBytes(totalSent_)));
    rxTotalLabel_->setText(QStringLiteral("累计 %1").arg(treasure::formatBytes(totalRecv_)));

    const qint64 dur = now - monitorStartMs_;
    const int mins = static_cast<int>(dur / 60000);
    const int secs = static_cast<int>((dur % 60000) / 1000);
    durationLabel_->setText(QStringLiteral("监控时长 %1:%2").arg(mins, 2, 10, QLatin1Char('0'))
                            .arg(secs, 2, 10, QLatin1Char('0')));
}

void NetManagerWidget::onScanStart()
{
    QString base = segmentEdit_->text().trimmed();
    if (base.isEmpty()) {
        const treasure::AdapterInfo* a = currentAdapter();
        base = (a && !a->v4.isEmpty()) ? a->v4.first().address : QStringLiteral("192.168.1.1");
        segmentEdit_->setText(base);
    }
    scanCancel_.store(false);
    scanBtn_->setText(QStringLiteral("扫描中…"));
    scanWatcher_->setFuture(QtConcurrent::run([base, this] {
        return treasure::scanSubnet(base, 800, &scanCancel_);
    }));
}

void NetManagerWidget::onBenchStart()
{
    benchBtn_->setText(QStringLiteral("测速中…"));
    const auto providers = treasure::builtinDns();
    const bool tcp = tcpCheck_->isChecked();
    const bool cold = coldCheck_->isChecked();
    benchWatcher_->setFuture(QtConcurrent::run([providers, tcp, cold] {
        return treasure::benchmarkDns(providers, QStringLiteral("www.baidu.com"), tcp, cold, 1500);
    }));
}

void NetManagerWidget::onRunCommand(const QString& key)
{
    const auto cmds = treasure::diagnoseCommands();
    const auto it = std::find_if(cmds.begin(), cmds.end(),
        [&](const treasure::DiagnoseCommand& c) { return c.key == key; });
    if (it == cmds.end()) return;
    auto* runner = static_cast<treasure::DiagnosticsRunner*>(runner_);
    diagOutput_->clear();
    runner->start(*it, diagTargetEdit_->text().trimmed());
    diagStopBtn_->setEnabled(true);
}

void NetManagerWidget::onStopDiagnostics()
{
    if (auto* runner = static_cast<treasure::DiagnosticsRunner*>(runner_)) runner->stop();
}

void NetManagerWidget::onCopyDiagnostics()
{
    diagOutput_->selectAll();
    diagOutput_->copy();
    diagOutput_->moveCursor(QTextCursor::End);
}

void NetManagerWidget::appendHighlighted(const QString& line)
{
    if (line.isEmpty()) return;
    QTextCursor cur(diagOutput_->document());
    cur.movePosition(QTextCursor::End);

    static const QRegularExpression re(
        QStringLiteral("\\b\\d{1,3}(?:\\.\\d{1,3}){3}\\b"
                       "|失败|拒绝访问|超时|请求超时|无法|denied|error|could not|unreachable|timed out"
                       "|成功|完成|reply from|可达|已刷新"));
    static const QRegularExpression ipRe(QStringLiteral("^\\d{1,3}(?:\\.\\d{1,3}){3}$"));
    static const QRegularExpression errRe(
        QStringLiteral("失败|拒绝|超时|无法|denied|error|could not|unreachable|timed out"));

    QTextCharFormat baseFmt;
    int last = 0;
    auto matches = re.globalMatch(line);
    while (matches.hasNext()) {
        const auto m = matches.next();
        if (m.capturedStart() > last)
            cur.insertText(line.mid(last, m.capturedStart() - last), baseFmt);
        const QString cap = m.captured(0);
        QTextCharFormat f;
        if (ipRe.match(cap).hasMatch())
            f.setForeground(QColor("#5AA0FF"));
        else if (errRe.match(cap).hasMatch())
            f.setForeground(QColor("#E5484D"));
        else
            f.setForeground(QColor("#40C882"));
        cur.insertText(cap, f);
        last = m.capturedEnd();
    }
    if (last < line.size()) cur.insertText(line.mid(last), baseFmt);
    cur.insertText(QStringLiteral("\n"));
}

void NetManagerWidget::onFillFastestDns()
{
    QList<treasure::DnsResult> ok;
    for (const auto& r : dnsResults_) if (r.ok) ok << r;
    if (ok.isEmpty()) return;
    dns1Edit_->setText(ok.first().provider.ip);
    onlyDns1Edit_->setText(ok.first().provider.ip);
    if (ok.size() > 1) {
        dns2Edit_->setText(ok.at(1).provider.ip);
        onlyDns2Edit_->setText(ok.at(1).provider.ip);
    }
}

void NetManagerWidget::applyWithPrivilege(const treasure::NetProfile& p)
{
    const treasure::AdapterInfo* a = currentAdapter();
    if (!a) {
        makeMessageBox("warning", this, QStringLiteral("提示"), QStringLiteral("未选择网卡"))->exec();
        return;
    }
    auto res = treasure::applyProfile(a->name, p);
    if (!res.ok && res.needAdmin) res = treasure::applyProfileElevated(a->name, p);
    makeMessageBox(res.ok ? "information" : "warning", this,
                   QStringLiteral("IP 配置"), res.message)->exec();
    if (res.ok) QTimer::singleShot(800, this, &NetManagerWidget::refreshAdapters);
}

void NetManagerWidget::onApply()
{
    treasure::NetProfile p;
    p.dhcp = dhcpRadio_->isChecked();
    p.dnsOnly = false;
    if (!p.dhcp) {
        p.ip = ipEdit_->text().trimmed();
        p.mask = maskEdit_->text().trimmed();
        p.gateway = gwEdit_->text().trimmed();
        if (!treasure::isValidIpv4(p.ip) || !treasure::isValidMask(p.mask)) {
            makeMessageBox("warning", this, QStringLiteral("校验失败"),
                           QStringLiteral("IP 地址或子网掩码格式不正确"))->exec();
            return;
        }
    }
    p.dns1 = dns1Edit_->text().trimmed();
    p.dns2 = dns2Edit_->text().trimmed();
    applyWithPrivilege(p);
}

void NetManagerWidget::onApplyDnsOnly()
{
    treasure::NetProfile p;
    p.dhcp = false;
    p.dnsOnly = true;
    p.dns1 = onlyDns1Edit_->text().trimmed();
    p.dns2 = onlyDns2Edit_->text().trimmed();
    if (p.dns1.isEmpty()) {
        makeMessageBox("warning", this, QStringLiteral("校验失败"),
                       QStringLiteral("首选 DNS 不能为空"))->exec();
        return;
    }
    applyWithPrivilege(p);
}

void NetManagerWidget::onSaveProfile()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("保存配置"),
        QStringLiteral("配置名称："), QLineEdit::Normal, QString(), &ok);
    if (!ok || name.trimmed().isEmpty()) return;

    treasure::NetProfile p;
    p.id = treasure::generateProfileId();
    p.name = name.trimmed();
    p.dhcp = dhcpRadio_->isChecked();
    p.ip = ipEdit_->text().trimmed();
    p.mask = maskEdit_->text().trimmed();
    p.gateway = gwEdit_->text().trimmed();
    p.dns1 = dns1Edit_->text().trimmed();
    p.dns2 = dns2Edit_->text().trimmed();
    profiles_ << p;
    treasure::saveProfiles(profiles_);
    reloadProfiles();
}

void NetManagerWidget::onAddProfile()
{
    onSaveProfile();
}

void NetManagerWidget::onEditProfile()
{
    const int row = profileList_->currentRow();
    if (row < 0 || row >= profiles_.size()) return;
    treasure::NetProfile& p = profiles_[row];
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("编辑配置"),
        QStringLiteral("配置名称："), QLineEdit::Normal, p.name, &ok);
    if (!ok) return;
    p.name = name.trimmed();
    p.dhcp = dhcpRadio_->isChecked();
    p.ip = ipEdit_->text().trimmed();
    p.mask = maskEdit_->text().trimmed();
    p.gateway = gwEdit_->text().trimmed();
    p.dns1 = dns1Edit_->text().trimmed();
    p.dns2 = dns2Edit_->text().trimmed();
    treasure::saveProfiles(profiles_);
    reloadProfiles();
}

void NetManagerWidget::onApplyProfile(int row)
{
    if (row < 0 || row >= profiles_.size()) return;
    applyWithPrivilege(profiles_[row]);
}

void NetManagerWidget::onDeleteProfile(int row)
{
    if (row < 0 || row >= profiles_.size()) return;
    auto* box = makeMessageBox("question", this, QStringLiteral("删除配置"),
        QStringLiteral("确定删除配置「%1」？").arg(profiles_[row].name));
    if (box->exec() != QMessageBox::Yes) return;
    profiles_.removeAt(row);
    treasure::saveProfiles(profiles_);
    reloadProfiles();
}

void NetManagerWidget::reloadProfiles()
{
    profileList_->blockSignals(true);
    profileList_->clear();
    for (int i = 0; i < profiles_.size(); ++i) {
        const treasure::NetProfile& p = profiles_[i];
        auto* item = new QListWidgetItem(profileList_);
        auto* row = new QWidget;
        auto* l = new QVBoxLayout(row);
        l->setContentsMargins(8, 6, 8, 6);
        l->setSpacing(4);

        auto* top = new QHBoxLayout;
        auto* title = new QLabel(p.name, row);
        title->setStyleSheet(QStringLiteral("font-weight: 600;"));
        top->addWidget(title);
        top->addStretch();
        auto* editBtn = new QPushButton(QStringLiteral("编辑"), row);
        auto* useBtn = new QPushButton(QStringLiteral("套用"), row);
        auto* delBtn = new QPushButton(QStringLiteral("删除"), row);
        delBtn->setObjectName(QStringLiteral("danger"));
        connect(editBtn, &QPushButton::clicked, this, [this] { onEditProfile(); });
        connect(useBtn, &QPushButton::clicked, this, [this, i] { onApplyProfile(i); });
        connect(delBtn, &QPushButton::clicked, this, [this, i] { onDeleteProfile(i); });
        top->addWidget(editBtn);
        top->addWidget(useBtn);
        top->addWidget(delBtn);
        l->addLayout(top);

        const QString param = p.dhcp ? QStringLiteral("DHCP 自动获取")
            : QStringLiteral("%1/%2  网关 %3").arg(p.ip, p.mask, p.gateway);
        auto* desc = new QLabel(param, row);
        desc->setObjectName(QStringLiteral("secondary"));
        l->addWidget(desc);

        item->setSizeHint(row->sizeHint());
        profileList_->addItem(item);
    }
    profileList_->blockSignals(false);
}

} // namespace dc
