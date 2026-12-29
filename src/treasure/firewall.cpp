#include "firewall.h"

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#include <QSettings>
#endif

#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>
#include <QDir>
#include <QFile>

namespace dc::treasure {

namespace {

// 同步执行 netsh，返回退出码与输出（netsh 本机输出为 UTF-8）
int runNetsh(const QStringList& args, QString& out)
{
    QProcess proc;
    proc.setProgram(QStringLiteral("netsh.exe"));
    proc.setArguments(args);
    proc.start();
    proc.waitForFinished(8000);
    out = QString::fromUtf8(proc.readAllStandardOutput() + proc.readAllStandardError());
    return proc.exitCode();
}

// 命令是否因权限不足失败
bool isAccessDenied(int rc, const QString& out)
{
    const QString lower = out.toLower();
    return rc == 5 || lower.contains(QStringLiteral("拒绝访问"))
        || lower.contains(QStringLiteral("access denied"))
        || lower.contains(QStringLiteral(" elevation"));
}

// 写提权临时批处理并以 runas 执行
bool runElevated(const QStringList& batLines, ApplyResult& res)
{
#ifdef _WIN32
    const QString dir = QDir::homePath()
        + QStringLiteral("/AppData/Roaming/WeiYa/firewall");
    QDir().mkpath(dir);
    const QString bat = dir + QStringLiteral("/apply-firewall.bat");

    QFile f(bat);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QStringList lines = batLines;
        if (!lines.isEmpty()) lines.insert(1, QStringLiteral("chcp 65001 >nul"));
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        ts << lines.join(QStringLiteral("\r\n"));
        f.close();
    }

    const std::wstring exe = L"cmd.exe";
    const std::wstring args = (QStringLiteral("/C \"") + bat + QStringLiteral("\"")).toStdWString();
    HINSTANCE h = ShellExecuteW(nullptr, L"runas", exe.c_str(), args.c_str(), nullptr, SW_HIDE);
    if (reinterpret_cast<qintptr>(h) > 32) {
        res.ok = true;
        res.message = QStringLiteral("已发起提权操作（UAC 确认后生效）");
        return true;
    }
    res.needAdmin = true;
    res.message = QStringLiteral("提权被取消或失败，错误码 %1").arg(reinterpret_cast<qintptr>(h));
    return false;
#else
    res.message = QStringLiteral("当前平台不支持写回");
    return false;
#endif
}

QString netshQuote(const QString& s)
{
    return QStringLiteral("\"%1\"").arg(s);
}

} // namespace

// ---------------- 读取：防火墙配置文件 ----------------
ApplyResult readFirewallProfiles(QList<FirewallProfileInfo>& out)
{
    out.clear();
    ApplyResult res;
    QString outText;
    const int rc = runNetsh({ QStringLiteral("advfirewall"), QStringLiteral("show"),
                              QStringLiteral("allprofiles"), QStringLiteral("state") }, outText);
    if (rc != 0) {
        res.message = outText.trimmed().isEmpty()
            ? QStringLiteral("命令退出码 %1").arg(rc) : outText.trimmed();
        return res;
    }

    const QHash<QString, QString> labels = {
        { "Domain",   QStringLiteral("域网络") },
        { "Private",  QStringLiteral("专用网络") },
        { "Public",   QStringLiteral("公用网络") },
    };
    QString cur;
    for (const QString& line : outText.split(QRegularExpression(QStringLiteral("[\r\n]")))) {
        const QString t = line.trimmed();
        if (t.contains(QStringLiteral("专用"), Qt::CaseInsensitive)
            || t.contains("Private", Qt::CaseInsensitive)) cur = QStringLiteral("Private");
        else if (t.contains(QStringLiteral("公用"), Qt::CaseInsensitive)
            || t.contains("Public", Qt::CaseInsensitive)) cur = QStringLiteral("Public");
        else if (t.contains(QStringLiteral("域"), Qt::CaseInsensitive)
            || t.contains("Domain", Qt::CaseInsensitive)) cur = QStringLiteral("Domain");
        else if (t.startsWith(QStringLiteral("状态"), Qt::CaseInsensitive)
            || t.startsWith("State", Qt::CaseInsensitive)) {
            // 该行无冒号，形如 "状态    启用"，去掉前缀后取剩余值
            QString v = t;
            if (v.startsWith(QStringLiteral("状态"), Qt::CaseInsensitive)) v = v.mid(2);
            else v = v.mid(5);
            v = v.trimmed();
            FirewallProfileInfo info;
            info.profile = cur;
            info.label = labels.value(cur, cur);
            info.enabled = v.compare(QStringLiteral("ON"), Qt::CaseInsensitive) == 0
                || v == QStringLiteral("启用") || v == QStringLiteral("开");
            out << info;
        }
    }
    res.ok = true;
    return res;
}

// ---------------- 读取：远程桌面 ----------------
ApplyResult readRemoteAccess(RemoteAccessInfo& out)
{
    ApplyResult res;
#ifdef _WIN32
    QSettings ts(QStringLiteral("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\Terminal Server"),
                 QSettings::Registry64Format);
    const int deny = ts.value(QStringLiteral("fDenyTSConnections"), 1).toInt();
    out.allowRdp = (deny == 0);

    QSettings winSt(QStringLiteral("HKEY_LOCAL_MACHINE\\SYSTEM\\CurrentControlSet\\Control\\"
                                   "Terminal Server\\WinStations\\RDP-Tcp"),
                    QSettings::Registry64Format);
    const int port = winSt.value(QStringLiteral("PortNumber"), 3389).toInt();
    out.rdpPort = port > 0 ? port : 3389;
    res.ok = true;
#else
    res.message = QStringLiteral("当前平台不支持读取");
#endif
    return res;
}

// ---------------- 读取：入站端口规则 ----------------
ApplyResult readPortRules(QList<PortRuleInfo>& out)
{
    out.clear();
    ApplyResult res;
    QString outText;
    const int rc = runNetsh({ QStringLiteral("advfirewall"), QStringLiteral("firewall"),
                              QStringLiteral("show"), QStringLiteral("rule"),
                              QStringLiteral("name=all"), QStringLiteral("dir=in") }, outText);
    if (rc != 0) {
        res.message = outText.trimmed().isEmpty()
            ? QStringLiteral("命令退出码 %1").arg(rc) : outText.trimmed();
        return res;
    }

    const QRegularExpression portRe(QStringLiteral("^\\d+(-\\d+)?(,\\s*\\d+(-\\d+)?)*$"));
    PortRuleInfo cur;
    auto flush = [&]() {
        if (cur.name.isEmpty()) return;
        const bool isTcpUdp = cur.protocol.compare("TCP", Qt::CaseInsensitive) == 0
                            || cur.protocol.compare("UDP", Qt::CaseInsensitive) == 0;
        if (isTcpUdp && portRe.match(cur.ports).hasMatch()) out << cur;
    };

    for (const QString& line : outText.split(QRegularExpression(QStringLiteral("[\r\n]")))) {
        const QString t = line.trimmed();
        const QString key = t.section(QChar(':'), 0, 0).trimmed();
        const QString val = t.section(QChar(':'), 1).trimmed();
        const bool isName = key.compare("Rule Name", Qt::CaseInsensitive) == 0
            || key == QStringLiteral("规则名称");
        const bool isEnabled = key.compare("Enabled", Qt::CaseInsensitive) == 0
            || key == QStringLiteral("已启用");
        const bool isProto = key.compare("Protocol", Qt::CaseInsensitive) == 0
            || key == QStringLiteral("协议");
        const bool isPort = key.compare("LocalPort", Qt::CaseInsensitive) == 0
            || key == QStringLiteral("本地端口");
        const bool isProfile = key.compare("Profiles", Qt::CaseInsensitive) == 0
            || key == QStringLiteral("配置文件");
        if (isName) {
            flush();
            cur = PortRuleInfo();
            cur.direction = QStringLiteral("Inbound");
            cur.name = val;
        } else if (isEnabled) {
            cur.enabled = val.compare(QStringLiteral("Yes"), Qt::CaseInsensitive) == 0
                || val == QStringLiteral("是");
        } else if (isProto) {
            cur.protocol = val;
        } else if (isPort) {
            cur.ports = val;
        } else if (isProfile) {
            cur.profile = val;
        }
    }
    flush();
    res.ok = true;
    return res;
}

// ---------------- 写回：防火墙配置文件 ----------------
ApplyResult setFirewallProfile(const QString& profile, bool enabled)
{
    ApplyResult res;
    const QStringList args = {
        QStringLiteral("advfirewall"), QStringLiteral("set"),
        profile, QStringLiteral("state"),
        enabled ? QStringLiteral("on") : QStringLiteral("off")
    };
    QString out;
    const int rc = runNetsh(args, out);
    if (rc != 0) {
        res.needAdmin = isAccessDenied(rc, out);
        res.message = out.trimmed().isEmpty() ? QStringLiteral("命令退出码 %1").arg(rc) : out.trimmed();
        return res;
    }
    res.ok = true;
    res.message = enabled ? QStringLiteral("已开启 %1 防火墙").arg(profile)
                          : QStringLiteral("已关闭 %1 防火墙").arg(profile);
    return res;
}

ApplyResult setFirewallProfileElevated(const QString& profile, bool enabled)
{
    ApplyResult res;
    const QStringList bat = {
        QStringLiteral("@echo off"),
        QStringLiteral("netsh advfirewall set %1 state %2")
            .arg(profile, enabled ? QStringLiteral("on") : QStringLiteral("off"))
    };
    runElevated(bat, res);
    return res;
}

// ---------------- 写回：远程桌面 ----------------
ApplyResult setRemoteAccess(bool enabled)
{
    ApplyResult res;
#ifdef _WIN32
    const QString regPath = QStringLiteral("HKLM\\SYSTEM\\CurrentControlSet\\Control\\Terminal Server");
    const QStringList args = {
        QStringLiteral("reg"), QStringLiteral("add"),
        QStringLiteral("\"%1\"").arg(regPath),
        QStringLiteral("/v"), QStringLiteral("fDenyTSConnections"),
        QStringLiteral("/t"), QStringLiteral("REG_DWORD"),
        QStringLiteral("/d"), enabled ? QStringLiteral("0") : QStringLiteral("1"),
        QStringLiteral("/f")
    };
    QProcess proc;
    proc.setProgram(QStringLiteral("reg.exe"));
    proc.setArguments(args);
    proc.start();
    proc.waitForFinished(8000);
    const QString out = QString::fromLocal8Bit(proc.readAllStandardOutput() + proc.readAllStandardError());
    const int rc = proc.exitCode();
    if (rc != 0) {
        res.needAdmin = isAccessDenied(rc, out);
        res.message = out.trimmed().isEmpty() ? QStringLiteral("命令退出码 %1").arg(rc) : out.trimmed();
        return res;
    }
    res.ok = true;
    res.message = enabled ? QStringLiteral("已允许本机被远程连接") : QStringLiteral("已拒绝本机被远程连接");
#else
    res.message = QStringLiteral("当前平台不支持写回");
#endif
    return res;
}

ApplyResult setRemoteAccessElevated(bool enabled)
{
    ApplyResult res;
    const QString regPath = QStringLiteral("HKLM\\SYSTEM\\CurrentControlSet\\Control\\Terminal Server");
    const QStringList bat = {
        QStringLiteral("@echo off"),
        QStringLiteral("reg add \"%1\" /v fDenyTSConnections /t REG_DWORD /d %2 /f")
            .arg(regPath, enabled ? QStringLiteral("0") : QStringLiteral("1"))
    };
    runElevated(bat, res);
    return res;
}

// ---------------- 写回：规则启用 / 禁用 ----------------
ApplyResult setRuleEnabled(const QString& ruleName, bool enabled)
{
    ApplyResult res;
    const QStringList args = {
        QStringLiteral("advfirewall"), QStringLiteral("firewall"),
        QStringLiteral("set"), QStringLiteral("rule"),
        QStringLiteral("name=") + netshQuote(ruleName),
        QStringLiteral("new"), QStringLiteral("enable=") + (enabled ? QStringLiteral("yes") : QStringLiteral("no"))
    };
    QString out;
    const int rc = runNetsh(args, out);
    if (rc != 0) {
        res.needAdmin = isAccessDenied(rc, out);
        res.message = out.trimmed().isEmpty() ? QStringLiteral("命令退出码 %1").arg(rc) : out.trimmed();
        return res;
    }
    res.ok = true;
    res.message = enabled ? QStringLiteral("已放行规则：%1").arg(ruleName)
                          : QStringLiteral("已拦截规则：%1").arg(ruleName);
    return res;
}

ApplyResult setRuleEnabledElevated(const QString& ruleName, bool enabled)
{
    ApplyResult res;
    const QStringList bat = {
        QStringLiteral("@echo off"),
        QStringLiteral("netsh advfirewall firewall set rule name=\"%1\" new enable=%2")
            .arg(ruleName, enabled ? QStringLiteral("yes") : QStringLiteral("no"))
    };
    runElevated(bat, res);
    return res;
}

// ---------------- 写回：新增端口放行规则 ----------------
ApplyResult addPortRule(const QString& name, const QString& protocol, const QString& ports)
{
    ApplyResult res;
    if (name.trimmed().isEmpty() || ports.trimmed().isEmpty()) {
        res.message = QStringLiteral("规则名与端口不能为空");
        return res;
    }
    const QString proto = protocol.compare(QStringLiteral("UDP"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("UDP") : QStringLiteral("TCP");
    const QStringList args = {
        QStringLiteral("advfirewall"), QStringLiteral("firewall"),
        QStringLiteral("add"), QStringLiteral("rule"),
        QStringLiteral("name=") + netshQuote(name),
        QStringLiteral("dir=in"), QStringLiteral("action=allow"),
        QStringLiteral("protocol=") + proto,
        QStringLiteral("localport=") + ports
    };
    QString out;
    const int rc = runNetsh(args, out);
    if (rc != 0) {
        res.needAdmin = isAccessDenied(rc, out);
        res.message = out.trimmed().isEmpty() ? QStringLiteral("命令退出码 %1").arg(rc) : out.trimmed();
        return res;
    }
    res.ok = true;
    res.message = QStringLiteral("已添加入站放行：%1（%2 %3）").arg(name, proto, ports);
    return res;
}

ApplyResult addPortRuleElevated(const QString& name, const QString& protocol, const QString& ports)
{
    ApplyResult res;
    const QString proto = protocol.compare(QStringLiteral("UDP"), Qt::CaseInsensitive) == 0
        ? QStringLiteral("UDP") : QStringLiteral("TCP");
    const QStringList bat = {
        QStringLiteral("@echo off"),
        QStringLiteral("netsh advfirewall firewall add rule name=\"%1\" dir=in action=allow protocol=%2 localport=%3")
            .arg(name, proto, ports)
    };
    runElevated(bat, res);
    return res;
}

} // namespace dc::treasure
