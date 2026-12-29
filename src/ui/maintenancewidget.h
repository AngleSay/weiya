#pragma once
#include <QList>
#include <QWidget>

class QLabel;
class QPushButton;
class QProcess;

namespace dc {

// 系统维护面板：一组经过验证的系统修复 / 刷新动作（刷新 DNS、重建图标缓存、重启资源管理器等），
// 命令在后台 QProcess 执行，完成后在状态位反馈成功 / 失败。由 TreasurePanel 放入功能弹窗。
class MaintenanceWidget : public QWidget {
    Q_OBJECT
public:
    explicit MaintenanceWidget(QWidget* parent = nullptr);

private:
    struct Action {
        QString   title;
        QString   desc;
        QString   command;     // cmd /c 执行的命令串
        QString   okText;
        QLabel*   state  = nullptr;
        QPushButton* btn = nullptr;
        QProcess* proc   = nullptr;
    };
    QList<Action> actions_;
    void buildUi();
    void runAction(Action& a);
};

} // namespace dc
