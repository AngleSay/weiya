#pragma once
#include <QWidget>
#include <QFuture>
#include "treasure/firewall.h"

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;

namespace dc {

// 后台查询打包结果，主线程回填
struct FwSnapshot {
    QList<treasure::FirewallProfileInfo> profiles;
    QList<treasure::PortRuleInfo> rules;
    treasure::RemoteAccessInfo rdp;
    bool prOk = false, rrOk = false, rdOk = false;
    QString prMsg, rrMsg, rdMsg;
};

// 防火墙与远程访问管理面板：
// 查看 / 开关防火墙配置文件、远程桌面被连接状态，枚举并启停入站端口规则、新增端口放行。
class FirewallWidget : public QWidget {
    Q_OBJECT
public:
    explicit FirewallWidget(QWidget* parent = nullptr);

private slots:
    void refresh();

private:
    void buildUi();
    void applySnapshot(const FwSnapshot& snap);
    void applyFirewallToggle(const QString& profile, bool enabled);
    void applyRemoteToggle(bool enabled);
    void applyRuleToggle(const QString& ruleName, bool enabled);
    void addRule();
    void openMstsc();
    void reportWrite(const QString& title, const treasure::ApplyResult& res);
    void showMessage(const QString& text, bool ok = true);

    QCheckBox* fwDomain_   = nullptr;
    QCheckBox* fwPrivate_  = nullptr;
    QCheckBox* fwPublic_   = nullptr;
    QCheckBox* rdpToggle_  = nullptr;
    QLabel*    rdpPortLabel_ = nullptr;
    QLabel*    hintLabel_  = nullptr;
    QTableWidget* rulesTable_ = nullptr;

    QLineEdit* ruleName_  = nullptr;
    QComboBox* ruleProto_ = nullptr;
    QLineEdit* rulePorts_ = nullptr;
    QPushButton* btnAdd_  = nullptr;
    QPushButton* btnRefresh_ = nullptr;
    QPushButton* btnMstsc_ = nullptr;

    bool refreshing_ = false;   // 刷新回填期间屏蔽 toggled 回调
    bool busy_ = false;          // 后台查询进行中，避免重复触发
    QFuture<void> concurrentFuture_;
};

} // namespace dc
