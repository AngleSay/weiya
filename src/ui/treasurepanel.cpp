#include "treasurepanel.h"

#include "antirevokewidget.h"
#include "phonegeneratorwidget.h"
#include "idcardgeneratorwidget.h"
#include "hostsmanagerwidget.h"
#include "netmanagerwidget.h"
#include "maintenancewidget.h"
#include "connectioninspectorwidget.h"
#include "optimizationwidget.h"
#include "filelockerwidget.h"
#include "firewallwidget.h"
#include "apptheme.h"
#include "theme.h"

#include <QColor>
#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QSizePolicy>
#include <QPalette>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTextStream>

namespace dc {

namespace {

// 补丁数据版本（对应上游 Data/<版本>/patch.json）
const char* kDataVersion = "2.2";

QStringList mirrorUrls()
{
    return {
        QStringLiteral("https://revoke-msg.oss-cn-hangzhou.aliyuncs.com/%1/patch.json").arg(kDataVersion),
        QStringLiteral("https://raw.gitmirror.com/huiyadanli/RevokeMsgPatcher/master/RevokeMsgPatcher.Assistant/Data/%1/patch.json").arg(kDataVersion),
        QStringLiteral("https://cdn.jsdelivr.net/gh/huiyadanli/RevokeMsgPatcher@master/RevokeMsgPatcher.Assistant/Data/%1/patch.json").arg(kDataVersion),
        QStringLiteral("https://raw.githubusercontent.com/huiyadanli/RevokeMsgPatcher/master/RevokeMsgPatcher.Assistant/Data/%1/patch.json").arg(kDataVersion),
    };
}

QString cacheFilePath()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + QStringLiteral("/AppData/Roaming/WeiYa");
#else
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(base);
    return base + QStringLiteral("/patch-cache.json");
}

// 可点击的功能卡片（板面色 / 描边 / 圆角 / 悬停由全局 QSS #featureCard 统一）
class FeatureCardFrame : public QFrame {
    Q_OBJECT
public:
    explicit FeatureCardFrame(QWidget* parent = nullptr) : QFrame(parent)
    {
        setAttribute(Qt::WA_StyledBackground, true);
        setCursor(Qt::PointingHandCursor);
        setObjectName("featureCard");
    }
signals:
    void clicked();
protected:
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton && rect().contains(e->pos())) emit clicked();
        QFrame::mouseReleaseEvent(e);
    }
};

} // namespace

TreasurePanel::TreasurePanel(QWidget* parent) : QWidget(parent)
{
    // 面板自身透明由全局 QSS（pageRoot / 透明视口）接管；
    // 子级卡片的 #card / #featureCard 样式背景需要 WA_StyledBackground 才会填充。
    setAttribute(Qt::WA_StyledBackground, true);
    buildUi();
    refreshPatchInfo(false);
    refreshPatchInfo(true);
}

void TreasurePanel::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("百宝箱", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* hint = new QLabel("点击功能卡片打开对应工具", this);
    hint->setObjectName("secondary");
    layout->addWidget(hint);

    // 补丁信息状态条（统一卡片容器）
    auto* infoCard = new QFrame;
    infoCard->setAttribute(Qt::WA_StyledBackground, true);
    infoCard->setObjectName("card");
    auto* infoRow = new QHBoxLayout(infoCard);
    infoRow->setContentsMargins(16, 12, 16, 12);
    infoRow->setSpacing(8);
    patchStatus_ = new QLabel("正在加载补丁信息…", infoCard);
    patchStatus_->setObjectName("secondary");
    auto* btnRefresh = new QPushButton("刷新补丁信息", infoCard);
    btnRefresh->setFixedHeight(32);
    connect(btnRefresh, &QPushButton::clicked, this, [this] { refreshPatchInfo(true); });
    infoRow->addWidget(patchStatus_, 1);
    infoRow->addWidget(btnRefresh, 0, Qt::AlignVCenter);
    layout->addWidget(infoCard);

    // 功能卡片墙：按「网络 / 实用工具 / 开发辅助」分组，同组卡片连续排布。
    gridHost_ = new QWidget(this);
    layout->addWidget(gridHost_, 1);

    const QList<FeatureCard> allFeatures = {
        { QStringLiteral("antirevoke"), QStringLiteral("消息防撤回"),
          QStringLiteral("QQ / 微信防撤回，对方撤回后消息仍保留；支持微信多开补丁"),
          QStringLiteral(":/icons/shield.svg"), QString() },
        { QStringLiteral("phonegen"), QStringLiteral("手机号生成器"),
          QStringLiteral("按移动 / 联通 / 电信 / 广电号段随机生成 11 位占位手机号，支持批量去重与导出"),
          QStringLiteral(":/icons/phone.svg"), QString() },
        { QStringLiteral("idgen"), QStringLiteral("身份证生成器"),
          QStringLiteral("按省份 / 出生日期 / 性别规则随机生成 18 位占位身份证号（含校验位），支持批量去重与导出"),
          QStringLiteral(":/icons/idcard.svg"), QString() },
        { QStringLiteral("hosts"), QStringLiteral("Hosts 管理"),
          QStringLiteral("多套本地 / 远程 hosts 方案一键启停组合，规则增删改、在线拉取、导入导出与自动备份"),
          QStringLiteral(":/icons/hosts.svg"), QString() },
        { QStringLiteral("netmanager"), QStringLiteral("网卡管理"),
          QStringLiteral("网卡枚举、固定 IP / DHCP / DNS 一键切换、配置库套用、主机扫描、网络诊断与 DNS 测速"),
          QStringLiteral(":/icons/network.svg"), QString() },
        { QStringLiteral("firewall"), QStringLiteral("防火墙与远程访问"),
          QStringLiteral("查看防火墙各配置文件开关、远程桌面被连接状态，枚举并启停入站端口规则、新增端口放行"),
          QStringLiteral(":/icons/shield.svg"), QString() },
        { QStringLiteral("maintenance"), QStringLiteral("系统维护"),
          QStringLiteral("刷新 DNS 缓存、重建图标缓存、重启资源管理器等经过验证的一键修复动作"),
          QStringLiteral(":/icons/shield.svg"), QString() },
        { QStringLiteral("netinspect"), QStringLiteral("连接排查"),
          QStringLiteral("枚举本机 TCP / UDP 端点与占用进程，按地址 / 端口 / 进程过滤，只读查看"),
          QStringLiteral(":/icons/network.svg"), QString() },
        { QStringLiteral("optimization"), QStringLiteral("系统优化"),
          QStringLiteral("性能 / 隐私 / 外观分组开关，HKCU 级注册表项，切换即时生效且可回滚"),
          QStringLiteral(":/icons/clean.svg"), QString() },
        { QStringLiteral("filelock"), QStringLiteral("文件占用"),
          QStringLiteral("输入文件或目录，基于 Restart Manager 定位占用它的进程，只读查看"),
          QStringLiteral(":/icons/shield.svg"), QString() },
    };

    const QList<ToolGroup> groups = {
        { QStringLiteral("网络工具"), { "hosts", "netmanager", "firewall" } },
        { QStringLiteral("实用工具"), { "antirevoke", "maintenance", "netinspect", "optimization", "filelock" } },
        { QStringLiteral("开发辅助"), { "phonegen", "idgen" } },
    };

    QHash<QString, FeatureCard> byKey;
    for (const FeatureCard& f : allFeatures) byKey[f.key] = f;

    for (const ToolGroup& g : groups) {
        QList<FeatureCard> cards;
        for (const QString& k : g.keys) if (byKey.contains(k)) cards << byKey[k];
        if (cards.isEmpty()) continue;
        QWidget* gw = buildGroup(g.title, cards);
        layout->addWidget(gw);
    }
    layout->addStretch(1);
}

QWidget* TreasurePanel::buildFeatureCard(const FeatureCard& feature)
{
    auto* card = new FeatureCardFrame(gridHost_);
    card->setMinimumWidth(260);
    card->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(18, 16, 18, 16);
    cardLayout->setSpacing(10);

    auto* headRow = new QHBoxLayout;
    headRow->setSpacing(12);
    auto* badge = new QLabel(card);
    badge->setFixedSize(48, 48);
    badge->setAlignment(Qt::AlignCenter);
    const ThemeConfig cfg = ThemeConfig::load();
    const QColor pc(cfg.primary());
    badge->setStyleSheet(QString(
        "background-color: rgba(%1, %2, %3, 0.12); border-radius: 12px;")
        .arg(pc.red()).arg(pc.green()).arg(pc.blue()));
    badge->setPixmap(tintedSvgIcon(feature.icon, pc, QSize(26, 26)));
    auto* nameCol = new QVBoxLayout;
    nameCol->setSpacing(3);
    auto* name = new QLabel(feature.title, card);
    name->setObjectName("cardTitle");
    auto* desc = new QLabel(feature.desc, card);
    desc->setObjectName("secondary");
    desc->setWordWrap(true);
    nameCol->addWidget(name);
    nameCol->addWidget(desc);
    headRow->addWidget(badge);
    headRow->addLayout(nameCol, 1);
    cardLayout->addLayout(headRow);

    auto* bottomRow = new QHBoxLayout;
    auto* status = new QLabel("检测中…", card);
    status->setObjectName("secondary");
    cardStatuses_[feature.key] = status;
    auto* openHint = new QLabel("打开 ›", card);
    openHint->setStyleSheet(QString("background: transparent; color: %1; font-weight: 600;").arg(cfg.primary()));
    bottomRow->addWidget(status);
    bottomRow->addStretch(1);
    bottomRow->addWidget(openHint);
    cardLayout->addLayout(bottomRow);

    connect(card, &FeatureCardFrame::clicked, this, [this, key = feature.key] { openFeature(key); });
    return card;
}

QWidget* TreasurePanel::buildGroup(const QString& title, const QList<FeatureCard>& cards)
{
    auto* group = new QWidget(gridHost_);
    auto* gv = new QVBoxLayout(group);
    gv->setContentsMargins(0, 0, 0, 0);
    gv->setSpacing(10);

    auto* head = new QLabel(title, group);
    head->setObjectName("secondary");
    QFont f = head->font(); f.setBold(true); head->setFont(f);
    gv->addWidget(head);

    auto* grid = new QGridLayout;
    grid->setSpacing(14);
    grid->setContentsMargins(0, 0, 0, 0);

    QList<QWidget*> cardWidgets;
    for (int i = 0; i < cards.size(); ++i) {
        QWidget* card = buildFeatureCard(cards[i]);
        cards_.append({cards[i].key, card});
        if (cards[i].key != QStringLiteral("antirevoke")) {
            if (QLabel* st = cardStatuses_.value(cards[i].key)) st->setText(QStringLiteral("可用"));
        }
        cardWidgets << card;
    }
    groupGrids_.append({grid, cardWidgets});
    gv->addLayout(grid);
    relayoutGroup(grid, cardWidgets);
    return group;
}

int TreasurePanel::currentColumns() const
{
    // 一行最多三列；按容器宽度回落，每列最小约 274（卡片 260 + 间距 14）
    const int avail = gridHost_ && gridHost_->width() > 0 ? gridHost_->width() : width();
    return qBound(1, avail / 274, 3);
}

void TreasurePanel::relayoutGroup(QGridLayout* grid, const QList<QWidget*>& cards)
{
    if (!grid || cards.isEmpty()) return;
    const int cols = currentColumns();
    // 移除旧布局项（卡片控件本身保留，仅脱离网格）
    while (grid->count() > 0) grid->takeAt(0);
    for (int c = 0; c < cols; ++c) grid->setColumnStretch(c, 1);
    for (int i = 0; i < cards.size(); ++i)
        grid->addWidget(cards[i], i / cols, i % cols);
}

void TreasurePanel::relayoutCards()
{
    // 窗口缩放：按当前宽度把每个分组网格重新分列
    for (const auto& g : groupGrids_)
        relayoutGroup(g.first, g.second);
}

void TreasurePanel::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    relayoutCards();
}

void TreasurePanel::openFeature(const QString& key)
{
    // 已打开则置顶复用
    if (QDialog* existing = openDialogs_.value(key)) {
        existing->raise();
        existing->activateWindow();
        return;
    }

    auto* dialog = new QDialog(this);
    dialog->setWindowTitle(QString()); // 不显示标题小标题
    dialog->setMinimumSize(980, 660);
    dialog->resize(1000, 680);
    // 内容偏高时弹窗不得被撑出屏幕，超出部分交由内部 QScrollArea 滚动
    if (const QScreen* scr = dialog->screen()) {
        const QRect avail = scr->availableGeometry();
        dialog->setMaximumHeight(avail.height() - 32);
        dialog->setMaximumWidth(avail.width() - 32);
    }
    dialog->setAttribute(Qt::WA_DeleteOnClose, false);
    dialog->setAutoFillBackground(true);
    {
        const bool light = ThemeConfig::load().isLight();
        const QColor cardColor = light ? QColor("#FFFFFF") : QColor("#171F29");
        QPalette p = dialog->palette();
        p.setColor(QPalette::Window, cardColor);
        dialog->setPalette(p);
    }
    auto* dlgLayout = new QVBoxLayout(dialog);
    dlgLayout->setContentsMargins(0, 0, 0, 0);
    dlgLayout->setSpacing(0);

    QWidget* body = createFeatureWidget(key, dialog);
    body->setAttribute(Qt::WA_StyledBackground, true);
    const bool lightBody = ThemeConfig::load().isLight();
    body->setStyleSheet(QStringLiteral("background-color: %1;")
        .arg(lightBody ? QStringLiteral("#FFFFFF") : QStringLiteral("#171F29")));

    auto* scroll = new QScrollArea(dialog);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setAttribute(Qt::WA_StyledBackground, true);
    scroll->setWidget(body);
    dlgLayout->addWidget(scroll, 1);

    openDialogs_[key] = dialog;
    connect(dialog, &QDialog::finished, this, [this, key] { openDialogs_.remove(key); });

    // 打开时注入目录并刷新状态
    if (auto* anti = qobject_cast<AntiRevokeWidget*>(body)) {
        anti->setCatalog(catalog_);
        connect(anti, &AntiRevokeWidget::requestRefreshPatch, this, [this] { refreshPatchInfo(true); });
        connect(anti, &AntiRevokeWidget::statusChanged, this, [this] { evaluateAll(); });
    }

    dialog->show();

    // 在侧边栏右侧的内容区内居中，弹窗自适应撑满内容区，不压住左侧菜单
    if (QWidget* mainWin = window()) {
        QWidget* contentHost = nullptr;
        for (QWidget* p = this; p; p = p->parentWidget()) {
            if (qobject_cast<QStackedWidget*>(p)) { contentHost = p; break; }
        }
        QRect contentRect = contentHost ? contentHost->rect() : mainWin->rect();
        if (contentHost) {
            contentRect.moveTopLeft(contentHost->mapToGlobal(contentRect.topLeft()));
        }

        const int margin = 20;
        const int dw = qMax(640, contentRect.width() - margin * 2);
        const int dh = qMax(520, contentRect.height() - margin * 2);
        dialog->resize(dw, dh);

        const QRect dlgRect = dialog->frameGeometry();
        int x = contentRect.x() + (contentRect.width() - dlgRect.width()) / 2;
        int y = contentRect.y() + (contentRect.height() - dlgRect.height()) / 2;
        x = qBound(contentRect.x(), x, contentRect.right() - dlgRect.width());
        y = qBound(contentRect.y(), y, contentRect.bottom() - dlgRect.height());
        dialog->move(x, y);
    }
}

QWidget* TreasurePanel::createFeatureWidget(const QString& key, QWidget* parent)
{
    if (key == QStringLiteral("antirevoke")) {
        return new AntiRevokeWidget(parent);
    }
    if (key == QStringLiteral("phonegen")) {
        return new PhoneGeneratorWidget(parent);
    }
    if (key == QStringLiteral("idgen")) {
        return new IdCardGeneratorWidget(parent);
    }
    if (key == QStringLiteral("hosts")) {
        return new HostsManagerWidget(parent);
    }
    if (key == QStringLiteral("netmanager")) {
        return new NetManagerWidget(parent);
    }
    if (key == QStringLiteral("firewall")) {
        return new FirewallWidget(parent);
    }
    if (key == QStringLiteral("maintenance")) {
        return new MaintenanceWidget(parent);
    }
    if (key == QStringLiteral("netinspect")) {
        return new ConnectionInspectorWidget(parent);
    }
    if (key == QStringLiteral("optimization")) {
        return new OptimizationWidget(parent);
    }
    if (key == QStringLiteral("filelock")) {
        return new FileLockerWidget(parent);
    }
    auto* placeholder = new QLabel(QStringLiteral("功能开发中：%1").arg(key), parent);
    placeholder->setAlignment(Qt::AlignCenter);
    return placeholder;
}

void TreasurePanel::refreshPatchInfo(bool forceNetwork)
{
    if (currentReply_) {
        if (!forceNetwork) return;
        pendingRestart_ = true;
        currentReply_->abort();
        return;
    }

    if (!forceNetwork) {
        QFile f(cacheFilePath());
        if (f.open(QIODevice::ReadOnly)) {
            QString err;
            const treasure::PatchCatalog c = treasure::parsePatchCatalog(f.readAll(), &err);
            if (!c.isEmpty()) {
                catalog_ = c;
                patchStatus_->setText(QStringLiteral("补丁信息已加载（数据日期 %1）").arg(c.patchVersion));
                for (QDialog* dlg : openDialogs_) {
                    if (auto* anti = dlg->findChild<AntiRevokeWidget*>()) anti->setCatalog(catalog_);
                }
                evaluateAll();
                return;
            }
        }
    }

    patchStatus_->setText(forceNetwork ? "正在获取最新补丁信息…" : "本地无缓存，正在获取补丁信息…");
    startFetch(0);
}

void TreasurePanel::startFetch(int mirrorIndex)
{
    if (!nam_) nam_ = new QNetworkAccessManager(this);
    mirrorIndex_ = mirrorIndex;
    QNetworkRequest req{QUrl(mirrorUrls().at(mirrorIndex_))};
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  "Mozilla/5.0 (Windows NT 10.0; Win64; x64) WeiYa");
    currentReply_ = nam_->get(req);
    connect(currentReply_, &QNetworkReply::finished, this, &TreasurePanel::onFetchFinished);
}

void TreasurePanel::onFetchFinished()
{
    auto* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    currentReply_ = nullptr;

    if (reply->error() == QNetworkReply::OperationCanceledError && pendingRestart_) {
        pendingRestart_ = false;
        reply->deleteLater();
        startFetch(0);
        return;
    }

    const QByteArray data = reply->readAll();
    const bool ok = reply->error() == QNetworkReply::NoError
        && data.contains("LatestVersion");
    reply->deleteLater();

    if (!ok) {
        if (mirrorIndex_ + 1 < mirrorUrls().size()) {
            patchStatus_->setText(QStringLiteral("镜像源 %1 失败，正在尝试下一个…").arg(mirrorIndex_ + 1));
            startFetch(mirrorIndex_ + 1);
            return;
        }
        patchStatus_->setText("获取补丁信息失败（网络不可用？），使用本地缓存。");
        QFile f(cacheFilePath());
        if (f.open(QIODevice::ReadOnly)) {
            QString err;
            const treasure::PatchCatalog c = treasure::parsePatchCatalog(f.readAll(), &err);
            if (!c.isEmpty()) {
                catalog_ = c;
                evaluateAll();
            }
        }
        return;
    }

    QFile f(cacheFilePath());
    if (f.open(QIODevice::WriteOnly)) f.write(data);

    QString err;
    const treasure::PatchCatalog c = treasure::parsePatchCatalog(data, &err);
    if (c.isEmpty()) {
        patchStatus_->setText("补丁信息内容异常：" + err);
        return;
    }
    catalog_ = c;
    patchStatus_->setText(QStringLiteral("补丁信息就绪（数据日期 %1，程序版本 %2）")
                              .arg(c.patchVersion, c.latestVersion));
    for (QDialog* dlg : openDialogs_) {
        if (auto* anti = dlg->findChild<AntiRevokeWidget*>()) anti->setCatalog(catalog_);
    }
    evaluateAll();
}

void TreasurePanel::evaluateAll()
{
    if (evaluating_ || catalog_.isEmpty()) return;
    evaluating_ = true;
    const treasure::PatchCatalog snapshot = catalog_;

    using Watcher = QFutureWatcher<EvalMap>;
    Watcher* watcher = new Watcher(this);
    connect(watcher, &Watcher::finished, this, [this, watcher] {
        evaluating_ = false;
        evals_ = watcher->result();
        watcher->deleteLater();
        onEvalFinished();
    });
    watcher->setFuture(QtConcurrent::run([snapshot]() -> EvalMap {
        EvalMap out;
        for (auto it = snapshot.apps.constBegin(); it != snapshot.apps.constEnd(); ++it) {
            const QString path = treasure::detectInstallPath(it.value());
            out[it.key()] = treasure::evaluateApp(it.value(), path, {});
        }
        return out;
    }));
}

void TreasurePanel::onEvalFinished()
{
    updateCardStatuses();

    // 测试钩子：WEIYA_OPEN_FEATURE=<功能 key> 时自动打开功能弹窗（截图/演示用）
    static bool openedOnce = false;
    const QString openKey = qEnvironmentVariable("WEIYA_OPEN_FEATURE");
    bool knownKey = false;
    for (const auto& c : cards_) if (c.first == openKey) { knownKey = true; break; }
    if (!openedOnce && knownKey) {
        openedOnce = true;
        openFeature(openKey);
    }
}

void TreasurePanel::updateCardStatuses()
{
    // 汇总所有应用状态到卡片角标（全部已安装 → 已安装；有可安装 → 可安装）
    bool anyPending = false;
    bool anyInstalled = false;
    bool anyMissing = false;
    for (auto it = evals_.constBegin(); it != evals_.constEnd(); ++it) {
        const treasure::AppEval& ev = it.value();
        if (!ev.pathDetected) { anyMissing = true; continue; }
        for (const treasure::FileEval& fe : ev.files) {
            using treasure::PatchStatus;
            if (fe.status == PatchStatus::NotInstalled) anyPending = true;
            else if (fe.status == PatchStatus::Installed) anyInstalled = true;
        }
    }

    QLabel* status = cardStatuses_.value(QStringLiteral("antirevoke"));
    if (!status) return;
    if (evals_.isEmpty()) {
        status->setText("补丁信息加载中…");
    } else if (anyPending) {
        status->setText("可安装");
        status->setStyleSheet("color: #0E9F6E; font-weight: 600; background: transparent;");
    } else if (anyInstalled) {
        status->setText("已安装");
        status->setStyleSheet("color: #1296DB; font-weight: 600; background: transparent;");
    } else if (anyMissing) {
        status->setText("未安装 QQ / 微信");
        status->setStyleSheet(ThemeConfig::load().isLight() ? "color: #5A6B7B; background: transparent;"
                                                           : "color: #93A5B6; background: transparent;");
    } else {
        status->setText("暂不支持当前版本");
        status->setStyleSheet(ThemeConfig::load().isLight() ? "color: #5A6B7B; background: transparent;"
                                                           : "color: #93A5B6; background: transparent;");
    }
}

} // namespace dc

#include "treasurepanel.moc"
