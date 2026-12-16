#pragma once
#include <QList>
#include <QWidget>
#include "treasure/hostsmanager.h"

class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QTableWidget;
class QPushButton;
class QLabel;
class QPlainTextEdit;
class QNetworkAccessManager;
class QNetworkReply;

namespace dc {

// 百宝箱功能：Hosts 管理（对齐 SwitchHosts）。
// 支持多套本地 / 远程方案、方案启停组合、规则增删改、在线拉取、
// 方案导入导出、写入前自动备份与 DNS 缓存刷新，由 TreasurePanel 放入弹窗。
class HostsManagerWidget : public QWidget {
    Q_OBJECT
public:
    explicit HostsManagerWidget(QWidget* parent = nullptr);

private slots:
    void onNewLocal();
    void onNewRemote();
    void onRenameScheme();
    void onDeleteScheme();
    void onSelectScheme(int row);
    void onSchemeItemChanged(QListWidgetItem* item);
    void onAddEntry();
    void onRemoveEntry();
    void onClearEntries();
    void onRefreshRemote();
    void onApply();
    void onFlushDns();
    void onExport();
    void onImport();
    void onBackupNow();
    void onPreviewToggle();
    void onTableCellChanged(int row, int col);

private:
    void buildUi();
    void reloadSchemeList();
    void reloadEntryTable();
    void syncCurrentScheme();
    int currentSchemeIndex() const;
    void setStatus(const QString& text, bool ok = true);
    void ensureNetwork();

    QList<treasure::HostScheme> schemes_;

    QListWidget* schemeList_ = nullptr;
    QTableWidget* entryTable_ = nullptr;
    QLineEdit* nameEdit_ = nullptr;
    QLineEdit* urlEdit_ = nullptr;
    QPushButton* btnRefreshRemote_ = nullptr;
    QPlainTextEdit* preview_ = nullptr;
    QLabel* statusLabel_ = nullptr;

    QNetworkAccessManager* nam_ = nullptr;
    QNetworkReply* remoteReply_ = nullptr;
    bool loading_ = false;
};

} // namespace dc
