#pragma once
#include <QList>
#include <QWidget>
#include "treasure/hostsmanager.h"

class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class QTableWidget;
class QPushButton;
class QLabel;
class QPlainTextEdit;
class QCheckBox;
class QSpinBox;
class QTimer;
class QNetworkAccessManager;
class QNetworkReply;

namespace dc {

// 百宝箱功能：Hosts 管理（对齐 SwitchHosts）。
// 支持多套本地 / 远程 hosts 方案、方案分组树形归类、方案启停组合、规则增删改与快速注释、
// 远程方案定时自动刷新、在线拉取、方案导入 / 导出、写入前自动备份与 DNS 缓存刷新。
class HostsManagerWidget : public QWidget {
    Q_OBJECT
public:
    explicit HostsManagerWidget(QWidget* parent = nullptr);

    // 对外快照与启停（供托盘菜单快速切换）
    QList<treasure::HostScheme> schemesSnapshot() const { return schemes_; }
    void setSchemeEnabled(const QString& id, bool enabled);

signals:
    void schemesChanged();

private slots:
    void onNewLocal();
    void onNewRemote();
    void onRenameScheme();
    void onDeleteScheme();
    void onSelectScheme(QTreeWidgetItem* current, QTreeWidgetItem* previous);
    void onSchemeItemChanged(QTreeWidgetItem* item);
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
    void onGroupEdited(const QString& text);
    void onAutoRefreshToggled(bool checked);
    void onRefreshIntervalChanged(int minutes);
    void onTimerTick();
    void onToggleComment();

private:
    void buildUi();
    void reloadSchemeList();
    void reloadEntryTable();
    int currentSchemeIndex() const;
    QTreeWidgetItem* findSchemeItem(int idx) const;
    void setStatus(const QString& text, bool ok = true);
    void ensureNetwork();
    void fetchRemoteAt(int index);
    void persistSchemes();
    void syncGroupsFromTree();

    QList<treasure::HostScheme> schemes_;

    QTreeWidget* schemeList_ = nullptr;
    QTableWidget* entryTable_ = nullptr;
    QLineEdit* nameEdit_ = nullptr;
    QLineEdit* groupEdit_ = nullptr;
    QLineEdit* urlEdit_ = nullptr;
    QCheckBox* autoRefreshCheck_ = nullptr;
    QSpinBox* refreshSpin_ = nullptr;
    QPushButton* btnRefreshRemote_ = nullptr;
    QPlainTextEdit* preview_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    QLabel* remoteInfoLabel_ = nullptr;
    QTimer* refreshTimer_ = nullptr;

    QNetworkAccessManager* nam_ = nullptr;
    QNetworkReply* remoteReply_ = nullptr;
    bool loading_ = false;
};

} // namespace dc
