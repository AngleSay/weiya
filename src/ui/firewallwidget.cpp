#include "firewallwidget.h"
#include "treasure/firewall.h"
#include "theme.h"
#include "apptheme.h"

#include <QtConcurrent>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QProcess>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QAbstractItemView>
#include <QVBoxLayout>

namespace dc {

FirewallWidget::FirewallWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();
    refresh();
}

void FirewallWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* intro = new QLabel(
        "查看并管理本机防火墙、远程桌面被连接状态与入站端口放行规则；写回操作需要管理员权限。", this);
    intro->setObjectName("secondary");
    intro->setWordWrap(true);
    root->addWidget(intro);

    hintLabel_ = new QLabel(QStringLiteral("正在读取系统状态…"), this);
    hintLabel_->setObjectName("secondary");
    root->addWidget(hintLabel_);

    // ---- 防火墙配置文件 ----
    auto* fwCard = new QFrame(this);
    fwCard->setObjectName("card");
    auto* fwCol = new QVBoxLayout(fwCard);
    fwCol->setContentsMargins(16, 14, 16, 14);
    fwCol->setSpacing(10);
    auto* fwTitle = new QLabel(QStringLiteral("防火墙配置文件"), fwCard);
    fwTitle->setObjectName("heroSummary");
    fwCol->addWidget(fwTitle);

    fwDomain_  = new QCheckBox(QStringLiteral("域网络"), fwCard);
    fwPrivate_ = new QCheckBox(QStringLiteral("专用网络"), fwCard);
    fwPublic_  = new QCheckBox(QStringLiteral("公用网络"), fwCard);
    for (QCheckBox* box : { fwDomain_, fwPrivate_, fwPublic_ }) fwCol->addWidget(box);
    connect(fwDomain_,  &QCheckBox::toggled, this, [this](bool on){ if(!refreshing_) applyFirewallToggle("Domain",  on); });
    connect(fwPrivate_, &QCheckBox::toggled, this, [this](bool on){ if(!refreshing_) applyFirewallToggle("Private", on); });
    connect(fwPublic_,  &QCheckBox::toggled, this, [this](bool on){ if(!refreshing_) applyFirewallToggle("Public", on); });
    root->addWidget(fwCard);

    // ---- 远程桌面 ----
    auto* rdpCard = new QFrame(this);
    rdpCard->setObjectName("card");
    auto* rdpCol = new QVBoxLayout(rdpCard);
    rdpCol->setContentsMargins(16, 14, 16, 14);
    rdpCol->setSpacing(10);
    auto* rdpTitle = new QLabel(QStringLiteral("远程桌面（RDP）"), rdpCard);
    rdpTitle->setObjectName("heroSummary");
    rdpCol->addWidget(rdpTitle);

    auto* rdpRow = new QHBoxLayout;
    rdpRow->setSpacing(12);
    rdpToggle_ = new QCheckBox(QStringLiteral("允许本机被远程连接"), rdpCard);
    rdpPortLabel_ = new QLabel(QStringLiteral("RDP 端口：-"), rdpCard);
    rdpPortLabel_->setObjectName("secondary");
    rdpRow->addWidget(rdpToggle_);
    rdpRow->addStretch(1);
    rdpRow->addWidget(rdpPortLabel_);
    rdpCol->addLayout(rdpRow);
    auto* rdpNote = new QLabel(
        "开启后，其他电脑可通过远程桌面连接本机；关闭可防止被远程控制。变更后需管理员确认。", rdpCard);
    rdpNote->setObjectName("secondary");
    rdpNote->setWordWrap(true);
    rdpCol->addWidget(rdpNote);

    auto* mstscRow = new QHBoxLayout;
    mstscRow->addStretch(1);
    btnMstsc_ = new QPushButton(QStringLiteral("打开远程桌面连接（连接其他电脑）"), rdpCard);
    mstscRow->addWidget(btnMstsc_);
    rdpCol->addLayout(mstscRow);
    connect(btnMstsc_, &QPushButton::clicked, this, &FirewallWidget::openMstsc);
    connect(rdpToggle_, &QCheckBox::toggled, this, [this](bool on){ if(!refreshing_) applyRemoteToggle(on); });
    root->addWidget(rdpCard);

    // ---- 入站端口规则 ----
    auto* ruleCard = new QFrame(this);
    ruleCard->setObjectName("card");
    auto* ruleCol = new QVBoxLayout(ruleCard);
    ruleCol->setContentsMargins(16, 14, 16, 14);
    ruleCol->setSpacing(10);
    auto* ruleTitle = new QLabel(QStringLiteral("入站端口放行规则"), ruleCard);
    ruleTitle->setObjectName("heroSummary");
    ruleCol->addWidget(ruleTitle);

    rulesTable_ = new QTableWidget(ruleCard);
    rulesTable_->setColumnCount(4);
    rulesTable_->setMaximumHeight(180);
    rulesTable_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    rulesTable_->setHorizontalHeaderLabels({
        QStringLiteral("规则"), QStringLiteral("协议"), QStringLiteral("端口"), QStringLiteral("启用") });
    rulesTable_->verticalHeader()->hide();
    rulesTable_->setSelectionMode(QAbstractItemView::NoSelection);
    rulesTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    rulesTable_->horizontalHeader()->setStretchLastSection(false);
    rulesTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    rulesTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    rulesTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    rulesTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    ruleCol->addWidget(rulesTable_);

    auto* addRow = new QHBoxLayout;
    addRow->setSpacing(8);
    ruleName_ = new QLineEdit(ruleCard);
    ruleName_->setPlaceholderText(QStringLiteral("规则名称，如 MySQL 放行"));
    ruleProto_ = new QComboBox(ruleCard);
    ruleProto_->addItems({ QStringLiteral("TCP"), QStringLiteral("UDP") });
    rulePorts_ = new QLineEdit(ruleCard);
    rulePorts_->setPlaceholderText(QStringLiteral("端口，如 3306 或 1000-2000"));
    btnAdd_ = new QPushButton(QStringLiteral("添加放行"), ruleCard);
    btnAdd_->setObjectName("primary");
    btnAdd_->setMinimumWidth(120);
    btnAdd_->setFixedHeight(34);
    {
        const ThemeConfig fwCfg = ThemeConfig::load();
        btnAdd_->setStyleSheet(QStringLiteral(
            "QPushButton{background-color:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 %1,stop:1 %2);"
            "border:1px solid rgba(255,255,255,0.22);border-radius:8px;padding:9px 22px;"
            "color:#FFFFFF;font-weight:600;font-size:13px;}"
            "QPushButton:hover{background-color:%1;}"
            "QPushButton:pressed{background-color:%2;}")
            .arg(fwCfg.primary(), fwCfg.dark()));
    }
    addRow->addWidget(ruleName_, 1);
    addRow->addWidget(ruleProto_);
    addRow->addWidget(rulePorts_, 1);
    addRow->addWidget(btnAdd_);
    ruleCol->addLayout(addRow);
    connect(btnAdd_, &QPushButton::clicked, this, &FirewallWidget::addRule);
    root->addWidget(ruleCard);

    auto* bottomRow = new QHBoxLayout;
    bottomRow->addStretch(1);
    btnRefresh_ = new QPushButton(QStringLiteral("刷新"), this);
    connect(btnRefresh_, &QPushButton::clicked, this, &FirewallWidget::refresh);
    bottomRow->addWidget(btnRefresh_);
    root->addLayout(bottomRow);
}

void FirewallWidget::refresh()
{
    if (busy_) return;
    busy_ = true;
    hintLabel_->setText(QStringLiteral("正在读取系统状态…"));

    auto* snap = new FwSnapshot();
    concurrentFuture_ = QtConcurrent::run([this, snap]() {
        auto pr = treasure::readFirewallProfiles(snap->profiles);
        snap->prOk = pr.ok; snap->prMsg = pr.message;
        auto rr = treasure::readPortRules(snap->rules);
        snap->rrOk = rr.ok; snap->rrMsg = rr.message;
        auto rd = treasure::readRemoteAccess(snap->rdp);
        snap->rdOk = rd.ok; snap->rdMsg = rd.message;
        QMetaObject::invokeMethod(this, [this, snap]() {
            applySnapshot(*snap);
            delete snap;
            busy_ = false;
        }, Qt::QueuedConnection);
    });
}

void FirewallWidget::applySnapshot(const FwSnapshot& snap)
{
    refreshing_ = true;

    // 回填防火墙开关
    for (const auto& p : snap.profiles) {
        QCheckBox* box = nullptr;
        if (p.profile == "Domain")  box = fwDomain_;
        else if (p.profile == "Private") box = fwPrivate_;
        else if (p.profile == "Public") box = fwPublic_;
        if (box) box->setChecked(p.enabled);
    }

    // 回填远程桌面
    rdpToggle_->setChecked(snap.rdp.allowRdp);
    rdpPortLabel_->setText(QStringLiteral("RDP 端口：%1").arg(snap.rdp.rdpPort));

    // 回填规则表
    rulesTable_->setRowCount(0);
    for (const auto& rule : snap.rules) {
        const int row = rulesTable_->rowCount();
        rulesTable_->insertRow(row);
        rulesTable_->setItem(row, 0, new QTableWidgetItem(rule.name));
        rulesTable_->setItem(row, 1, new QTableWidgetItem(rule.protocol));
        rulesTable_->setItem(row, 2, new QTableWidgetItem(rule.ports));
        auto* chk = new QCheckBox;
        chk->setChecked(rule.enabled);
        chk->setLayoutDirection(Qt::LeftToRight);
        rulesTable_->setCellWidget(row, 3, chk);
        connect(chk, &QCheckBox::toggled, this, [this, name = rule.name](bool on) {
            if (!refreshing_) applyRuleToggle(name, on);
        });
    }

    refreshing_ = false;

    if (!snap.prOk || !snap.rrOk || !snap.rdOk) {
        const QString msg = !snap.prOk ? snap.prMsg : (!snap.rrOk ? snap.rrMsg : snap.rdMsg);
        hintLabel_->setText(QStringLiteral("部分状态读取失败：%1").arg(msg));
    } else {
        hintLabel_->setText(QStringLiteral("已加载 %1 条入站规则").arg(snap.rules.size()));
    }
    hintLabel_->setObjectName("secondary");
}

void FirewallWidget::applyFirewallToggle(const QString& profile, bool enabled)
{
    auto res = treasure::setFirewallProfile(profile, enabled);
    if (res.needAdmin) res = treasure::setFirewallProfileElevated(profile, enabled);
    reportWrite(QStringLiteral("防火墙配置"), res);
}

void FirewallWidget::applyRemoteToggle(bool enabled)
{
    auto res = treasure::setRemoteAccess(enabled);
    if (res.needAdmin) res = treasure::setRemoteAccessElevated(enabled);
    reportWrite(QStringLiteral("远程桌面"), res);
}

void FirewallWidget::applyRuleToggle(const QString& ruleName, bool enabled)
{
    auto res = treasure::setRuleEnabled(ruleName, enabled);
    if (res.needAdmin) res = treasure::setRuleEnabledElevated(ruleName, enabled);
    reportWrite(QStringLiteral("规则启停"), res);
}

void FirewallWidget::addRule()
{
    const QString name = ruleName_->text().trimmed();
    const QString ports = rulePorts_->text().trimmed();
    const QString proto = ruleProto_->currentText();
    if (name.isEmpty() || ports.isEmpty()) {
        auto* m = dc::makeMessageBox("warning", this, QStringLiteral("信息不完整"),
            QStringLiteral("请先填写规则名称与端口，再添加放行规则。"), QMessageBox::Ok, QMessageBox::Ok);
        m->exec();
        delete m;
        return;
    }

    auto res = treasure::addPortRule(name, proto, ports);
    if (res.needAdmin) res = treasure::addPortRuleElevated(name, proto, ports);
    reportWrite(QStringLiteral("添加放行规则"), res);
    if (res.ok) refresh();
}

void FirewallWidget::reportWrite(const QString& title, const treasure::ApplyResult& res)
{
    showMessage(res.message, res.ok);
    auto* m = dc::makeMessageBox(res.ok ? "information" : "warning", this, title,
        res.message, QMessageBox::Ok, QMessageBox::Ok);
    m->exec();
    delete m;
}

void FirewallWidget::openMstsc()
{
#ifdef _WIN32
    QProcess::startDetached(QStringLiteral("mstsc.exe"));
    showMessage(QStringLiteral("已打开远程桌面连接"), true);
#else
    showMessage(QStringLiteral("当前平台不支持"), false);
#endif
}

void FirewallWidget::showMessage(const QString& text, bool ok)
{
    hintLabel_->setText(text);
    hintLabel_->setObjectName("secondary");
    hintLabel_->setProperty("role", ok ? "ok" : "bad");
    hintLabel_->style()->unpolish(hintLabel_);
    hintLabel_->style()->polish(hintLabel_);
}

} // namespace dc
