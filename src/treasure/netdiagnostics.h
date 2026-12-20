#pragma once
#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;

namespace dc::treasure {

// 一条内置诊断命令
struct DiagnoseCommand {
    QString key;
    QString title;
    QString program;
    QStringList args;
    bool    mutating = false;  // 是否为改动类操作（如清空 DNS 缓存）
};

// 内置诊断命令目录
QList<DiagnoseCommand> diagnoseCommands();

// 异步执行一条诊断命令，输出逐行通过 lineReady 回传，避免阻塞界面。
class DiagnosticsRunner : public QObject {
    Q_OBJECT
public:
    explicit DiagnosticsRunner(QObject* parent = nullptr);

    bool running() const { return running_; }
    void start(const DiagnoseCommand& cmd, const QString& target);
    void stop();

signals:
    void lineReady(const QString& line);
    void finished(bool ok, const QString& tail);
    void started();

private slots:
    void onReadyRead();
    void onFinished(int code, int status);

private:
    QProcess* proc_ = nullptr;
    bool running_ = false;
    DiagnoseCommand cmd_;
};

} // namespace dc::treasure
