#include "connectioninspectorwidget.h"
#include "netconnections.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>

namespace dc {

ConnectionInspectorWidget::ConnectionInspectorWidget(QWidget* parent) : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* intro = new QLabel(
        "枚举本机 TCP / UDP 连接及占用进程；只读查看，不会断开连接。", this);
    intro->setObjectName("secondary");
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto* toolRow = new QHBoxLayout;
    search_ = new QLineEdit(this);
    search_->setPlaceholderText("过滤地址 / 端口 / 进程…");
    search_->setFixedHeight(32);
    btnRefresh_ = new QPushButton("刷新", this);
    btnRefresh_->setFixedHeight(32);
    toolRow->addWidget(search_, 1);
    toolRow->addWidget(btnRefresh_);
    root->addLayout(toolRow);

    table_ = new QTableWidget(this);
    table_->setColumnCount(6);
    table_->setHorizontalHeaderLabels({"协议", "本地地址", "远端地址", "状态", "PID", "进程"});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(table_, 1);

    connect(btnRefresh_, &QPushButton::clicked, this, &ConnectionInspectorWidget::refresh);
    connect(search_, &QLineEdit::textChanged, this, &ConnectionInspectorWidget::applyFilter);

    timer_ = new QTimer(this);
    timer_->setInterval(5000);
    connect(timer_, &QTimer::timeout, this, &ConnectionInspectorWidget::refresh);
    timer_->start();

    refresh();
}

void ConnectionInspectorWidget::refresh()
{
    const QList<NetConn> conns = listConnections();
    table_->setRowCount(static_cast<int>(conns.size()));
    for (int i = 0; i < conns.size(); ++i) {
        const NetConn& c = conns[i];
        table_->setItem(i, 0, new QTableWidgetItem(c.protocol));
        table_->setItem(i, 1, new QTableWidgetItem(c.localAddr));
        table_->setItem(i, 2, new QTableWidgetItem(c.remoteAddr));
        table_->setItem(i, 3, new QTableWidgetItem(c.state));
        table_->setItem(i, 4, new QTableWidgetItem(c.pid ? QString::number(c.pid) : "—"));
        table_->setItem(i, 5, new QTableWidgetItem(c.processName));
    }
    applyFilter();
}

void ConnectionInspectorWidget::applyFilter()
{
    const QString kw = search_->text().trimmed().toLower();
    for (int r = 0; r < table_->rowCount(); ++r) {
        bool show = kw.isEmpty();
        if (!show) {
            for (int col = 0; col < table_->columnCount(); ++col) {
                QTableWidgetItem* it = table_->item(r, col);
                if (it && it->text().toLower().contains(kw)) { show = true; break; }
            }
        }
        table_->setRowHidden(r, !show);
    }
}

} // namespace dc
