#pragma once
#include <QHash>
#include <QWidget>
#include "treasure/antirevoke.h"

class QLabel;
class QPushButton;
class QCheckBox;
class QTextBrowser;
class QVBoxLayout;
class QFrame;

namespace dc {

// 百宝箱功能：QQ / 微信消息防撤回（含微信多开）。
// 功能主体以组件形式存在，由 TreasurePanel 在点击功能卡片时放入弹窗。
class AntiRevokeWidget : public QWidget {
    Q_OBJECT
public:
    explicit AntiRevokeWidget(QWidget* parent = nullptr);

    // 注入补丁目录并触发界面重建 + 状态评估
    void setCatalog(const treasure::PatchCatalog& catalog);

    // 当前各应用评估结果（面板用于刷新卡片角标）
    QHash<QString, treasure::AppEval> evals() const { return evals_; }

signals:
    void statusChanged();
    void requestRefreshPatch();   // 请求面板重新拉取补丁信息

private slots:
    void onEvalFinished();

private:
    using EvalMap = QHash<QString, treasure::AppEval>;

    struct AppRow {
        QString appKey;
        QLabel* title = nullptr;
        QLabel* status = nullptr;
        QLabel* path = nullptr;
        QList<QCheckBox*> categoryChecks;
        QPushButton* btnPatch = nullptr;
        QPushButton* btnRestore = nullptr;
        QPushButton* btnBrowse = nullptr;
        QFrame* card = nullptr;
    };

    void buildUi();
    void rebuildAppCards();
    void evaluateAll();

    void installPatch(const QString& appKey);
    void restorePatch(const QString& appKey);
    void log(const QString& message);
    void setPatchInfoStatus(const QString& text);

    AppRow* rowFor(const QString& appKey);
    QStringList selectedCategoryList(const AppRow* row) const;

    treasure::PatchCatalog catalog_;
    EvalMap evals_;
    QList<AppRow*> rows_;
    bool evaluating_ = false;

    QLabel* patchStatus_ = nullptr;
    QPushButton* btnRefreshInfo_ = nullptr;
    QTextBrowser* log_ = nullptr;
    QVBoxLayout* cardsLayout_ = nullptr;
    QWidget* cardsHost_ = nullptr;
};

} // namespace dc
