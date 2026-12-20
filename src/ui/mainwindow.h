#pragma once
#include <QMainWindow>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QPoint>
#include <QRect>
#include <QFutureWatcher>
#include <atomic>
#include "resultitem.h"
#include "animatedprogressbar.h"
#include "progressring.h"
#include "theme.h"

class QCheckBox;
class QPushButton;
class QLabel;
class QTableView;
class QComboBox;
class QLineEdit;
class QTimer;
class QListWidget;
class QStackedWidget;
class QFrame;
class QMouseEvent;
class QEvent;
class QSystemTrayIcon;
class QMenu;
class QAction;

namespace dc {

class FloatingWidget;
namespace treasure { class UpdateChecker; }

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
    void onSafeClean();
    void onSelectAll(int state);
    void onSelectAllSub(int state);
    void onKillProcess();
    void onDisableStartup();
    void onGuardPoll();
    void onRefreshProcess();
    void onNavChanged(int row);
    void onTrayAboutToShow();
    void showFromTray();
    void onToggleFloating();
    void onCheckUpdate();
    void onToggleAutoStart(bool on);

private:
    void buildUi();
    QWidget* buildCleanPage();
    QWidget* buildProcessPage();
    QWidget* buildSettingsPage();
    // 延迟构建第 row 个独立面板（软件/检索/资料/百宝箱/设置），首次切到该页时才实例化
    void ensureLazyPage(int row);
    void refreshSummary();
    void refreshHeroMeta();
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
    // 点击行后切换该行勾选状态；idx 为被点击的任意列
    void toggleCheck(ResultModel* model, const QModelIndex& idx);

protected:
    void mousePressEvent(QMouseEvent* ev) override;
    void mouseMoveEvent(QMouseEvent* ev) override;
    void mouseReleaseEvent(QMouseEvent* ev) override;
    void mouseDoubleClickEvent(QMouseEvent* ev) override;
    bool eventFilter(QObject* obj, QEvent* ev) override;
    void closeEvent(QCloseEvent* ev) override;

private:
    // 命中检测：根据指针位置判断属于哪条边缘/角（返回 Qt::Edge 位掩码）
    int  edgeAt(const QPoint& pos) const;
    // 根据命中边缘更新鼠标指针样式（可同时作用于目标子控件，避免被子控件光标覆盖）
    void updateResizeCursor(int edges, QWidget* target = nullptr);
    // 按下边缘后拖动调整窗口大小
    void doResize(const QPoint& globalPos);
    // 从事件里取指针相对主窗口的位置
    QPoint windowPos(QObject* obj, QMouseEvent* ev) const;
    // 在窗口层处理一次边缘缩放鼠标事件（press/move/release/hover），返回是否已消费
    bool handleResizeEvent(QObject* obj, QMouseEvent* ev);
    // 递归给子树所有控件安装事件过滤器
    void installEventFilterOnSubtree(QObject* root);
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
    AnimatedProgressBar* progressProc_ = nullptr;
    ProgressRing* ring_ = nullptr;
    QFutureWatcher<void>* watcherProc_ = nullptr;
    QLabel* statusLabel       = nullptr;
    QLabel* summaryLabel       = nullptr;
    QLabel* sysInfoLabel       = nullptr;
    QLabel* heroSub_           = nullptr;
    QLabel* heroSummary_       = nullptr;
    QLabel* heroLastScan_      = nullptr;
    QLabel* heroGuard_         = nullptr;
    QTableView* tableFile_    = nullptr;
    QTableView* tableProc_    = nullptr;
    PieChartWidget* pie_      = nullptr;
    QComboBox* comboDim      = nullptr;
    QComboBox* comboDrive     = nullptr;
    QComboBox* comboRisk      = nullptr;
    QComboBox* comboSort      = nullptr;
    QLineEdit* searchEdit_    = nullptr;
    QPushButton* btnSafeClean = nullptr;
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
    FloatingWidget* floating_ = nullptr;
    treasure::UpdateChecker* checker_ = nullptr;
    QAction* actAutoStart_ = nullptr;
    QAction* actFloating_ = nullptr;

    bool scanning_ = false;
    std::atomic<bool> scanCancel_{false};
    std::atomic<int> scanDone_{0};
    int scanTotal_ = 0;
    QStringList monitorLog_;

    // 无边框边缘缩放状态
    int  resizeEdges_ = 0;        // 当前命中的 Qt::Edge 位掩码
    QRect resizeStartGeom_;       // 按下瞬间的窗口几何
    QPoint resizeStartGlobal_;    // 按下瞬间的全局指针位置
    bool  resizing_ = false;
};

} // namespace dc
