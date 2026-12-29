#include "filelockerwidget.h"
#include "filelocker.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QFileDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>

namespace dc {

FileLockerWidget::FileLockerWidget(QWidget* parent) : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* intro = new QLabel(
        "输入文件或目录路径，定位正在占用它的进程；基于 Restart Manager，只读查看，不会结束进程。", this);
    intro->setObjectName("secondary");
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto* toolRow = new QHBoxLayout;
    pathEdit_ = new QLineEdit(this);
    pathEdit_->setPlaceholderText("选择要检查的文件 / 目录，例如 C:\\Users\\<用户名>\\Documents\\report.docx");
    pathEdit_->setFixedHeight(32);
    auto* btnBrowse = new QPushButton("浏览…", this);
    btnBrowse->setFixedHeight(32);
    btnQuery_ = new QPushButton("查询占用", this);
    btnQuery_->setFixedHeight(32);
    toolRow->addWidget(pathEdit_, 1);
    toolRow->addWidget(btnBrowse);
    toolRow->addWidget(btnQuery_);
    root->addLayout(toolRow);

    table_ = new QTableWidget(this);
    table_->setColumnCount(3);
    table_->setHorizontalHeaderLabels({"进程名", "PID", "说明"});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setStretchLastSection(true);
    root->addWidget(table_, 1);

    connect(btnBrowse, &QPushButton::clicked, this, &FileLockerWidget::browse);
    connect(btnQuery_, &QPushButton::clicked, this, &FileLockerWidget::query);
    connect(pathEdit_, &QLineEdit::returnPressed, this, &FileLockerWidget::query);
}

void FileLockerWidget::browse()
{
    const QString f = QFileDialog::getOpenFileName(this, "选择文件");
    if (!f.isEmpty()) pathEdit_->setText(f);
}

void FileLockerWidget::query()
{
    const QString path = pathEdit_->text().trimmed();
    table_->setRowCount(0);
    if (path.isEmpty()) return;

    const QList<LockProcess> locks = whoLocks(path);
    table_->setRowCount(static_cast<int>(locks.size()));
    for (int i = 0; i < locks.size(); ++i) {
        const LockProcess& lp = locks[i];
        table_->setItem(i, 0, new QTableWidgetItem(lp.name));
        table_->setItem(i, 1, new QTableWidgetItem(lp.pid ? QString::number(lp.pid) : "—"));
        table_->setItem(i, 2, new QTableWidgetItem(lp.pid ? "正在占用" : "未检测到占用进程"));
    }
    if (locks.isEmpty()) {
        table_->setRowCount(1);
        table_->setItem(0, 0, new QTableWidgetItem("未检测到占用进程"));
        table_->setItem(0, 1, new QTableWidgetItem("—"));
        table_->setItem(0, 2, new QTableWidgetItem("文件可被安全移动 / 删除"));
    }
}

} // namespace dc
