#include "processtreepanel.h"
#include "systemmetrics.h"
#include "resultitem.h"

#include <QTreeWidget>
#include <QHeaderView>
#include <QTableWidget>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QMap>

namespace dc {

ProcessTreePanel::ProcessTreePanel(QWidget* parent) : QWidget(parent)
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(12);

    // 左侧：进程树
    auto* leftCol = new QVBoxLayout;
    leftCol->setSpacing(8);
    auto* toolRow = new QHBoxLayout;
    auto* treeTitle = new QLabel("进程树", this);
    btnRefresh_ = new QPushButton("刷新", this);
    btnRefresh_->setFixedHeight(30);
    toolRow->addWidget(treeTitle);
    toolRow->addStretch(1);
    toolRow->addWidget(btnRefresh_);
    leftCol->addLayout(toolRow);

    tree_ = new QTreeWidget(this);
    tree_->setColumnCount(4);
    tree_->setHeaderLabels({"进程名", "PID", "内存", "建议"});
    tree_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tree_->setSelectionMode(QAbstractItemView::SingleSelection);
    tree_->setRootIsDecorated(true);
    tree_->header()->setStretchLastSection(true);
    leftCol->addWidget(tree_, 1);
    root->addLayout(leftCol, 3);

    // 右侧：详情
    auto* rightCol = new QVBoxLayout;
    rightCol->setSpacing(10);

    nameLab_ = new QLabel("选择左侧进程查看详情", this);
    nameLab_->setStyleSheet("font-size: 16px; font-weight: 600;");
    metaLab_ = new QLabel(this);
    metaLab_->setObjectName("secondary");
    metaLab_->setWordWrap(true);
    pathLab_ = new QLabel(this);
    pathLab_->setObjectName("secondary");
    pathLab_->setWordWrap(true);
    rightCol->addWidget(nameLab_);
    rightCol->addWidget(metaLab_);
    rightCol->addWidget(pathLab_);

    auto* modTitle = new QLabel("已加载模块", this);
    modules_ = new QTableWidget(this);
    modules_->setColumnCount(3);
    modules_->setHorizontalHeaderLabels({"模块", "基址", "大小"});
    modules_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    modules_->verticalHeader()->hide();
    modules_->horizontalHeader()->setStretchLastSection(true);
    rightCol->addWidget(modTitle);
    rightCol->addWidget(modules_, 1);

    auto* thrTitle = new QLabel("线程", this);
    threads_ = new QTableWidget(this);
    threads_->setColumnCount(2);
    threads_->setHorizontalHeaderLabels({"线程 ID", "状态"});
    threads_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    threads_->verticalHeader()->hide();
    threads_->horizontalHeader()->setStretchLastSection(true);
    rightCol->addWidget(thrTitle);
    rightCol->addWidget(threads_, 1);

    root->addLayout(rightCol, 2);

    connect(btnRefresh_, &QPushButton::clicked, this, &ProcessTreePanel::refresh);
    connect(tree_, &QTreeWidget::currentItemChanged,
            this, [this](QTreeWidgetItem* cur, QTreeWidgetItem*) { onSelect(cur); });

    refresh();
}

void ProcessTreePanel::refresh()
{
    procs_ = listProcesses();
    buildTree(procs_);
}

void ProcessTreePanel::buildTree(const QList<ProcInfo>& procs)
{
    tree_->clear();
    QMap<quint64, QTreeWidgetItem*> nodes;

    for (const ProcInfo& info : procs) {
        auto* item = new QTreeWidgetItem;
        item->setText(0, info.name);
        item->setText(1, QString::number(info.pid));
        item->setText(2, formatBytes(info.memBytes));
        item->setText(3, adviceName(info.advice));
        item->setData(0, Qt::UserRole, static_cast<qlonglong>(info.pid));
        nodes.insert(info.pid, item);
        tree_->addTopLevelItem(item); // 先占位为顶层，挂父时再移动
    }

    // 沿父链上溯：判断 possibleChild 是否已经是 ancestor 的后代（用于打断父子环）。
    auto isDescendant = [](QTreeWidgetItem* possibleChild, QTreeWidgetItem* ancestor) {
        QTreeWidgetItem* cur = possibleChild;
        while (cur) {
            if (cur == ancestor) return true;
            cur = cur->parent();
        }
        return false;
    };

    for (const ProcInfo& info : procs) {
        QTreeWidgetItem* node = nodes.value(info.pid);
        if (!node) continue;
        QTreeWidgetItem* parent = nodes.value(info.parentPid, nullptr);
        // 无父、自环、或会形成父子环时，保持顶层，避免 QTreeWidget 模型递归卡死。
        if (!parent || parent == node) continue;
        if (isDescendant(node, parent)) continue;
        parent->addChild(node);
    }

    tree_->expandToDepth(1);
    if (tree_->topLevelItemCount() > 0) {
        tree_->setCurrentItem(tree_->topLevelItem(0));
    }
}

void ProcessTreePanel::onSelect(const QTreeWidgetItem* item)
{
    if (!item) return;
    const quint64 pid = static_cast<quint64>(item->data(0, Qt::UserRole).toLongLong());
    for (const ProcInfo& info : procs_) {
        if (info.pid == pid) { showDetail(info); return; }
    }
}

void ProcessTreePanel::showDetail(const ProcInfo& info)
{
    nameLab_->setText(info.name);
    QStringList meta;
    meta << "PID " + QString::number(info.pid);
    if (info.parentPid) meta << "父 PID " + QString::number(info.parentPid);
    meta << formatBytes(info.memBytes);
    if (info.is32Bit) meta << "32 位";
    if (info.unsignedBuild) meta << "未签名";
    meta << "建议：" + adviceName(info.advice);
    meta << "评分 " + QString::number(info.score);
    metaLab_->setText(meta.join(" · "));
    pathLab_->setText(info.path.isEmpty() ? "镜像路径受限" : info.path);
    if (!info.reason.isEmpty()) pathLab_->setText(pathLab_->text() + "\n" + info.reason);

    const QList<ProcModule> mods = listProcessModules(info.pid);
    modules_->setRowCount(static_cast<int>(mods.size()));
    for (int i = 0; i < mods.size(); ++i) {
        modules_->setItem(i, 0, new QTableWidgetItem(mods[i].name));
        modules_->setItem(i, 1, new QTableWidgetItem(
            mods[i].base ? "0x" + QString::number(mods[i].base, 16) : "—"));
        modules_->setItem(i, 2, new QTableWidgetItem(formatBytes(mods[i].sizeBytes)));
    }

    const QList<ProcThread> threads = listProcessThreads(info.pid);
    threads_->setRowCount(static_cast<int>(threads.size()));
    for (int i = 0; i < threads.size(); ++i) {
        threads_->setItem(i, 0, new QTableWidgetItem(QString::number(threads[i].tid)));
        threads_->setItem(i, 1, new QTableWidgetItem(threads[i].state));
    }
}

} // namespace dc
