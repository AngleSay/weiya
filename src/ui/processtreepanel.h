#pragma once
#include <QWidget>
#include "common/processinfo.h"

class QTreeWidget;
class QTreeWidgetItem;
class QTableWidget;
class QLabel;
class QPushButton;

namespace dc {

// 进程树视图：左侧父子层级树，右侧选中进程的详情（基本信息 / 模块 / 线程）。
// 只读展示，结束进程复用主窗口既有能力，本面板不直接终止进程。
class ProcessTreePanel : public QWidget {
    Q_OBJECT
public:
    explicit ProcessTreePanel(QWidget* parent = nullptr);

public slots:
    void refresh();

private slots:
    void onSelect(const QTreeWidgetItem* item);

private:
    void buildTree(const QList<ProcInfo>& procs);
    void showDetail(const ProcInfo& info);

    QTreeWidget* tree_     = nullptr;
    QLabel*      nameLab_   = nullptr;
    QLabel*      metaLab_   = nullptr;
    QLabel*      pathLab_   = nullptr;
    QTableWidget* modules_  = nullptr;
    QTableWidget* threads_  = nullptr;
    QPushButton*  btnRefresh_ = nullptr;
    QList<ProcInfo> procs_;
};

} // namespace dc
