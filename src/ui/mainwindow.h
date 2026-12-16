#pragma once
#include <QMainWindow>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QPoint>
#include <QFutureWatcher>
#include <atomic>
#include "resultitem.h"
#include "animatedprogressbar.h"
#include "theme.h"

class QCheckBox;
class QPushButton;
class QLabel;
class QTableView;
class QComboBox;
class QTimer;
class QListWidget;
class QStackedWidget;
class QFrame;
class QMouseEvent;
class QSystemTrayIcon;
class QMenu;

namespace dc {

class ResultModel;
class PieChartWidget;
class ProfilePanel;
class TreasurePanel;
class SearchPanel;
class AppPanel;
class AppearancePanel;
class BackgroundWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

signals:
    // 后台扫描进度（0..100），跨线程经 QueuedConnection 投递到进度条
    void progressChanged(int value);

private slots:
    void onScan();
    void onClean();
    void onSelectAll(int state);
    void onSelectAllSub(int state);
    void onKillProcess();
    void onDisableStartup();
    void onGuardPoll();
    void onRefreshProcess();
    void onNavChanged(int row);
    void onTrayAboutToShow();
    void showFromTray();

private:
    void buildUi();
    QWidget* buildCleanPage();
    QWidget* buildProcessPage();
    QWidget* buildSettingsPage();
    void refreshSummary();
    void refreshChart();
    void refreshDriveCombo();
    void updateEmptyState();
    void updateProcessEmptyState();
    QSet<SubCategory> enabledSubs() const;
    QString selectedDrive() const;
    QStringList rootsForSelectedDrive() const;
    void appendLog(const QString& message);
    void buildTray();
    void refreshTrayMenu();

protected:
    void mousePressEvent(QMouseEvent* ev) override;
    void mouseMoveEvent(QMouseEvent* ev) override;
    void mouseReleaseEvent(QMouseEvent* ev) override;
    void mouseDoubleClickEvent(QMouseEvent* ev) override;

private:
    // 为卡片挂柔和投影（QSS 不支持 box-shadow，统一用图形特效实现浮起感）。
    void attachCardShadow(QWidget* root);
    // 判断按下位置是否位于可拖动手柄（标题栏 / 品牌区），按钮除外
    bool isDragHandle(QWidget* w) const;

    QHash<SubCategory, QCheckBox*> subChecks_;

    // 电脑清理页
    QPushButton* btnScan      = nullptr;
    QPushButton* btnClean     = nullptr;
    QPushButton* btnSelectAll = nullptr;
    QPushButton* btnSelectAllSub = nullptr;
    QPushButton* btnHistory_  = nullptr;
    QPushButton* btnKill      = nullptr;
    QPushButton* btnDisable   = nullptr;
    QPushButton* btnRefreshProc_ = nullptr;
    QCheckBox*   chkGuard     = nullptr;
    QTimer*      guardTimer    = nullptr;
    AnimatedProgressBar* progress    = nullptr;
    AnimatedProgressBar* progressProc_ = nullptr;
    QFutureWatcher<void>* watcherProc_ = nullptr;
    QLabel* statusLabel       = nullptr;
    QLabel* summaryLabel       = nullptr;
    QLabel* sysInfoLabel       = nullptr;
    QTableView* tableFile_    = nullptr;
    QTableView* tableProc_    = nullptr;
    PieChartWidget* pie_      = nullptr;
    QComboBox* comboDim      = nullptr;
    QComboBox* comboDrive     = nullptr;
    QWidget*   emptyState_    = nullptr;
    QWidget*   procEmptyState_ = nullptr;

    ResultModel* modelFile_ = nullptr;
    ResultModel* modelProc_ = nullptr;
    ProfilePanel* profilePanel_ = nullptr;
    TreasurePanel* treasurePanel_ = nullptr;
    SearchPanel* searchPanel_ = nullptr;
    AppPanel* appPanel_ = nullptr;
    AppearancePanel* appearancePanel_ = nullptr;

    ThemeConfig config_;

    // 侧栏导航 + 内容堆叠
    QListWidget* nav_   = nullptr;
    QStackedWidget* stack_ = nullptr;
    BackgroundWidget* background_ = nullptr;

    // 无边框自定义标题栏
    QFrame* titleBar_  = nullptr;
    QPushButton* btnMin_   = nullptr;
    QPushButton* btnMax_   = nullptr;
    QPushButton* btnClose_ = nullptr;
    QPoint dragPos_;
    bool dragActive_ = false;

    // 系统托盘
    QSystemTrayIcon* trayIcon_ = nullptr;
    QMenu* trayMenu_ = nullptr;

    bool scanning_ = false;
    std::atomic<int> scanDone_{0};
    int scanTotal_ = 0;
    QStringList monitorLog_;
};

} // namespace dc
