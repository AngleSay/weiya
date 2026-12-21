#pragma once
#include <QList>
#include <QMap>
#include <QSet>
#include <QTimer>
#include <QWidget>
#include <QFutureWatcher>
#include "treasure/netadapter.h"
#include "treasure/netconfig.h"
#include "treasure/nettraffic.h"
#include "treasure/hostscanner.h"
#include "treasure/dnsbench.h"

class QListWidget;
class QListWidgetItem;
class QLineEdit;
class QPushButton;
class QLabel;
class QRadioButton;
class QCheckBox;
class QTableWidget;
class QTabWidget;
class QPlainTextEdit;
class QComboBox;

namespace dc {

class TrafficChart;

// 百宝箱功能：网卡管理 / IP 快速切换。
// 网卡枚举、IPv4/IPv6 详情、DHCP / 固定 IP / 仅 DNS 写回、配置库套用、
// 主机 ICMP 扫描、网络诊断、公共 DNS 测速、实时流量趋势。
class NetManagerWidget : public QWidget {
    Q_OBJECT
public:
    explicit NetManagerWidget(QWidget* parent = nullptr);

protected:
    bool eventFilter(QObject* o, QEvent* e) override;
    void showEvent(QShowEvent* e) override;

private slots:
    void refreshAdapters();
    void selectAdapter(int row);
    void onMonitorTick();
    void onApply();
    void onApplyDnsOnly();
    void onSaveProfile();
    void onAddProfile();
    void onEditProfile();
    void onApplyProfile(int row);
    void onDeleteProfile(int row);
    void reloadProfiles();
    void onScanStart();
    void onBenchStart();
    void onRunCommand(const QString& key);
    void onStopDiagnostics();
    void onCopyDiagnostics();
    void onFillFastestDns();

private:
    void buildUi();
    QWidget* buildLeftPanel();
    QWidget* buildIpPage();
    QWidget* buildScanPage();
    QWidget* buildDiagPage();
    QWidget* buildDnsPage();

    treasure::AdapterInfo* currentAdapter();
    const treasure::AdapterInfo* currentAdapter() const;
    void reloadDetail();
    void reloadFormFromAdapter();
    void fillInfoGrid();
    QString currentTarget() const;  // 诊断 / ping 目标：网关或外网
    void applyWithPrivilege(const treasure::NetProfile& p);

    static void elideLabel(QLabel* l, const QString& full, int avail);
    void syncRowWidths();
    // 星标（常用置顶）
    void loadStars();
    void saveStars();
    void toggleStar(const QString& guid);
    // 启用 / 禁用当前选中网卡
    void toggleEnabled(const treasure::AdapterInfo& a);

    // 网卡快照（用于速率差分）
    struct OctetSnap { qint64 sent = 0; qint64 recv = 0; qint64 ms = 0; };
    QMap<QString, OctetSnap> lastOctets_;
    treasure::TrafficHistory history_{60};
    qint64 totalSent_ = 0;
    qint64 totalRecv_ = 0;
    qint64 monitorStartMs_ = 0;

    QList<treasure::AdapterInfo> adapters_;
    QList<treasure::NetProfile> profiles_;
    int currentRow_ = -1;
    bool v6View_ = false;

    // 左栏
    QLineEdit* searchEdit_ = nullptr;
    QPushButton* refreshBtn_ = nullptr;
    QListWidget* adapterList_ = nullptr;
    QLabel* countLabel_ = nullptr;
    QWidget* leftPanel_ = nullptr;
    QSet<QString> starred_;
    bool listedOnce_ = false;
    QLabel* txRateLabel_ = nullptr;
    QLabel* rxRateLabel_ = nullptr;
    QLabel* txTotalLabel_ = nullptr;
    QLabel* rxTotalLabel_ = nullptr;
    TrafficChart* txChart_ = nullptr;
    TrafficChart* rxChart_ = nullptr;
    QLabel* durationLabel_ = nullptr;
    QLabel* trafficStateLabel_ = nullptr;
    QTimer* monitorTimer_ = nullptr;

    // IP 配置页
    QTabWidget* tabs_ = nullptr;
    QLabel* nameLabel_ = nullptr;
    QLabel* descLabel_ = nullptr;
    QPushButton* v4Btn_ = nullptr;
    QPushButton* v6Btn_ = nullptr;
    QMap<QString, QLabel*> infoValues_;
    QRadioButton* dhcpRadio_ = nullptr;
    QRadioButton* staticRadio_ = nullptr;
    QLineEdit* ipEdit_ = nullptr;
    QLineEdit* maskEdit_ = nullptr;
    QLineEdit* gwEdit_ = nullptr;
    QLineEdit* dns1Edit_ = nullptr;
    QLineEdit* dns2Edit_ = nullptr;
    QLineEdit* onlyDns1Edit_ = nullptr;
    QLineEdit* onlyDns2Edit_ = nullptr;
    QListWidget* profileList_ = nullptr;

    // 主机扫描页
    QLineEdit* segmentEdit_ = nullptr;
    QLineEdit* hostSearchEdit_ = nullptr;
    QCheckBox* onlineOnlyCheck_ = nullptr;
    QPushButton* scanBtn_ = nullptr;
    QTableWidget* hostTable_ = nullptr;
    QFutureWatcher<QList<treasure::ScannedHost>>* scanWatcher_ = nullptr;
    std::atomic<bool> scanCancel_{false};
    QTimer* rescanTimer_ = nullptr;
    QMap<QString, treasure::ScannedHost> hostHistory_;

    // 诊断页
    QLineEdit* diagTargetEdit_ = nullptr;
    QPlainTextEdit* diagOutput_ = nullptr;
    QPushButton* diagStopBtn_ = nullptr;
    QObject* runner_ = nullptr;
    void appendHighlighted(const QString& line);

    // DNS 测速页
    QTableWidget* dnsTable_ = nullptr;
    QCheckBox* tcpCheck_ = nullptr;
    QCheckBox* coldCheck_ = nullptr;
    QPushButton* benchBtn_ = nullptr;
    QFutureWatcher<QList<treasure::DnsResult>>* benchWatcher_ = nullptr;
    QList<treasure::DnsResult> dnsResults_;
};

} // namespace dc
