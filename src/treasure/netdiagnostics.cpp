#include "netdiagnostics.h"

#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>

namespace dc::treasure {

QList<DiagnoseCommand> diagnoseCommands()
{
    return {
        { QStringLiteral("ipconfig"), QStringLiteral("IP 配置 (ipconfig /all)"),
          QStringLiteral("ipconfig.exe"), { QStringLiteral("/all") }, false },
        { QStringLiteral("ping"), QStringLiteral("Ping 网关 / 外网"),
          QStringLiteral("ping.exe"), { QStringLiteral("-n"), QStringLiteral("4") }, false },
        { QStringLiteral("tracert"), QStringLiteral("路由追踪 (tracert)"),
          QStringLiteral("tracert.exe"), { }, false },
        { QStringLiteral("arp"), QStringLiteral("ARP 缓存 (arp -a)"),
          QStringLiteral("arp.exe"), { QStringLiteral("-a") }, false },
        { QStringLiteral("nslookup"), QStringLiteral("DNS 解析 (nslookup)"),
          QStringLiteral("nslookup.exe"), { }, false },
        { QStringLiteral("netstat"), QStringLiteral("连接表 (netstat -an)"),
          QStringLiteral("netstat.exe"), { QStringLiteral("-an") }, false },
        { QStringLiteral("route"), QStringLiteral("路由表 (route print)"),
          QStringLiteral("route.exe"), { QStringLiteral("print") }, false },
        { QStringLiteral("flushdns"), QStringLiteral("清空 DNS 缓存"),
          QStringLiteral("ipconfig.exe"), { QStringLiteral("/flushdns") }, true },
    };
}

DiagnosticsRunner::DiagnosticsRunner(QObject* parent) : QObject(parent) {}

void DiagnosticsRunner::start(const DiagnoseCommand& cmd, const QString& target)
{
    if (running_) stop();
    cmd_ = cmd;
    running_ = true;

    proc_ = new QProcess(this);
    proc_->setProgram(cmd.program);
    QStringList args = cmd.args;
    // 目标类命令把 target（网关 / 域名 / IP）追加到末尾
    if (!target.isEmpty() && (cmd.key == QStringLiteral("ping")
            || cmd.key == QStringLiteral("tracert") || cmd.key == QStringLiteral("nslookup"))) {
        args << target;
    }
    proc_->setArguments(args);

    connect(proc_, &QProcess::readyReadStandardOutput, this, &DiagnosticsRunner::onReadyRead);
    connect(proc_, &QProcess::readyReadStandardError, this, &DiagnosticsRunner::onReadyRead);
    connect(proc_, &QProcess::finished, this, &DiagnosticsRunner::onFinished);

    emit started();
    proc_->start();
}

void DiagnosticsRunner::stop()
{
    if (proc_) {
        proc_->disconnect(this);
        proc_->kill();
        proc_->waitForFinished(300);
        proc_->deleteLater();
        proc_ = nullptr;
    }
    running_ = false;
}

void DiagnosticsRunner::onReadyRead()
{
    if (!proc_) return;
    const QByteArray data = proc_->readAllStandardOutput() + proc_->readAllStandardError();
    const QString text = QString::fromLocal8Bit(data);
    const QStringList lines = text.split(QRegularExpression(QStringLiteral("\r?\n")), Qt::SkipEmptyParts);
    for (const QString& line : lines) emit lineReady(line);
}

void DiagnosticsRunner::onFinished(int code, int status)
{
    running_ = false;
    emit finished(status == QProcess::NormalExit && code == 0,
                 QStringLiteral("退出码 %1").arg(code));
}

} // namespace dc::treasure
