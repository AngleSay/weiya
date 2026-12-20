#include "hostsmanagerwidget.h"
#include "apptheme.h"

#include <QCheckBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QAbstractItemView>
#include <QDropEvent>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QTreeWidgetItemIterator>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSet>
#include <QShortcut>
#include <QSpinBox>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

namespace dc {

// 方案分组树：内部拖拽放下后回发 dropped，交由组件同步分组归属
class SchemeTreeWidget : public QTreeWidget {
    Q_OBJECT
public:
    explicit SchemeTreeWidget(QWidget* parent = nullptr) : QTreeWidget(parent) {}
signals:
    void dropped();
protected:
    void dropEvent(QDropEvent* event) override {
        QTreeWidget::dropEvent(event);
        emit dropped();
    }
};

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

    refreshTimer_ = new QTimer(this);
    refreshTimer_->setInterval(60000); // 每分钟检查一次到期远程方案
    connect(refreshTimer_, &QTimer::timeout, this, &HostsManagerWidget::onTimerTick);
    refreshTimer_->start();

    reloadSchemeList();

    // 启动后延迟检查一次，拉取到期（含从未拉取过）的远程方案
    QTimer::singleShot(1500, this, [this] { onTimerTick(); });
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
    schemeList_ = new SchemeTreeWidget(this);
    schemeList_->setMinimumWidth(240);
    schemeList_->setColumnCount(1);
    schemeList_->setHeaderHidden(true);
    schemeList_->setRootIsDecorated(true);
    schemeList_->setDragEnabled(true);
    schemeList_->setAcceptDrops(true);
    schemeList_->setDropIndicatorShown(true);
    schemeList_->setDragDropMode(QAbstractItemView::InternalMove);
    schemeList_->setSelectionMode(QAbstractItemView::SingleSelection);
    schemeList_->setStyleSheet(
        "QTreeWidget { background-color: #141B23; border: none; border-radius: 12px; color: #F2F6FA; }"
        "QTreeWidget::item { padding: 6px 8px; border-radius: 8px; outline: none; }"
        "QTreeWidget::item:focus { outline: none; }"
        "QTreeWidget::item:selected { background: rgba(255,255,255,0.14); outline: none; }");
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

    auto* groupRow = new QHBoxLayout;
    groupRow->setSpacing(8);
    auto* groupLabel = new QLabel("分组", this);
    groupLabel->setObjectName("secondary");
    groupEdit_ = new QLineEdit(this);
    groupEdit_->setPlaceholderText("可留空，归入「未分组」");
    groupRow->addWidget(groupLabel);
    groupRow->addWidget(groupEdit_, 1);
    rightCol->addLayout(groupRow);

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

    remoteInfoLabel_ = new QLabel(this);
    remoteInfoLabel_->setObjectName("secondary");
    remoteInfoLabel_->setVisible(false);
    rightCol->addWidget(remoteInfoLabel_);

    auto* autoRow = new QHBoxLayout;
    autoRow->setSpacing(8);
    autoRefreshCheck_ = new QCheckBox("定时自动刷新", this);
    refreshSpin_ = new QSpinBox(this);
    refreshSpin_->setRange(1, 1440);
    refreshSpin_->setValue(30);
    refreshSpin_->setSuffix(" 分钟");
    refreshSpin_->setFixedWidth(120);
    autoRow->addWidget(autoRefreshCheck_);
    autoRow->addWidget(refreshSpin_);
    autoRow->addStretch(1);
    rightCol->addLayout(autoRow);

    entryTable_ = new QTableWidget(this);
    entryTable_->setColumnCount(4);
    entryTable_->setHorizontalHeaderLabels({"启用", "IP 地址", "主机名 / 域名", "备注"});
    entryTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    entryTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    entryTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    entryTable_->setSelectionMode(QAbstractItemView::SingleSelection);
    entryTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    entryTable_->verticalHeader()->setVisible(false);
    entryTable_->setStyleSheet(
        "QTableWidget { background-color: #141B23; border: none; border-radius: 12px; color: #F2F6FA; gridline-color: rgba(255,255,255,0.05); }"
        "QTableWidget::item { padding: 8px 12px; }"
        "QTableWidget::item:selected { background: rgba(255,255,255,0.14); }");
    rightCol->addWidget(entryTable_, 1);

    auto* entryBtns = new QHBoxLayout;
    entryBtns->setSpacing(8);
    auto* btnAddEntry = new QPushButton("新增规则", this);
    auto* btnRemoveEntry = new QPushButton("删除选中", this);
    auto* btnClearEntries = new QPushButton("清空规则", this);
    auto* btnToggleComment = new QPushButton("切换注释", this);
    entryBtns->addWidget(btnAddEntry);
    entryBtns->addWidget(btnRemoveEntry);
    entryBtns->addWidget(btnClearEntries);
    entryBtns->addWidget(btnToggleComment);
    entryBtns->addStretch(1);
    rightCol->addLayout(entryBtns);

    preview_ = new QPlainTextEdit(this);
    preview_->setReadOnly(true);
    preview_->setMaximumHeight(150);
    preview_->setStyleSheet("QPlainTextEdit { background-color: #121922; border: 1px solid rgba(255,255,255,0.10); border-radius: 8px; color: #F2F6FA; }");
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
    connect(schemeList_, &QTreeWidget::currentItemChanged, this, &HostsManagerWidget::onSelectScheme);
    connect(schemeList_, &QTreeWidget::itemChanged, this, &HostsManagerWidget::onSchemeItemChanged);
    if (auto* tree = qobject_cast<SchemeTreeWidget*>(schemeList_))
        connect(tree, &SchemeTreeWidget::dropped, this, &HostsManagerWidget::syncGroupsFromTree);
    connect(entryTable_, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem* item) { onTableCellChanged(item->row(), item->column()); });
    connect(btnAddEntry, &QPushButton::clicked, this, &HostsManagerWidget::onAddEntry);
    connect(btnRemoveEntry, &QPushButton::clicked, this, &HostsManagerWidget::onRemoveEntry);
    connect(btnClearEntries, &QPushButton::clicked, this, &HostsManagerWidget::onClearEntries);
    connect(btnToggleComment, &QPushButton::clicked, this, &HostsManagerWidget::onToggleComment);
    connect(btnRefreshRemote_, &QPushButton::clicked, this, &HostsManagerWidget::onRefreshRemote);
    connect(btnApply, &QPushButton::clicked, this, &HostsManagerWidget::onApply);
    connect(btnFlush, &QPushButton::clicked, this, &HostsManagerWidget::onFlushDns);
    connect(btnPreview, &QPushButton::clicked, this, &HostsManagerWidget::onPreviewToggle);

    // Ctrl + / 快速注释 / 取消注释当前行
    auto* shortcut = new QShortcut(QKeySequence(QStringLiteral("Ctrl+/")), entryTable_);
    connect(shortcut, &QShortcut::activated, this, &HostsManagerWidget::onToggleComment);

    connect(nameEdit_, &QLineEdit::textChanged, this, [this](const QString& t) {
        const int i = currentSchemeIndex();
        if (i < 0) return;
        schemes_[i].name = t;
        if (auto* it = findSchemeItem(i))
            it->setText(0, QString("%1  [%2]")
                            .arg(t, schemes_[i].remote ? QStringLiteral("远程") : QStringLiteral("本地")));
    });
    connect(groupEdit_, &QLineEdit::textChanged, this, &HostsManagerWidget::onGroupEdited);
    connect(urlEdit_, &QLineEdit::textChanged, this, [this](const QString& t) {
        const int i = currentSchemeIndex();
        if (i >= 0) schemes_[i].url = t;
    });
    connect(autoRefreshCheck_, &QCheckBox::toggled, this, &HostsManagerWidget::onAutoRefreshToggled);
    connect(refreshSpin_, &QSpinBox::valueChanged, this, &HostsManagerWidget::onRefreshIntervalChanged);
}

void HostsManagerWidget::reloadSchemeList()
{
    schemeList_->blockSignals(true);
    schemeList_->clear();

    QSet<QString> groupSet;
    for (const auto& s : schemes_) if (!s.group.isEmpty()) groupSet.insert(s.group);
    QStringList groups = groupSet.values();
    groups.sort();

    QMap<QString, QTreeWidgetItem*> groupNodes;
    for (const QString& g : groups) {
        auto* p = new QTreeWidgetItem(schemeList_, {g});
        p->setData(0, Qt::UserRole, -1);
        p->setFlags(Qt::ItemIsEnabled);
        groupNodes[g] = p;
    }
    auto* noGroup = new QTreeWidgetItem(schemeList_, {QStringLiteral("未分组")});
    noGroup->setData(0, Qt::UserRole, -1);
    noGroup->setFlags(Qt::ItemIsEnabled);

    for (int idx = 0; idx < schemes_.size(); ++idx) {
        const auto& s = schemes_[idx];
        auto* parent = s.group.isEmpty() ? noGroup : groupNodes.value(s.group, noGroup);
        auto* item = new QTreeWidgetItem(parent);
        item->setText(0, QString("%1  [%2]")
                           .arg(s.name, s.remote ? QStringLiteral("远程") : QStringLiteral("本地")));
        item->setData(0, Qt::UserRole, idx);
        item->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable
                       | Qt::ItemIsDragEnabled);
        item->setCheckState(0, s.enabled ? Qt::Checked : Qt::Unchecked);
    }
    schemeList_->expandAll();
    schemeList_->blockSignals(false);

    QTreeWidgetItem* first = nullptr;
    for (int i = 0; i < schemeList_->topLevelItemCount(); ++i) {
        auto* p = schemeList_->topLevelItem(i);
        if (p->childCount() > 0) { first = p->child(0); break; }
    }
    if (first) schemeList_->setCurrentItem(first);
    reloadEntryTable();
}

QTreeWidgetItem* HostsManagerWidget::findSchemeItem(int idx) const
{
    if (!schemeList_) return nullptr;
    QTreeWidgetItemIterator it(schemeList_);
    while (*it) {
        if ((*it)->data(0, Qt::UserRole).toInt() == idx) return *it;
        ++it;
    }
    return nullptr;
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
    groupEdit_->blockSignals(true);
    groupEdit_->setText(s.group);
    groupEdit_->blockSignals(false);
    urlEdit_->blockSignals(true);
    urlEdit_->setText(s.url);
    urlEdit_->blockSignals(false);
    autoRefreshCheck_->blockSignals(true);
    autoRefreshCheck_->setChecked(s.autoRefresh);
    autoRefreshCheck_->blockSignals(false);
    refreshSpin_->blockSignals(true);
    refreshSpin_->setValue(s.refreshMinutes);
    refreshSpin_->blockSignals(false);

    btnRefreshRemote_->setEnabled(s.remote);
    urlEdit_->setEnabled(s.remote);
    autoRefreshCheck_->setEnabled(s.remote);
    refreshSpin_->setEnabled(s.remote);

    if (s.remote) {
        remoteInfoLabel_->setVisible(true);
        if (s.lastFetchedMs > 0) {
            remoteInfoLabel_->setText(QStringLiteral("上次拉取：%1")
                .arg(QDateTime::fromMSecsSinceEpoch(s.lastFetchedMs)
                         .toString(QStringLiteral("yyyy-MM-dd HH:mm"))));
        } else {
            remoteInfoLabel_->setText(QStringLiteral("尚未拉取，点击「刷新远程」获取规则"));
        }
    } else {
        remoteInfoLabel_->setVisible(false);
    }

    // 语法着色：IP 蓝、域名绿、注释灰斜体；纯注释行整体弱化；未启用条目淡化
    const QColor ipColor("#1296DB");
    const QColor hostColor("#0E9F6E");
    const QColor commentColor("#93A5B6");
    const QColor disabledColor("#AAB7C4");
    for (const auto& e : s.entries) {
        const int r = entryTable_->rowCount();
        entryTable_->insertRow(r);
        auto* chk = new QTableWidgetItem();
        chk->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
        chk->setCheckState(e.enabled ? Qt::Checked : Qt::Unchecked);
        entryTable_->setItem(r, 0, chk);

        const bool isCommentLine = e.ip.isEmpty() && e.host.isEmpty();
        const QColor fade = e.enabled ? QColor() : disabledColor;

        auto* ipItem = new QTableWidgetItem(e.ip);
        if (isCommentLine) { ipItem->setForeground(commentColor); }
        else { ipItem->setForeground(fade.isValid() ? fade : ipColor); }
        if (isCommentLine) { QFont f = ipItem->font(); f.setItalic(true); ipItem->setFont(f); }
        entryTable_->setItem(r, 1, ipItem);

        auto* hostItem = new QTableWidgetItem(e.host);
        if (isCommentLine) { hostItem->setForeground(commentColor); }
        else { hostItem->setForeground(fade.isValid() ? fade : hostColor); }
        if (isCommentLine) { QFont f = hostItem->font(); f.setItalic(true); hostItem->setFont(f); }
        entryTable_->setItem(r, 2, hostItem);

        auto* commentItem = new QTableWidgetItem(e.comment);
        commentItem->setForeground(commentColor);
        QFont cf = commentItem->font(); cf.setItalic(true); commentItem->setFont(cf);
        entryTable_->setItem(r, 3, commentItem);
    }
    entryTable_->blockSignals(false);
}

int HostsManagerWidget::currentSchemeIndex() const
{
    if (!schemeList_) return -1;
    auto* it = schemeList_->currentItem();
    if (!it) return -1;
    bool ok = false;
    const int idx = it->data(0, Qt::UserRole).toInt(&ok);
    return (ok && idx >= 0) ? idx : -1;
}

void HostsManagerWidget::onSelectScheme(QTreeWidgetItem* current, QTreeWidgetItem* /*previous*/)
{
    if (!current) return;
    if (current->data(0, Qt::UserRole).toInt() < 0) return; // 分组节点不加载规则
    reloadEntryTable();
}

void HostsManagerWidget::onSchemeItemChanged(QTreeWidgetItem* item)
{
    const int i = item->data(0, Qt::UserRole).toInt();
    if (i < 0) return;
    schemes_[i].enabled = item->checkState(0) == Qt::Checked;
    persistSchemes();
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

void HostsManagerWidget::onGroupEdited(const QString& text)
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    schemes_[i].group = text.trimmed();
    const QString id = schemes_[i].id;
    reloadSchemeList();
    for (int k = 0; k < schemes_.size(); ++k) {
        if (schemes_[k].id == id) {
            if (auto* it = findSchemeItem(k)) schemeList_->setCurrentItem(it);
            break;
        }
    }
    persistSchemes();
}

void HostsManagerWidget::onAutoRefreshToggled(bool checked)
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    schemes_[i].autoRefresh = checked;
    persistSchemes();
}

void HostsManagerWidget::onRefreshIntervalChanged(int minutes)
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    schemes_[i].refreshMinutes = minutes;
    persistSchemes();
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
    if (auto* it = findSchemeItem(schemes_.size() - 1)) schemeList_->setCurrentItem(it);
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
    if (auto* it = findSchemeItem(schemes_.size() - 1)) schemeList_->setCurrentItem(it);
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
    if (auto* it = findSchemeItem(i)) schemeList_->setCurrentItem(it);
}

void HostsManagerWidget::onDeleteScheme()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    auto* q = dc::makeMessageBox("question", this, "删除方案",
        QStringLiteral("确定删除方案「%1」？").arg(schemes_[i].name));
    const auto r = q->exec();
    delete q;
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
    auto* q = dc::makeMessageBox("question", this, "清空规则", "确定清空当前方案的全部规则？");
    const auto r = q->exec();
    delete q;
    if (r != QMessageBox::Yes) return;
    schemes_[i].entries.clear();
    reloadEntryTable();
}

void HostsManagerWidget::ensureNetwork()
{
    if (!nam_) nam_ = new QNetworkAccessManager(this);
}

void HostsManagerWidget::fetchRemoteAt(int index)
{
    if (index < 0 || index >= schemes_.size()) return;
    auto& s = schemes_[index];
    ensureNetwork();
    if (s.url.isEmpty()) {
        setStatus("远程地址为空", false);
        return;
    }
    const QUrl url(s.url);
    if (!url.isValid()) {
        setStatus("远程地址无效", false);
        return;
    }
    setStatus(QStringLiteral("正在拉取「%1」…").arg(s.name));

    QNetworkRequest req(url);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Mozilla/5.0 (Windows NT 10.0; Win64; x64) WeiYa");
    auto* reply = nam_->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, index, reply]() {
        reply->deleteLater();
        if (index < 0 || index >= schemes_.size()) return;
        const QByteArray data = reply->readAll();
        const bool ok = reply->error() == QNetworkReply::NoError;
        if (!ok) {
            setStatus(QStringLiteral("「%1」拉取失败：%2")
                          .arg(schemes_[index].name, reply->errorString()), false);
            return;
        }
        QList<treasure::HostEntry> entries;
        treasure::parseHostsText(QString::fromUtf8(data), entries);
        schemes_[index].entries = entries;
        schemes_[index].lastFetchedMs = QDateTime::currentMSecsSinceEpoch();
        persistSchemes();
        reloadEntryTable();
        setStatus(QStringLiteral("「%1」已更新 %2 条规则").arg(schemes_[index].name).arg(entries.size()));
    });
}

void HostsManagerWidget::onRefreshRemote()
{
    fetchRemoteAt(currentSchemeIndex());
}

void HostsManagerWidget::onTimerTick()
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    for (int i = 0; i < schemes_.size(); ++i) {
        auto& s = schemes_[i];
        if (!s.remote || !s.enabled || !s.autoRefresh) continue;
        const qint64 interval = qint64(s.refreshMinutes) * 60000;
        if (interval <= 0) continue;
        if (s.lastFetchedMs == 0 || now - s.lastFetchedMs >= interval) fetchRemoteAt(i);
    }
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
        auto* q = dc::makeMessageBox("warning", this, "规则校验",
            QStringLiteral("有 %1 条规则的 IP 或主机名格式不合法，仍要继续应用吗？").arg(bad));
        const auto r = q->exec();
        delete q;
        if (r != QMessageBox::Yes) return;
    }

    QString err;
    if (!treasure::saveSchemes(schemes_, &err)) {
        auto* m = dc::makeMessageBox("warning", this, "保存失败", "方案保存失败：" + err, QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    const QString content = treasure::renderCombined(schemes_);
    if (!treasure::writeSystemHosts(content, &err)) {
        auto* m = dc::makeMessageBox("warning", this, "应用失败",
            "写入系统 hosts 失败：" + err + "\n请尝试以管理员身份运行 WeiYa。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        setStatus("写入失败：" + err, false);
        return;
    }
    setStatus("已写入系统 hosts（已自动备份原文件）");
    auto* m = dc::makeMessageBox("information", this, "应用成功",
        "已将启用方案合并写入系统 hosts。\n如需刷新解析缓存，可点击「刷新 DNS」。",
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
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
        auto* m = dc::makeMessageBox("warning", this, "备份失败", err, QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        setStatus("备份失败", false);
        return;
    }
    auto* m = dc::makeMessageBox("information", this, "备份成功",
        QStringLiteral("当前系统 hosts 已备份到：\n%1").arg(path), QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
    setStatus("已备份当前 hosts");
}

void HostsManagerWidget::onExport()
{
    const QString path = QFileDialog::getSaveFileName(
        this, "导出方案", "hosts-schemes.json", "JSON 文件 (*.json)");
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        auto* m = dc::makeMessageBox("warning", this, "导出失败", f.errorString(), QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    f.write(treasure::schemesToJson(schemes_).toUtf8());
    f.close();
    auto* m = dc::makeMessageBox("information", this, "导出完成",
        QStringLiteral("已导出 %1 套方案到：\n%2").arg(schemes_.size()).arg(path),
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

void HostsManagerWidget::onImport()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "导入方案", QString(),
        QStringLiteral("方案 JSON (*.json);;Hosts 文本 (*.txt *.hosts)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        auto* m = dc::makeMessageBox("warning", this, "导入失败", f.errorString(), QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    const QString text = QString::fromUtf8(f.readAll());
    f.close();

    // 优先按方案 JSON 解析
    QString err;
    QList<treasure::HostScheme> incoming;
    if (treasure::schemesFromJson(text, incoming, &err) && !incoming.isEmpty()) {
        QSet<QString> ids;
        for (const auto& s : schemes_) ids.insert(s.id);
        for (auto& s : incoming) {
            if (ids.contains(s.id)) s.id = treasure::generateSchemeId();
            schemes_.append(s);
        }
        reloadSchemeList();
        setStatus(QStringLiteral("已导入 %1 套方案").arg(incoming.size()));
        return;
    }

    // 非 JSON：按 hosts 文本解析，规则追加到当前选中方案
    QList<treasure::HostEntry> entries;
    treasure::parseHostsText(text, entries);
    if (entries.isEmpty()) {
        auto* m = dc::makeMessageBox("warning", this, "导入失败", "文件内容无法识别为方案 JSON 或 hosts 规则。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    int idx = currentSchemeIndex();
    if (idx < 0) {
        treasure::HostScheme s;
        s.id = treasure::generateSchemeId();
        s.name = QFileInfo(path).baseName();
        s.remote = false;
        s.enabled = true;
        schemes_.append(s);
        idx = schemes_.size() - 1;
    }
    schemes_[idx].entries.append(entries);
    reloadSchemeList();
    setStatus(QStringLiteral("已向当前方案追加 %1 条规则").arg(entries.size()));
}

void HostsManagerWidget::onPreviewToggle()
{
    preview_->setVisible(!preview_->isVisible());
    if (preview_->isVisible()) preview_->setPlainText(treasure::renderCombined(schemes_));
}

void HostsManagerWidget::onToggleComment()
{
    const int i = currentSchemeIndex();
    if (i < 0) return;
    const int row = entryTable_->currentRow();
    if (row < 0 || row >= schemes_[i].entries.size()) return;
    auto& e = schemes_[i].entries[row];
    e.enabled = !e.enabled;
    entryTable_->blockSignals(true);
    entryTable_->item(row, 0)->setCheckState(e.enabled ? Qt::Checked : Qt::Unchecked);
    entryTable_->blockSignals(false);
    persistSchemes();
}

void HostsManagerWidget::setSchemeEnabled(const QString& id, bool enabled)
{
    for (auto& s : schemes_) {
        if (s.id == id) { s.enabled = enabled; break; }
    }
    reloadSchemeList();
    persistSchemes();
}

void HostsManagerWidget::persistSchemes()
{
    QString err;
    if (!treasure::saveSchemes(schemes_, &err)) {
        setStatus("方案保存失败：" + err, false);
    }
    emit schemesChanged();
}

void HostsManagerWidget::syncGroupsFromTree()
{
    // 记录当前选中方案，重建后恢复选中
    QString selectedId;
    if (auto* cur = schemeList_->currentItem()) {
        const int ci = cur->data(0, Qt::UserRole).toInt();
        if (ci >= 0) selectedId = schemes_[ci].id;
    }

    QTreeWidgetItemIterator it(schemeList_);
    while (*it) {
        auto* node = *it;
        const int idx = node->data(0, Qt::UserRole).toInt();
        if (idx >= 0) {
            // 向上找到最近的分组祖先（UserRole=-1）
            auto* p = node->parent();
            while (p && p->data(0, Qt::UserRole).toInt() >= 0) p = p->parent();
            QString grpName;
            if (p) {
                const QString t = p->text(0);
                grpName = (t == QStringLiteral("未分组")) ? QString() : t;
            }
            schemes_[idx].group = grpName;
        }
        ++it;
    }
    persistSchemes();
    reloadSchemeList(); // 重建后仅保留有方案的分组，空分组自动清除

    for (auto i = QTreeWidgetItemIterator(schemeList_); *i; ++i) {
        const int si = (*i)->data(0, Qt::UserRole).toInt();
        if (si >= 0 && schemes_[si].id == selectedId) {
            schemeList_->setCurrentItem(*i);
            break;
        }
    }
}

void HostsManagerWidget::setStatus(const QString& text, bool ok)
{
    statusLabel_->setText(text);
    statusLabel_->setStyleSheet(ok
        ? "color:#A6B6C4; background:transparent;"
        : "color:#D9534F; background:transparent;");
}

} // namespace dc

#include "hostsmanagerwidget.moc"
