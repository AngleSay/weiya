#include "dirchangedialog.h"
#include "filesystemutil.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>

namespace dc {

DirChangeDialog::DirChangeDialog(const QList<DirChange>& changes, QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle("目录空间变化");
    resize(760, 460);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    qint64 grew = 0, shrank = 0;
    for (const auto& c : changes) {
        if (c.delta() > 0) grew += c.delta();
        else               shrank += c.delta();
    }

    summary_ = new QLabel(this);
    summary_->setObjectName("secondary");
    summary_->setText(QString("对比上次扫描：增长 %1 · 缩小 %2 · 共 %3 个目录有变化")
                      .arg(fsutil::formatSize(grew), fsutil::formatSize(-shrank))
                      .arg(changes.size()));
    layout->addWidget(summary_);

    table_ = new QTableWidget(this);
    table_->setColumnCount(5);
    table_->setHorizontalHeaderLabels({"目录", "状态", "上次占用", "本次占用", "变化"});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->setRowCount(static_cast<int>(changes.size()));

    for (int i = 0; i < changes.size(); ++i) {
        const auto& c = changes[i];
        auto* pathItem = new QTableWidgetItem(c.path);
        auto* stateItem = new QTableWidgetItem(DirChange::stateText(c.state));
        auto* prevItem = new QTableWidgetItem(fsutil::formatSize(c.prevBytes));
        auto* curItem = new QTableWidgetItem(fsutil::formatSize(c.curBytes));
        const qint64 d = c.delta();
        auto* deltaItem = new QTableWidgetItem(
            (d >= 0 ? "+" : "-") + fsutil::formatSize(qAbs(d)));
        const QColor color = (c.state == DirChange::Removed || c.state == DirChange::Shrank)
                                 ? QColor("#40C882")
                                 : QColor("#FF6B60");
        stateItem->setForeground(color);
        deltaItem->setForeground(color);
        table_->setItem(i, 0, pathItem);
        table_->setItem(i, 1, stateItem);
        table_->setItem(i, 2, prevItem);
        table_->setItem(i, 3, curItem);
        table_->setItem(i, 4, deltaItem);
    }
    layout->addWidget(table_, 1);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto* btnClose = new QPushButton("关闭", this);
    buttons->addWidget(btnClose);
    layout->addLayout(buttons);
    connect(btnClose, &QPushButton::clicked, this, &QDialog::close);
}

} // namespace dc
