#pragma once
#include <QHash>
#include <QWidget>
#include "treasure/antirevoke.h"

class QLabel;
class QPushButton;
class QDialog;
class QGridLayout;
class QNetworkAccessManager;
class QNetworkReply;

namespace dc {

class AntiRevokeWidget;

// 百宝箱主页：功能卡片墙 + 点击卡片弹出功能弹窗。
// 补丁信息的获取 / 缓存 / 解析集中在本面板，功能主体在各自组件内。
class TreasurePanel : public QWidget {
    Q_OBJECT
public:
    explicit TreasurePanel(QWidget* parent = nullptr);

    void refreshPatchInfo(bool forceNetwork);

protected:
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onFetchFinished();
    void onEvalFinished();

private:
    using EvalMap = QHash<QString, treasure::AppEval>;

    // 功能卡片描述（新增功能在此登记）
    struct FeatureCard {
        QString key;
        QString title;
        QString desc;
        QString icon;   // qrc 路径（白色描边 SVG，按主题色染色）
        QString badge;  // 角标（可空）
    };

    void buildUi();
    void relayoutCards();             // 按当前宽度重排列卡片
    QWidget* buildFeatureCard(const FeatureCard& feature);
    void openFeature(const QString& key);
    QWidget* createFeatureWidget(const QString& key, QWidget* parent);

    void startFetch(int mirrorIndex);
    void evaluateAll();               // 后台评估，刷新卡片角标
    void updateCardStatuses();

    treasure::PatchCatalog catalog_;
    EvalMap evals_;
    bool evaluating_ = false;

    QGridLayout* grid_ = nullptr;
    QWidget* gridHost_ = nullptr;
    QList<QPair<QString, QWidget*>> cards_;     // key → 卡片
    QHash<QString, QLabel*> cardStatuses_;      // key → 状态标签
    QHash<QString, QDialog*> openDialogs_;      // key → 已打开弹窗（复用）

    QLabel* patchStatus_ = nullptr;
    QNetworkAccessManager* nam_ = nullptr;
    QNetworkReply* currentReply_ = nullptr;
    int mirrorIndex_ = 0;
    bool pendingRestart_ = false;
};

} // namespace dc
