#pragma once
#include <QWidget>
#include "treasure/antirevoke.h"

class QLabel;
class QPushButton;
class QCheckBox;
class QTextBrowser;
class QVBoxLayout;
class QFrame;
class QNetworkAccessManager;
class QNetworkReply;

namespace dc {

// 百宝箱：特色工具集合。首个功能：QQ / 微信消息防撤回。
// 实现参考 RevokeMsgPatcher（GPLv3，特征数据来自其公开镜像），
// 本实现做了原子写入、备份清单、进程占用检查等加固。
class TreasurePanel : public QWidget {
    Q_OBJECT
public:
    explicit TreasurePanel(QWidget* parent = nullptr);

    // 刷新补丁信息（优先读本地缓存，再依次尝试多个镜像源）
    void refreshPatchInfo(bool forceNetwork);

private slots:
    void onFetchFinished();
    void onEvalFinished();

private:
    using EvalMap = QHash<QString, treasure::AppEval>;

    struct AppRow {
        QString appKey;
        QLabel* title = nullptr;      // 应用名 + 版本
        QLabel* status = nullptr;     // 状态 pill
        QLabel* path = nullptr;
        QList<QCheckBox*> categoryChecks;
        QPushButton* btnPatch = nullptr;
        QPushButton* btnRestore = nullptr;
        QPushButton* btnBrowse = nullptr;
        QFrame* card = nullptr;
    };

    void buildUi();
    void rebuildAppCards();           // 依据 catalog 动态生成应用卡片
    void evaluateAll();               // 后台线程评估各应用状态
    void startFetch(int mirrorIndex); // 从指定镜像源发起获取
    void installPatch(const QString& appKey);
    void restorePatch(const QString& appKey);
    void log(const QString& message);
    void setPatchInfoStatus(const QString& text);

    AppRow* rowFor(const QString& appKey);
    QString selectedCategories(const AppRow* row) const;
    QStringList selectedCategoryList(const AppRow* row) const;

    treasure::PatchCatalog catalog_;
    EvalMap evals_;                 // appKey → 最近评估（仅主线程访问）
    QList<AppRow*> rows_;
    bool evaluating_ = false;
    bool pendingRestart_ = false;   // 强制刷新时中止旧请求的标志

    QLabel* patchStatus_ = nullptr;
    QPushButton* btnRefreshInfo_ = nullptr;
    QTextBrowser* log_ = nullptr;
    QVBoxLayout* cardsLayout_ = nullptr;
    QWidget* cardsHost_ = nullptr;

    QNetworkAccessManager* nam_ = nullptr;
    QNetworkReply* currentReply_ = nullptr;
    int mirrorIndex_ = 0;
};

} // namespace dc
