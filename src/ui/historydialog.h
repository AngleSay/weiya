#pragma once
#include <QDialog>

class QTableWidget;
class QLabel;

namespace dc {

// 清理历史记录查看器：时间 / 条数 / 释放空间 / 细分类构成，支持导出 CSV。
class HistoryDialog : public QDialog {
    Q_OBJECT
public:
    explicit HistoryDialog(QWidget* parent = nullptr);

private slots:
    void exportCsv();
    void clearAll();
    void reload();

private:
    QTableWidget* table_  = nullptr;
    QLabel* summary_      = nullptr;
};

} // namespace dc
