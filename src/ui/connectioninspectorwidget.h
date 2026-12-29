#pragma once
#include <QWidget>

class QTableWidget;
class QPushButton;
class QLineEdit;
class QTimer;

namespace dc {

// 网络连接排查面板：枚举本地 TCP/UDP 端点与占用进程，支持刷新与关键词过滤（只读）。
class ConnectionInspectorWidget : public QWidget {
    Q_OBJECT
public:
    explicit ConnectionInspectorWidget(QWidget* parent = nullptr);

private slots:
    void refresh();
    void applyFilter();

private:
    QTableWidget* table_ = nullptr;
    QLineEdit*    search_ = nullptr;
    QPushButton*  btnRefresh_ = nullptr;
    QTimer*       timer_ = nullptr;
};

} // namespace dc
