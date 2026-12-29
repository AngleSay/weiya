#pragma once
#include <QMainWindow>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QPoint>
#include <QRect>
#include <QFutureWatcher>
#include <QSpinBox>
#include <atomic>
#include <QThread>
#include "resultitem.h"
#include "common/dirsnapshot.h"
#include "cleaner/cleaner.h"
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
class QHBoxLayout;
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
class MetricMiniChart;
class TreemapWidget;
class MetricsSampler;
class ProcessTreePanel;
class HistoryTrendChart;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

signals:
    // 后台扫描进度（0..100），跨线程经 QueuedConnection 投递到进度条
    void progressChanged(int value);
    // 后台扫描完成：由扫描线程经队列连接回到 UI 线程处理结果
    void scanFinished(QList<ResultItem> items);
    // 后台清理进度：已处理 / 总数 / 当前路径
    void cleanProgress(int done, int total, QString current);
    // 后台清理完成：报告 + 原条目 + 清理前可用空间 + 是否安全清理
    void cleanDone(CleanReport report, QList<ResultItem> items, qint64 beforeFree, bool safeOnly);

private slots:
    void onScan();
    void onClean();
    void onSafeClean();
    void onRecommend();   // 智能推荐选区：勾选 Safe 档并展示可释放量
    void onSelectAll(int state);
    void onSelectAllSub(int state);
    void onKillProcess();
    void onDisableStartup();
    void onGuardPoll();
    void onAutoMainTick();
    void onRefreshProcess();
    void onNavChanged(int row);
    void onTrayAboutToShow();
    void showFromTray();
    void onToggleFloating();
    void onCheckUpdate();
    void onToggleAutoStart(bool on);

private:
    void buildUi();
    void buildToast();
    QWidget* buildCleanPage();
    QWidget* buildProcessPage();
    QWidget* buildSettingsPage();
    // 延迟构建第 row 个独立面板（软件/检索/资料/百宝箱/设置），首次切到该页时才实例化
    void ensureLazyPage(int row);
    void refreshSummary();
    void setupAutoMainTimer();
    void refreshHeroMeta();
    void refreshOverview();   // 健康分 + 三笔账（条数/体量）刷新
    // 清理结果复盘弹窗：回收空间 / 磁盘可用空间变化 / 成功失败明细。
    void showCleanupReview(const CleanReport& report, const QList<ResultItem>& items,
                           qint64 beforeFreeBytes);
    // 后台启动清理（独立线程，避免阻塞 UI）；完成后经 cleanDone 回主线程收尾。
    void startClean(QList<ResultItem> items, qint64 beforeFree, bool safeOnly);
    void onCleanDone(CleanReport report, QList<ResultItem> items, qint64 beforeFree, bool safeOnly);
    void refreshChart();
    void refreshDriveCombo();
    void updateEmptyState();
    void restoreScanUi();   // 切回清理页时按 scanning_ / scanProgress_ 还原进度环与按钮态
    void updateProcessEmptyState();
    QSet<SubCategory> enabledSubs() const;
    QString selectedDrive() const;
    QStringList rootsForSelectedDrive() const;
    void appendLog(const QString& message);
    void showToast(const QString& message, bool ok = true);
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
    // 子控件事件过滤器里接管拖动手柄按下，返回是否已启动拖动
    bool startDragFromEvent(QObject* obj, QMouseEvent* ev);
    // 拖动进行中路由移动 / 释放事件
    bool routeDragEvent(QObject* obj, QMouseEvent* ev);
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
    QPushButton* btnReport_   = nullptr;
    QPushButton* btnKill      = nullptr;
    QPushButton* btnDisable   = nullptr;
    QPushButton* btnRefreshProc_ = nullptr;
    QCheckBox*   chkGuard     = nullptr;
    QTimer*      guardTimer    = nullptr;
    // 定时空闲自动维护：仅清 Safe 档可再生缓存，间隔/白名单可配。
    QTimer*      autoMainTimer_ = nullptr;
    QCheckBox*   chkAutoMain_  = nullptr;
    QSpinBox*    spinAutoMain_  = nullptr;
    AnimatedProgressBar* progressProc_ = nullptr;
    AnimatedProgressBar* cleanProgress_ = nullptr;
    QLabel* cleanStatus_ = nullptr;
    bool cleaning_ = false;
    QThread* cleanThread_ = nullptr;
    ProgressRing* ring_ = nullptr;
    QFutureWatcher<void>* watcherProc_ = nullptr;
    QLabel* statusLabel       = nullptr;
    QLabel* summaryLabel       = nullptr;
    QLabel* sysInfoLabel       = nullptr;
    QLabel* heroSub_           = nullptr;
    QLabel* heroSummary_       = nullptr;
    QLabel* heroLastScan_      = nullptr;
    QLabel* heroGuard_         = nullptr;
    // 三笔账概览卡：可释放 / 待确认 / 受保护
    QLabel* cardReleaseCount_  = nullptr;
    QLabel* cardReleaseSize_   = nullptr;
    QLabel* cardCautionCount_  = nullptr;
    QLabel* cardCautionSize_   = nullptr;
    QLabel* cardLockedCount_   = nullptr;
    QLabel* cardLockedSize_    = nullptr;
    // 首页设备状态卡：CPU / 内存 / 磁盘 / 网络（读数 + 副标 + 迷你曲线）
    QLabel* metricCpuValue_    = nullptr; QLabel* metricCpuSub_    = nullptr; MetricMiniChart* metricCpuChart_ = nullptr;
    QLabel* metricMemValue_    = nullptr; QLabel* metricMemSub_    = nullptr; MetricMiniChart* metricMemChart_ = nullptr;
    QLabel* metricDiskValue_    = nullptr; QLabel* metricDiskSub_  = nullptr; MetricMiniChart* metricDiskChart_ = nullptr;
    QLabel* metricNetValue_    = nullptr; QLabel* metricNetSub_    = nullptr; MetricMiniChart* metricNetChart_ = nullptr;
    MetricsSampler* sampler_    = nullptr;
    QTimer* metricTimer_        = nullptr;
    HistoryTrendChart* trendChart_ = nullptr;
    void refreshTrendChart();
    // 结果表行操作：打开所在目录 / 复制路径 / 反馈标记（右键上下文菜单）。
    void onFileContextMenu(const QPoint& pos);
    // 应用内快捷键 + 全局热键（显示主窗口 / 扫描 / 安全清理）。
    void setupShortcuts();
    bool nativeEvent(const QByteArray& eventType, void* message, qintptr* result) override;
    QList<qreal> histCpu_, histMem_, histDisk_, histNet_;
    void refreshMetrics();
    // 深清理分组药丸行：随可见集刷新各组预估大小 / 条数。
    QHBoxLayout* groupRow_ = nullptr;
    QList<QLabel*> groupBadges_;
    void refreshGroupBadges();
    QList<DirChange> lastDirChanges_;
    QPushButton* btnDirChange_ = nullptr;
    QTableView* tableFile_    = nullptr;
    QTableView* tableProc_    = nullptr;
    QStackedWidget* procStack_ = nullptr;
    ProcessTreePanel* procTreePanel_ = nullptr;
    QPushButton* btnProcList_  = nullptr;
    QPushButton* btnProcTree_  = nullptr;
    PieChartWidget* pie_      = nullptr;
    TreemapWidget*  treemap_  = nullptr;
    QStackedWidget* chartStack_ = nullptr;
    QPushButton* btnChartMode_ = nullptr;
    bool chartAsTree_ = false;
    QComboBox* comboDim      = nullptr;
    QComboBox* comboDrive     = nullptr;
    QComboBox* comboRisk      = nullptr;
    QComboBox* comboSort      = nullptr;
    QLineEdit* searchEdit_    = nullptr;
    QPushButton* btnSafeClean = nullptr;
    QPushButton* btnRecommend = nullptr;
    QWidget*   emptyState_    = nullptr;
    QWidget*   procEmptyState_ = nullptr;
    // 操作结果浮条（toast）：短时提示成功 / 失败 / 释放量，自动淡出
    QLabel* toast_ = nullptr;
    QTimer* toastTimer_ = nullptr;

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
    // 拖动起止时间戳：用于区分「按住拖动」与「误触按下」
    qint64 dragPressMs_ = 0;

    // 系统托盘
    QSystemTrayIcon* trayIcon_ = nullptr;
    QMenu* trayMenu_ = nullptr;
    int globalHotkeyId_ = 0;
    FloatingWidget* floating_ = nullptr;
    treasure::UpdateChecker* checker_ = nullptr;
    QAction* actAutoStart_ = nullptr;
    QAction* actFloating_ = nullptr;

    bool scanning_ = false;
    std::atomic<bool> scanCancel_{false};
    std::atomic<int> scanDone_{0};
    int scanTotal_ = 0;
    QMutex outMutex_;  // 并行扫描器合并结果时互斥写入 out
    // 后台扫描线程：独立 QThread 承载扫描器，避免依赖线程池；切页不会暂停或回收。
    QThread* scanThread_ = nullptr;
    // 后台扫描最近一次进度（0..100）与状态文案：切走页面再返回清理页时据此还原进度环，
    // 避免后台仍在跑、界面却停在旧进度 / 空态造成「卡住不动」的观感。
    int scanProgress_ = 0;
    QString scanStatusText_;
    QStringList monitorLog_;

    // 无边框边缘缩放状态
    int  resizeEdges_ = 0;        // 当前命中的 Qt::Edge 位掩码
    QRect resizeStartGeom_;       // 按下瞬间的窗口几何
    QPoint resizeStartGlobal_;    // 按下瞬间的全局指针位置
    bool  resizing_ = false;
};

} // namespace dc
