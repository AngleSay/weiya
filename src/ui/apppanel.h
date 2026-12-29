#pragma once
#include <QWidget>
#include <QList>
#include <QFutureWatcher>
#include "common/resultitem.h"

class QLineEdit;
class QPushButton;
class QTableView;
class QLabel;
class QStandardItemModel;
class QComboBox;
class QWidget;

namespace dc {

// 软件管理面板：枚举本机已安装软件（注册表 Uninstall 键），展示版本、
// 发布者、安装位置与日志 / 缓存目录线索，支持打开目录与复制路径。
class AppPanel : public QWidget {
    Q_OBJECT
public:
    explicit AppPanel(QWidget* parent = nullptr);

    // 切到本页时若列表为空则后台加载一次。
    void refreshIfEmpty();

private slots:
    void reload();
    void onSearch(const QString& text);
    void openInstallDir();
    void copyPath();
    void onUninstall();
    void onBatchUninstall();

private:
    void buildUi();
    void fillTable(const QList<ResultItem>& items);
    void updateEmptyState();

    QList<ResultItem> items_;       // 全量枚举结果
    QList<ResultItem> shownItems_;   // 当前表格展示结果（行号对应）
    QStandardItemModel* model_ = nullptr;

    QLineEdit*   editSearch_ = nullptr;
    QPushButton* btnRefresh_ = nullptr;
    QPushButton* btnOpenDir_ = nullptr;
    QPushButton* btnCopyPath_ = nullptr;
    QPushButton* btnUninstall_ = nullptr;
    QTableView*  table_      = nullptr;
    QLabel*      statusLabel_ = nullptr;
    QWidget*     emptyState_  = nullptr;
    QPushButton* btnBatchUninstall_ = nullptr;
    QFutureWatcher<void>* watcher_ = nullptr;
    bool loaded_ = false;
};

} // namespace dc
