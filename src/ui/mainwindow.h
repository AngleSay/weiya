#pragma once
#include <QMainWindow>
#include <QHash>
#include <QSet>
#include <QStringList>
#include "resultitem.h"

class QCheckBox;
class QPushButton;
class QProgressBar;
class QLabel;
class QTableView;
class QComboBox;
class QTimer;
class QTabWidget;

namespace dc {

class ResultModel;
class PieChartWidget;
class ProfilePanel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onScan();
    void onClean();
    void onSelectAll(int state);
    void onKillProcess();
    void onDisableStartup();
    void onGuardPoll();

private:
    void buildUi();
    void refreshSummary();
    void refreshChart();
    void refreshDriveCombo();
    QSet<SubCategory> enabledSubs() const;
    QString selectedDrive() const;
    QStringList rootsForSelectedDrive() const;
    void appendLog(const QString& message);

    QHash<SubCategory, QCheckBox*> subChecks_;

    QPushButton* btnScan      = nullptr;
    QPushButton* btnClean     = nullptr;
    QPushButton* btnSelectAll = nullptr;
    QPushButton* btnKill      = nullptr;
    QPushButton* btnDisable   = nullptr;
    QCheckBox*   chkGuard      = nullptr;
    QTimer*      guardTimer    = nullptr;
    QProgressBar* progress    = nullptr;
    QLabel* statusLabel       = nullptr;
    QLabel* summaryLabel       = nullptr;
    QLabel* sysInfoLabel       = nullptr;
    QTableView* table         = nullptr;
    PieChartWidget* pie_      = nullptr;
    QComboBox* comboDim      = nullptr;
    QComboBox* comboDrive     = nullptr;

    ResultModel* model_ = nullptr;
    ProfilePanel* profilePanel_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    bool scanning_ = false;
    QStringList monitorLog_;
};

} // namespace dc
