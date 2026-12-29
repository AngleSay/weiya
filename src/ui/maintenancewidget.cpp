#include "maintenancewidget.h"
#include "theme.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QProcess>
#include <QFrame>

namespace dc {

MaintenanceWidget::MaintenanceWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void MaintenanceWidget::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* intro = new QLabel(
        "一键执行经过验证的系统维护动作；命令在后台运行，完成后在右侧反馈结果。", this);
    intro->setObjectName("secondary");
    intro->setWordWrap(true);
    root->addWidget(intro);

    auto addAction = [this, root](const QString& title, const QString& desc,
                            const QString& command, const QString& okText) {
        Action a;
        a.title = title;
        a.desc  = desc;
        a.command = command;
        a.okText  = okText;

        auto* card = new QFrame(this);
        card->setObjectName("card");
        auto* row = new QHBoxLayout(card);
        row->setContentsMargins(16, 14, 16, 14);
        row->setSpacing(12);

        auto* col = new QVBoxLayout;
        col->setSpacing(4);
        auto* titleLb = new QLabel(title, card);
        titleLb->setObjectName("heroSummary");
        auto* descLb = new QLabel(desc, card);
        descLb->setObjectName("secondary");
        descLb->setWordWrap(true);
        col->addWidget(titleLb);
        col->addWidget(descLb);

        a.btn = new QPushButton("执行", card);
        a.btn->setFixedHeight(34);
        a.state = new QLabel("", card);
        a.state->setObjectName("secondary");
        a.state->setMinimumWidth(120);
        a.state->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

        row->addLayout(col, 1);
        row->addWidget(a.state);
        row->addWidget(a.btn);
        root->addWidget(card);

        actions_ << a;
        const int idx = actions_.size() - 1;
        connect(a.btn, &QPushButton::clicked, this, [this, idx] { runAction(actions_[idx]); });
    };

    addAction("刷新 DNS 缓存", "清空本机 DNS 解析缓存，解决域名解析异常 / 打不开网站。",
              "ipconfig /flushdns", "DNS 缓存已刷新");
    addAction("重建图标缓存", "重建系统图标数据库，修复图标显示错乱 / 空白 / 旧图标残留。",
              "ie4uinit.exe -show", "图标缓存已重建");
    addAction("重启资源管理器", "重启 Windows 桌面与资源管理器，修复任务栏 / 桌面卡死。",
              "taskkill /f /im explorer.exe & start explorer.exe", "资源管理器已重启");

    root->addStretch(1);
}

void MaintenanceWidget::runAction(Action& a)
{
    if (a.proc && a.proc->state() == QProcess::Running) return;
    a.btn->setEnabled(false);
    a.state->setText("正在执行…");
    a.state->setStyleSheet(ThemeConfig::load().isLight()
        ? "color:#5A6B7B;" : "color:#8A9BA9;");

    a.proc = new QProcess(this);
    connect(a.proc, &QProcess::finished, this, [this, &a](int code, QProcess::ExitStatus) {
        a.btn->setEnabled(true);
        if (code == 0) {
            a.state->setText(a.okText);
            a.state->setStyleSheet("color:#34C759;");
        } else {
            a.state->setText("执行失败");
            a.state->setStyleSheet("color:#FF453A;");
        }
        a.proc->deleteLater();
        a.proc = nullptr;
    });
    connect(a.proc, &QProcess::errorOccurred, this, [this, &a] {
        a.btn->setEnabled(true);
        a.state->setText("无法启动");
        a.state->setStyleSheet("color:#FF453A;");
        if (a.proc) { a.proc->deleteLater(); a.proc = nullptr; }
    });
    a.proc->start("cmd.exe", {"/c", a.command});
}

} // namespace dc
