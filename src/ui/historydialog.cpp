#include "historydialog.h"
#include "historytrendchart.h"
#include "apptheme.h"
#include "cleaner/cleanhistory.h"
#include "filesystemutil.h"

#include <QTableWidget>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFileDialog>
#include <QMessageBox>
#include <QDateTime>

namespace dc {

HistoryDialog::HistoryDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle("清理记录");
    resize(760, 460);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    summary_ = new QLabel(this);
    summary_->setObjectName("secondary");
    layout->addWidget(summary_);

    trend_ = new HistoryTrendChart(this);
    layout->addWidget(trend_);

    table_ = new QTableWidget(this);
    table_->setColumnCount(4);
    table_->setHorizontalHeaderLabels({"时间", "条目数", "释放空间", "细分类构成"});
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(table_, 1);

    auto* buttons = new QHBoxLayout;
    buttons->addStretch(1);
    auto* btnExport = new QPushButton("导出 CSV", this);
    auto* btnClear  = new QPushButton("清空记录", this);
    auto* btnClose  = new QPushButton("关闭", this);
    buttons->addWidget(btnExport);
    buttons->addWidget(btnClear);
    buttons->addWidget(btnClose);
    layout->addLayout(buttons);

    connect(btnExport, &QPushButton::clicked, this, &HistoryDialog::exportCsv);
    connect(btnClear,  &QPushButton::clicked, this, &HistoryDialog::clearAll);
    connect(btnClose,  &QPushButton::clicked, this, &QDialog::close);

    reload();
}

void HistoryDialog::reload()
{
    const QList<CleanHistoryEntry> entries = CleanHistory::load();
    table_->setRowCount(static_cast<int>(entries.size()));

    // 趋势曲线：记录为新在前，反转为旧到新
    QList<TrendPoint> points;
    for (auto it = entries.crbegin(); it != entries.crend(); ++it) {
        TrendPoint pt;
        pt.time       = it->time;
        pt.freedBytes = it->freedBytes;
        points.push_back(pt);
    }
    trend_->setPoints(points);

    qint64 totalFreed = 0;
    for (int i = 0; i < entries.size(); ++i) {
        const CleanHistoryEntry& e = entries.at(i);
        totalFreed += e.freedBytes;

        QStringList parts;
        for (auto it = e.bySub.constBegin(); it != e.bySub.constEnd(); ++it) {
            parts << QString("%1 ×%2").arg(it.key()).arg(it.value());
        }
        table_->setItem(i, 0, new QTableWidgetItem(e.time.toString("yyyy-MM-dd HH:mm:ss")));
        table_->setItem(i, 1, new QTableWidgetItem(QString::number(e.itemCount)));
        table_->setItem(i, 2, new QTableWidgetItem(fsutil::formatSize(e.freedBytes)));
        table_->setItem(i, 3, new QTableWidgetItem(parts.join("；")));
    }
    table_->resizeColumnsToContents();
    table_->horizontalHeader()->setStretchLastSection(true);

    summary_->setText(entries.isEmpty()
        ? "暂无清理记录。"
        : QString("共 %1 次清理，累计释放 %2。")
              .arg(entries.size()).arg(fsutil::formatSize(totalFreed)));
}

void HistoryDialog::exportCsv()
{
    const QString path = QFileDialog::getSaveFileName(
        this, "导出清理记录", "WeiYa-clean-history.csv", "CSV 文件 (*.csv)");
    if (path.isEmpty()) return;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        auto* m = dc::makeMessageBox("warning", this, "导出失败", "无法写入文件：" + path, QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    ts << "时间,条目数,成功,失败,释放字节,细分类构成\n";
    const QList<CleanHistoryEntry> entries = CleanHistory::load();
    for (auto it = entries.crbegin(); it != entries.crend(); ++it) {
        QStringList parts;
        for (auto s = it->bySub.constBegin(); s != it->bySub.constEnd(); ++s) {
            parts << QString("%1×%2").arg(s.key()).arg(s.value());
        }
        ts << it->time.toString("yyyy-MM-dd HH:mm:ss") << ","
           << it->itemCount << "," << it->success << "," << it->failed << ","
           << it->freedBytes << ",\""
           << parts.join("；").replace("\"", "\"\"") << "\"\n";
    }
    auto* m = dc::makeMessageBox("information", this, "导出完成", "已导出到：" + path, QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

void HistoryDialog::clearAll()
{
    auto* q = dc::makeMessageBox("question", this, "清空记录",
        "确定清空全部清理记录？此操作只删除历史数据，不影响已清理的文件。");
    const int ret = q->exec();
    delete q;
    if (ret != QMessageBox::Yes) return;
    CleanHistory::clear();
    reload();
}

} // namespace dc
