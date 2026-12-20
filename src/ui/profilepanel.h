#pragma once
#include <QWidget>

class QTableView;
class QPushButton;
class QLabel;
class QWidget;

namespace dc {

class ResultModel;
struct ResultItem;

// 个人资料面板：集中展示受保护数据（书签 / 密码库 / Cookie / 聊天记录 /
// 工作文档）。该面板不提供一键清理，条目永不进入自动清理流程；仅支持
// 查看、定位、打开、复制路径、手动删除与导出清单。
class ProfilePanel : public QWidget {
    Q_OBJECT
public:
    explicit ProfilePanel(QWidget* parent = nullptr);

private slots:
    void onRefresh();
    void onLocate();
    void onOpen();
    void onCopyPath();
    void onRemoveSelected();
    void onExport();

private:
    void buildUi();
    void updateEmptyState();
    QList<ResultItem> selectedItems() const;

    ResultModel* model_   = nullptr;
    QTableView*  table_   = nullptr;
    QLabel*      hint_    = nullptr;
    QWidget*     emptyState_ = nullptr;

    QPushButton* btnRefresh_ = nullptr;
    QPushButton* btnLocate_ = nullptr;
    QPushButton* btnOpen_   = nullptr;
    QPushButton* btnCopy_   = nullptr;
    QPushButton* btnRemove_ = nullptr;
    QPushButton* btnExport_ = nullptr;
};

} // namespace dc
