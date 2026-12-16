#include "hostsmanagerwidget.h"

#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QProcess>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QUrl>
#include <QVBoxLayout>

namespace dc {

HostsManagerWidget::HostsManagerWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();

    QString err;
    if (!treasure::loadSchemes(schemes_, &err)) {
        setStatus(QStringLiteral("读取方案配置失败：%1").arg(err), false);
    }
    if (schemes_.isEmpty()) {
        treasure::HostScheme s;
        s.id = treasure::generateSchemeId();
        s.name = QStringLiteral("我的方案");
        s.remote = false;
        s.enabled = true;
        // 将当前系统 hosts 作为参考条目载入
        const QString sys = treasure::readSystemHosts(nullptr);
        treasure::parseHostsText(sys, s.entries);
        schemes_.append(s);
    }
    reloadSchemeList();
}

void HostsManagerWidget::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 14);
    layout->setSpacing(12);

    auto* hint = new QLabel(
        "管理多套 hosts 方案：勾选启用的方案会合并写入系统 hosts；修改系统文件需要管理员权限。", this);
    hint->setObjectName("secondary");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    auto* mid = new QHBoxLayout;
    mid->setSpacing(14);

    // 左：方案列表
    auto* leftCol = new QVBoxLayout;
    leftCol->setSpacing(8);
    schemeList_ = new QListWidget(this);
    schemeList_->setMinimumWidth(230);
    leftCol->addWidget(schemeList_, 1);

    auto* schemeBtns = new QHBoxLayout;
    schemeBtns->setSpacing(8);
    auto* btnNewLocal = new QPushButton("新建本地", this);
    auto* btnNewRemote = new QPushButton("新建远程", this);
    auto* btnRename = new QPushButton("重命名", this);
    auto* btnDel = new QPushButton("删除方案", this);
    schemeBtns->addWidget(btnNewLocal);
    schemeBtns->addWidget(btnNewRemote);
    schemeBtns->addWidget(btnRename);
    schemeBtns->addWidget(btnDel);
    leftCol->addLayout(schemeBtns);

    auto* ioBtns = new QHBoxLayout;
    ioBtns->setSpacing(8);
    auto* btnImport = new QPushButton("导入方案", this);
    auto* btnExport = new QPushButton("导出方案", this);
    auto* btnBackup = new QPushButton("备份当前", this);
    ioBtns->addWidget(btnImport);
    ioBtns->addWidget(btnExport);
    ioBtns->addWidget(btnBackup);
    leftCol->addLayout(ioBtns);

    mid->addLayout(leftCol, 0);

    // 右：规则编辑
    auto* rightCol = new QVBoxLayout;
    rightCol->setSpacing(10);

    auto* nameRow = new QHBoxLayout;
    nameRow->setSpacing(8);
    auto* nameLabel = new QLabel("方案名称", this);
    nameLabel->setObjectName("secondary");
    nameEdit_ = new QLineEdit(this);
    nameRow->addWidget(nameLabel);
    nameRow->addWidget(nameEdit_, 1);
    rightCol->addLayout(nameRow);

    auto* urlRow = new QHBoxLayout;
    urlRow->setSpacing(8);
    auto* urlLabel = new QLabel("远程地址", this);
    urlLabel->setObjectName("secondary");
    urlEdit_ = new QLineEdit(this);
    urlEdit_->setPlaceholderText("https://example.com/hosts");
    btnRefreshRemote_ = new QPushButton("刷新远程", this);
    urlRow->addWidget(urlLabel);
    urlRow->addWidget(urlEdit_, 1);
    urlRow->addWidget(btnRefreshRemote_);
    rightCol->addLayout(urlRow);

    entryTable_ = new QTableWidget(this);
    entryTable_->setColumnCount(4);
    entryTable_->setHorizontalHeaderLabels({"启用", "IP 地址", "主机名 / 域名", "备注"});
    entryTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    entryTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    entryTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    entryTable_->verticalHeader()->setVisible(false);
    rightCol->addWidget(entryTable_, 1);

    auto* entryBtns = new QHBoxLayout;
    entryBtns->setSpacing(8);
    auto* btnAddEntry = new QPushButton("新增规则", this);
    auto* btnRemoveEntry = new QPushButton("删除选中", this);
    auto* btnClearEntries = new QPushButton("清空规则", this);
    entryBtns->addWidget(btnAddEntry);
    entryBtns->addWidget(btnRemoveEntry);
    entryBtns->addWidget(btnClearEntries);
    entryBtns->addStretch(1);
    rightCol->addLayout(entryBtns);

    preview_ = new QPlainTextEdit(this);
    preview_->setReadOnly(true);
    preview_->setMaximumHeight(150);
    preview_->setVisible(false);
    rightCol->addWidget(preview_);

    mid->addLayout(rightCol, 1);
    layout->addLayout(mid, 1);

    // 底部操作
    auto* bottomRow = new QHBoxLayout;
    bottomRow->setSpacing(10);
    statusLabel_ = new QLabel("就绪", this);
    statusLabel_->setObjectName("secondary");
    auto* btnPreview = new QPushButton("预览合并结果", this);
    auto* btnFlush = new QPushButton("刷新 DNS", this);
    auto* btnApply = new QPushButton("应用到系统 hosts", this);
    btnApply->setObjectName("primary");
    bottomRow->addWidget(statusLabel_, 1);
    bottomRow->addWidget(btnPreview);
    bottomRow->addWidget(btnFlush);
    bottomRow->addWidget(btnApply);
    layout->addLayout(bottomRow);

    // 信号连接
    connect(btnNewLocal, &QPushButton::clicked, this, &HostsManagerWidget::onNewLocal);
    connect(btnNewRemote, &QPushButton::clicked, this, &HostsManagerWidget::onNewRemote);
    connect(btnRename, &QPushButton::clicked, this, &HostsManagerWidget::onRenameScheme);
    connect(btnDel, &QPushButton::clicked, this, &HostsManagerWidget::onDeleteScheme);
    connect(btnImport, &QPushButton::clicked, this, &HostsManagerWidget::onImport);
    connect(btnExport, &QPushButton::clicked, this, &HostsManagerWidget::onExport);
    connect(btnBackup, &QPushButton::clicked, this, &HostsManagerWidget::onBackupNow);
    connect(schemeList_, &QListWidget::currentRowChanged, this, &HostsManagerWidget::onSelectScheme);
    connect(schemeList_, &QListWidget::itemChanged, this, &HostsManagerWidget::onSchemeItemChanged);
    connect(entryTable_, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem* item) { onTableCellChanged(item->row(), item->column()); });
    connect(btnAddEntry, &QPushButton::clicked, this, &HostsManagerWidget::onAddEntry);
    connect(btnRemoveEntry, &QPushButton::clicked, this, &HostsManagerWidget::onRemoveEntry);
    connect(btnClearEntries, &QPushButton::clicked, this, &HostsManagerWidget::onClearEntries);
    connect(btnRefreshRemote_, &QPushButton::clicked, this, &HostsManagerWidget::onRefreshRemote);
    connect(btnApply, &QPushButton::clicked, this, &HostsManagerWidget::onApply);
    connect(btnFlush, &QPushButton::clicked, this, &HostsManagerWidget::onFlushDns);
    connect(btnPreview, &QPushButton::clicked, this, &HostsManagerWidget::onPreviewToggle);

    connect(nameEdit_, &QLineEdit::textChanged, this, [this](const QString& t) {
        const int i = currentSchemeIndex();
        if (i < 0) return;
        schemes_[i].name = t;
        if (auto* it = schemeList_->item(i))
            it->setText(QString("%1  [%2]").arg(t, schemes_[i].remote ? QStringLiteral("远程") : QStringLiteral("本地")));
    });
    connect(urlEdit_, &QLineEdit::textChanged, this, [this](const QString& t) {
        const int i = currentSchemeIndex();
        if (i >= 0) schemes_[i].url = t;
    });
}

void HostsManagerWidget::reloadSchemeList()
{
    schemeList_->blockSignals(true);
    schemeList_->clear();
    for (const auto& s : schemes_) {
        auto* item = new QListWidgetItem();
        item->setText(QString("%1  [%2]").arg(s.name, s.remote ? QStringLiteral("远程") : QStringLiteral("本地")));
        item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        item->setCheckState(s.enabled ? Qt::Checked : Qt::Unchecked);
        schemeList_->addItem(item);
    }
    schemeList_->blockSignals(false);
    if (schemeList_->count() > 0) schemeList_->setCurrentRow(0);
    reloadEntryTable();
}

void HostsManagerWidget::reloadEntryTable()
{
    const int idx = currentSchemeIndex();
    entryTable_->blockSignals(true);
    entryTable_->setRowCount(0);
    if (idx < 0) {
        entryTable_->blockSignals(false);
        return;
    }
    const auto& s = schemes_[idx];

    nameEdit_->blockSignals(true);
    nameEdit_->setText(s.name);
    nameEdit_->blockSignals(false);
    urlEdit_->blockSignals(true);
    urlEdit_->setText(s.url);
    urlEdit_->blockSignals(false);
    btnRefreshRemote_->setEnabled(s.remote);
    urlEdit_->setEnabled(s.remote);

    for (const auto& e : s.entries) {
        const int r = entryTable_->rowCount();
        entryTable_->insertRow(r);
        auto* chk = new QTableWidgetItem();
        chk->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        chk->setCheckState(e.enabled ? Qt::Checked : Qt::Unchecked);
        entryTable_->setItem(r, 0, chk);
        entryTable_->setItem(r, 1, new QTableWidgetItem(e.ip));
        entryTable_->setItem(r, 2, new QTableWidgetItem(e.host));
        entryTable_->setItem(r, 3, new QTableWidgetItem(e.comment));
    }
    entryTable_->blockSignals(false);
}

int HostsManagerWidget::currentSchemeIndex() const
{
    return schemeList_ ? schemeList_->currentRow() : -1;
}

void HostsManagerWidget::onSelectScheme(int row)
{
    Q_UNUSED(row);
    reloadEntryTable();
}

void HostsManagerWidget::onSchemeItemChanged(QListWidgetItem* item)
{
    const int i = schemeList_->row(item);
    if (i < 0) return;
    schemes_[i].enabled = item->checkState() == Qt::Checked;
}

void HostsManagerWidget::onTableCellChanged(int row, int col)
{
    const int idx = currentSchemeIndex();
    if (idx < 0 || row < 0 || row >= schemes_[idx].entries.size()) return;
    auto& e = schemes_[idx].entries[row];
    if (col == 0) {
        e.enabled = entryTable_->item(row, 0)->checkState() == Qt::Checked;
    } else if (col == 1) {
        e.ip = entryTable_->item(row, 1)->text().trimmed();
    } else if (col == 2) {
        e.host = entryTable_->item(row, 2)->text().trimmed();
    } else if (col == 3) {
        e.comment = entryTable_->item(row, 3)->text().trimmed();
    }
}

void HostsManagerWidget::onNewLocal()
{
    treasure::HostScheme s;
    s.id = treasure::generateSchemeId();
    s.name = QStringLiteral("新本地方案 %1").arg(schemes_.size() + 1);
    s.remote = false;
    s.enabled = false;
    schemes_.append(s);
    reloadSchemeList();
    schemeList_->setCurrentRow(schemes_.size() - 1);
}

void HostsManagerWidget::onNewRemote()
{
    treasure::HostScheme s;
    s.id = treasure::generateSchemeId();
    s.name = QStringLiteral("新远程方案 %1").arg(schemes_.size() + 1);
    s.remote = true;
    s.enabled = false;
    schemes_.append(s);
    reloadSchemeList();
    schemeList_->setCurrentRow(schemes_.size() - 1);
}

void HostsManagerWidget::onRenameScheme()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    const QString name = QInputDialog::getText(
        this, "重命名方案", "方案名称：", QLineEdit::Normal, schemes_[i].name);
    if (name.trimmed().isEmpty()) return;
    schemes_[i].name = name.trimmed();
    reloadSchemeList();
    schemeList_->setCurrentRow(i);
}

void HostsManagerWidget::onDeleteScheme()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    const auto r = QMessageBox::question(
        this, "删除方案", QStringLiteral("确定删除方案「%1」？").arg(schemes_[i].name));
    if (r != QMessageBox::Yes) return;
    schemes_.removeAt(i);
    reloadSchemeList();
}

void HostsManagerWidget::onAddEntry()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    treasure::HostEntry e;
    e.enabled = true;
    schemes_[i].entries.append(e);
    reloadEntryTable();
    entryTable_->setCurrentCell(entryTable_->rowCount() - 1, 1);
}

void HostsManagerWidget::onRemoveEntry()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    const int row = entryTable_->currentRow();
    if (row < 0) return;
    schemes_[i].entries.removeAt(row);
    reloadEntryTable();
}

void HostsManagerWidget::onClearEntries()
{
    const int i = currentSchemeIndex();
    if (i < 0 || schemes_[i].entries.isEmpty()) return;
    const auto r = QMessageBox::question(this, "清空规则", "确定清空当前方案的全部规则？");
    if (r != QMessageBox::Yes) return;
    schemes_[i].entries.clear();
    reloadEntryTable();
}

void HostsManagerWidget::ensureNetwork()
{
    if (!nam_) nam_ = new QNetworkAccessManager(this);
}

void HostsManagerWidget::onRefreshRemote()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    auto& s = schemes_[i];
    ensureNetwork();
    if (remoteReply_) {
        remoteReply_->abort();
        remoteReply_->deleteLater();
        remoteReply_ = nullptr;
    }
    const QUrl url(s.url);
    if (s.url.isEmpty() || !url.isValid()) {
        setStatus("远程地址无效", false);
        return;
    }
    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) WeiYa");
    remoteReply_ = nam_->get(req);
    setStatus("正在拉取远程方案…");

    connect(remoteReply_, &QNetworkReply::finished, this, [this]() {
        auto* reply = remoteReply_;
        remoteReply_ = nullptr;
        if (!reply) return;
        const QByteArray data = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError;
        const QString errStr = reply->errorString();
        reply->deleteLater();

        const int i = currentSchemeIndex();
        if (!ok || i < 0) {
            setStatus("远程拉取失败：" + errStr, false);
            return;
        }
        QList<treasure::HostEntry> entries;
        treasure::parseHostsText(QString::fromUtf8(data), entries);
        schemes_[i].entries = entries;
        reloadEntryTable();
        setStatus(QStringLiteral("已更新 %1 条规则").arg(entries.size()));
    });
}

void HostsManagerWidget::onApply()
{
    int bad = 0;
    for (const auto& s : schemes_) {
        for (const auto& e : s.entries) {
            if (e.ip.isEmpty() && e.host.isEmpty() && e.comment.isEmpty()) continue;
            if (!e.ip.isEmpty() && !treasure::isValidIp(e.ip)) ++bad;
            if (!e.host.isEmpty() && !treasure::isValidHost(e.host)) ++bad;
        }
    }
    if (bad > 0) {
        const auto r = QMessageBox::warning(
            this, "规则校验",
            QStringLiteral("有 %1 条规则的 IP 或主机名格式不合法，仍要继续应用吗？").arg(bad),
            QMessageBox::Yes | QMessageBox::No);
        if (r != QMessageBox::Yes) return;
    }

    QString err;
    if (!treasure::saveSchemes(schemes_, &err)) {
        QMessageBox::warning(this, "保存失败", "方案保存失败：" + err);
        return;
    }
    const QString content = treasure::renderCombined(schemes_);
    if (!treasure::writeSystemHosts(content, &err)) {
        QMessageBox::warning(this, "应用失败",
            "写入系统 hosts 失败：" + err + "\n请尝试以管理员身份运行 WeiYa。");
        setStatus("写入失败：" + err, false);
        return;
    }
    setStatus("已写入系统 hosts（已自动备份原文件）");
    QMessageBox::information(this, "应用成功",
        "已将启用方案合并写入系统 hosts。\n如需刷新解析缓存，可点击「刷新 DNS」。");
}

void HostsManagerWidget::onFlushDns()
{
#ifdef _WIN32
    QProcess::execute("ipconfig", QStringList() << "/flushdns");
    setStatus("已刷新 DNS 缓存");
#else
    setStatus("当前系统请手动刷新 DNS 缓存", false);
#endif
}

void HostsManagerWidget::onBackupNow()
{
    QString err;
    const QString path = treasure::backupSystemHosts(&err);
    if (path.isEmpty()) {
        QMessageBox::warning(this, "备份失败", err);
        setStatus("备份失败", false);
        return;
    }
    QMessageBox::information(this, "备份成功",
        QStringLiteral("当前系统 hosts 已备份到：\n%1").arg(path));
    setStatus("已备份当前 hosts");
}

void HostsManagerWidget::onExport()
{
    const QString path = QFileDialog::getSaveFileName(
        this, "导出方案", "hosts-schemes.json", "JSON 文件 (*.json)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, "导出失败", f.errorString());
        return;
    }
    f.write(treasure::schemesToJson(schemes_).toUtf8());
    f.close();
    QMessageBox::information(this, "导出完成",
        QStringLiteral("已导出 %1 套方案到：\n%2").arg(schemes_.size()).arg(path));
}

void HostsManagerWidget::onImport()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "导入方案", QString(), "JSON 文件 (*.json)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, "导入失败", f.errorString());
        return;
    }
    QString err;
    QList<treasure::HostScheme> incoming;
    if (!treasure::schemesFromJson(QString::fromUtf8(f.readAll()), incoming, &err)) {
        QMessageBox::warning(this, "导入失败", err);
        return;
    }
    f.close();

    QSet<QString> ids;
    for (const auto& s : schemes_) ids.insert(s.id);
    for (auto& s : incoming) {
        if (ids.contains(s.id)) s.id = treasure::generateSchemeId();
        schemes_.append(s);
    }
    reloadSchemeList();
    setStatus(QStringLiteral("已导入 %1 套方案").arg(incoming.size()));
}

void HostsManagerWidget::onPreviewToggle()
{
    preview_->setVisible(!preview_->isVisible());
    if (preview_->isVisible())
        preview_->setPlainText(treasure::renderCombined(schemes_));
}

void HostsManagerWidget::setStatus(const QString& text, bool ok)
{
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(ok
        ? "color:#6B7D90; background:transparent;"
        : "color:#D9534F; background:transparent;");
}

} // namespace dc
