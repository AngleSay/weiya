#include "treasurepanel.h"

#include "antirevokewidget.h"
#include "phonegeneratorwidget.h"
#include "idcardgeneratorwidget.h"
#include "hostsmanagerwidget.h"
#include "apptheme.h"
#include "theme.h"

#include <QDialog>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QResizeEvent>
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

// 可点击的功能卡片
class FeatureCardFrame : public QFrame {
    Q_OBJECT
public:
    explicit FeatureCardFrame(QWidget* parent = nullptr) : QFrame(parent)
    {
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
    void enterEvent(QEnterEvent* e) override
    {
        setStyleSheet("QFrame#featureCard { background: #FFFFFF; border: 1px solid #B9DCF5;"
                      " border-radius: 16px; }");
        QFrame::enterEvent(e);
    }
    void leaveEvent(QEvent* e) override
    {
        setStyleSheet("QFrame#featureCard { background: #FFFFFF; border: 1px solid #E2ECF4;"
                      " border-radius: 16px; }");
        QFrame::leaveEvent(e);
    }
};

// 无边框功能弹窗：去掉系统标题栏，由顶部手柄条拖动移动，保留关闭按钮
class FeatureDialog : public QDialog {
    Q_OBJECT
public:
    explicit FeatureDialog(QWidget* parent = nullptr) : QDialog(parent)
    {
        setWindowFlags(Qt::FramelessWindowHint);
    }
    void setDragHandle(QWidget* h) { handle_ = h; }
protected:
    void mousePressEvent(QMouseEvent* e) override
    {
        if (e->button() == Qt::LeftButton) {
            // 点在按钮上不参与拖动
            if (QWidget* w = childAt(e->position().toPoint())) {
                if (qobject_cast<QPushButton*>(w)) { QDialog::mousePressEvent(e); return; }
            }
            if (handle_ && handle_->geometry().contains(e->position().toPoint())) {
                dragActive_ = true;
                dragPos_ = e->globalPosition().toPoint() - frameGeometry().topLeft();
                e->accept();
                return;
            }
        }
        QDialog::mousePressEvent(e);
    }
    void mouseMoveEvent(QMouseEvent* e) override
    {
        if (dragActive_ && (e->buttons() & Qt::LeftButton)) {
            move(e->globalPosition().toPoint() - dragPos_);
            e->accept();
            return;
        }
        QDialog::mouseMoveEvent(e);
    }
    void mouseReleaseEvent(QMouseEvent* e) override
    {
        dragActive_ = false;
        QDialog::mouseReleaseEvent(e);
    }
private:
    QWidget* handle_ = nullptr;
    bool dragActive_ = false;
    QPoint dragPos_;
};

} // namespace

TreasurePanel::TreasurePanel(QWidget* parent) : QWidget(parent)
{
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

    // 补丁信息状态（细条）
    auto* infoRow = new QHBoxLayout;
    infoRow->setSpacing(8);
    patchStatus_ = new QLabel("正在加载补丁信息…", this);
    patchStatus_->setObjectName("secondary");
    auto* btnRefresh = new QPushButton("刷新补丁信息", this);
    btnRefresh->setFixedHeight(30);
    connect(btnRefresh, &QPushButton::clicked, this, [this] { refreshPatchInfo(true); });
    infoRow->addWidget(patchStatus_, 1);
    infoRow->addWidget(btnRefresh, 0, Qt::AlignVCenter);
    layout->addLayout(infoRow);

    // 功能卡片墙
    gridHost_ = new QWidget(this);
    grid_ = new QGridLayout(gridHost_);
    grid_->setSpacing(14);
    grid_->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(gridHost_, 1);

    // 功能登记：新增功能在此追加卡片
    const QList<FeatureCard> features = {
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
    };
    for (const FeatureCard& f : features) {
        QWidget* card = buildFeatureCard(f);
        cards_.append({f.key, card});
        // 非补丁类功能不参与安装状态评估，角标置为静态「可用」
        if (f.key != QStringLiteral("antirevoke")) {
            if (QLabel* st = cardStatuses_.value(f.key)) st->setText(QStringLiteral("可用"));
        }
    }
    relayoutCards();
}

QWidget* TreasurePanel::buildFeatureCard(const FeatureCard& feature)
{
    auto* card = new FeatureCardFrame(gridHost_);
    card->setFixedWidth(340);
    card->setStyleSheet("QFrame#featureCard { background: #FFFFFF; border: 1px solid #E2ECF4;"
                        " border-radius: 16px; }");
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
    nameCol->setSpacing(2);
    auto* name = new QLabel(feature.title, card);
    name->setStyleSheet("background: transparent; color: #1C2E3F; font-size: 16px; font-weight: 700;");
    auto* desc = new QLabel(feature.desc, card);
    desc->setStyleSheet("background: transparent; color: #6B7D90; font-size: 12px;");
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

void TreasurePanel::relayoutCards()
{
    // 视口宽度决定列数（卡片 340px，列不拉伸，多余空间留给尾部弹性列）
    const int width = gridHost_->width() > 0 ? gridHost_->width() : this->width();
    const int cols = qMax(1, (width + 14) / 354);
    while (QLayoutItem* item = grid_->takeAt(0)) delete item;
    grid_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    grid_->setColumnStretch(cols, 1);
    const int rows = (cards_.size() + cols - 1) / cols;
    grid_->setRowStretch(rows, 1);   // 尾部弹性行：卡片置顶不拉伸
    for (int i = 0; i < cards_.size(); ++i) {
        grid_->addWidget(cards_[i].second, i / cols, i % cols);
    }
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

    const QString title = key == QStringLiteral("antirevoke") ? QStringLiteral("消息防撤回")
                        : key == QStringLiteral("phonegen")  ? QStringLiteral("手机号生成器")
                        : key == QStringLiteral("idgen")     ? QStringLiteral("身份证生成器")
                        : key == QStringLiteral("hosts")     ? QStringLiteral("Hosts 管理")
                        : key;
    auto* dialog = new FeatureDialog(this);
    dialog->setWindowTitle(title);
    dialog->setMinimumSize(980, 660);
    dialog->resize(1000, 680);
    dialog->setAttribute(Qt::WA_DeleteOnClose, false);
    auto* dlgLayout = new QVBoxLayout(dialog);
    dlgLayout->setContentsMargins(0, 0, 0, 0);
    dlgLayout->setSpacing(0);

    // 弹窗头部：仅保留关闭按钮，不再显示标题小标题；整条作为拖动手柄
    auto* head = new QFrame(dialog);
    head->setStyleSheet("background: #FFFFFF; border-bottom: 1px solid #E6EFF6;");
    head->setFixedHeight(40);
    auto* headLayout = new QHBoxLayout(head);
    headLayout->setContentsMargins(12, 0, 12, 0);
    auto* btnClose = new QPushButton("✕", head);
    btnClose->setObjectName("titleBtn");
    btnClose->setFixedSize(36, 30);
    btnClose->setCursor(Qt::PointingHandCursor);
    connect(btnClose, &QPushButton::clicked, dialog, &QDialog::close);
    headLayout->addStretch(1);
    headLayout->addWidget(btnClose);
    dialog->setDragHandle(head);
    dlgLayout->addWidget(head);

    QWidget* body = createFeatureWidget(key, dialog);
    dlgLayout->addWidget(body, 1);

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
        status->setStyleSheet("color: #8496A9; background: transparent;");
    } else {
        status->setText("暂不支持当前版本");
        status->setStyleSheet("color: #8496A9; background: transparent;");
    }
}

} // namespace dc

#include "treasurepanel.moc"
