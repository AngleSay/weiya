#pragma once
#include <QWidget>

class QLineEdit;
class QTableWidget;
class QPushButton;

namespace dc {

// 文件占用定位面板：输入文件 / 目录路径，列出占用它的进程（Restart Manager，只读）。
class FileLockerWidget : public QWidget {
    Q_OBJECT
public:
    explicit FileLockerWidget(QWidget* parent = nullptr);

private slots:
    void query();
    void browse();

private:
    QLineEdit*   pathEdit_ = nullptr;
    QTableWidget* table_   = nullptr;
    QPushButton* btnQuery_ = nullptr;
};

} // namespace dc
