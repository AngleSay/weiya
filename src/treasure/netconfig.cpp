#include "netconfig.h"

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#endif

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTextStream>

namespace dc::treasure {

namespace {

const QRegularExpression kIpv4(
    QStringLiteral("^(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)"
                   "\\.(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)"
                   "\\.(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)"
                   "\\.(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)$"));

QString netshQuote(const QString& s)
{
    return QStringLiteral("\"%1\"").arg(s);
}

// 拼装一条 netsh 写回命令的参数列表（不含 netsh.exe）
QStringList buildAddressArgs(const QString& adapter, const NetProfile& p)
{
    QStringList args;
    if (p.dhcp) {
        args << QStringLiteral("interface") << QStringLiteral("ipv4")
             << QStringLiteral("set") << QStringLiteral("address")
             << QStringLiteral("name=") + netshQuote(adapter)
             << QStringLiteral("source=dhcp");
    } else {
        QString gw = QStringLiteral("gateway=none");
        if (!p.gateway.isEmpty()) gw = QStringLiteral("gateway=") + p.gateway + QStringLiteral(" gwmetric=0");
        args << QStringLiteral("interface") << QStringLiteral("ipv4")
             << QStringLiteral("set") << QStringLiteral("address")
             << QStringLiteral("name=") + netshQuote(adapter)
             << QStringLiteral("source=static")
             << QStringLiteral("addr=") + p.ip
             << QStringLiteral("mask=") + p.mask
             << gw;
    }
    return args;
}

QStringList buildDnsArgs(const QString& adapter, const NetProfile& p)
{
    QStringList args;
    if (p.dhcp && !p.dnsOnly) {
        args << QStringList{ QStringLiteral("interface"), QStringLiteral("ipv4"),
                             QStringLiteral("set"), QStringLiteral("dns"),
                             QStringLiteral("name=") + netshQuote(adapter),
                             QStringLiteral("source=dhcp") };
        return args;
    }
    if (p.dns1.isEmpty()) {
        // 清空 DNS，恢复 DHCP 下发
        args << QStringList{ QStringLiteral("interface"), QStringLiteral("ipv4"),
                             QStringLiteral("set"), QStringLiteral("dns"),
                             QStringLiteral("name=") + netshQuote(adapter),
                             QStringLiteral("source=dhcp") };
        return args;
    }
    args << QStringList{ QStringLiteral("interface"), QStringLiteral("ipv4"),
                         QStringLiteral("set"), QStringLiteral("dns"),
                         QStringLiteral("name=") + netshQuote(adapter),
                         QStringLiteral("source=static"),
                         QStringLiteral("addr=") + p.dns1,
                         QStringLiteral("primary") };
    if (!p.dns2.isEmpty()) {
        args << QStringList{ QStringLiteral("interface"), QStringLiteral("ipv4"),
                             QStringLiteral("add"), QStringLiteral("dns"),
                             QStringLiteral("name=") + netshQuote(adapter),
                             QStringLiteral("addr=") + p.dns2,
                             QStringLiteral("index=2") };
    }
    return args;
}

// 同步执行一条 netsh，返回退出码与输出
int runNetsh(const QStringList& args, QString& out)
{
    QProcess proc;
    proc.setProgram(QStringLiteral("netsh.exe"));
    proc.setArguments(args);
    proc.start();
    proc.waitForFinished(5000);
    out = QString::fromLocal8Bit(proc.readAllStandardOutput() + proc.readAllStandardError());
    return proc.exitCode();
}

} // namespace

QString netConfigDir()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + QStringLiteral("/AppData/Roaming/WeiYa/netmanager");
#else
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                       + QStringLiteral("/netmanager");
#endif
    QDir().mkpath(base);
    return base;
}

QString netProfilesPath()
{
    return netConfigDir() + QStringLiteral("/net-profiles.json");
}

bool loadProfiles(QList<NetProfile>& profiles, QString* err)
{
    profiles.clear();
    QFile f(netProfilesPath());
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) {
        if (err) *err = f.errorString();
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) {
        if (err) *err = QStringLiteral("配置文件格式错误");
        return false;
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("profiles")).toArray();
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        NetProfile p;
        p.id = o.value(QStringLiteral("id")).toString();
        p.name = o.value(QStringLiteral("name")).toString();
        p.dhcp = o.value(QStringLiteral("dhcp")).toBool(true);
        p.ip = o.value(QStringLiteral("ip")).toString();
        p.mask = o.value(QStringLiteral("mask")).toString();
        p.gateway = o.value(QStringLiteral("gateway")).toString();
        p.dns1 = o.value(QStringLiteral("dns1")).toString();
        p.dns2 = o.value(QStringLiteral("dns2")).toString();
        p.dnsOnly = o.value(QStringLiteral("dnsOnly")).toBool(false);
        profiles << p;
    }
    return true;
}

bool saveProfiles(const QList<NetProfile>& profiles, QString* err)
{
    QJsonArray arr;
    for (const NetProfile& p : profiles) {
        QJsonObject o;
        o[QStringLiteral("id")] = p.id;
        o[QStringLiteral("name")] = p.name;
        o[QStringLiteral("dhcp")] = p.dhcp;
        o[QStringLiteral("ip")] = p.ip;
        o[QStringLiteral("mask")] = p.mask;
        o[QStringLiteral("gateway")] = p.gateway;
        o[QStringLiteral("dns1")] = p.dns1;
        o[QStringLiteral("dns2")] = p.dns2;
        o[QStringLiteral("dnsOnly")] = p.dnsOnly;
        arr << o;
    }
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("profiles")] = arr;

    QFile f(netProfilesPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (err) *err = f.errorString();
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    f.close();
    return true;
}

QString generateProfileId()
{
    return QStringLiteral("net-%1-%2")
        .arg(QDateTime::currentDateTime().toMSecsSinceEpoch())
        .arg(QRandomGenerator::global()->bounded(100000, 999999));
}

bool isValidIpv4(const QString& s)
{
    return kIpv4.match(s.trimmed()).hasMatch();
}

bool isValidMask(const QString& mask)
{
    if (!kIpv4.match(mask.trimmed()).hasMatch()) return false;
    const QStringList b = mask.trimmed().split(QLatin1Char('.'));
    if (b.size() != 4) return false;
    quint32 m = 0;
    for (const QString& x : b) m = (m << 8) + x.toUInt();
    // 掩码必须是连续的 1 后跟连续的 0
    return (m & (~m << 1)) == 0 || m == 0xFFFFFFFFu;
}

bool isRunAsAdmin()
{
#ifdef _WIN32
    return IsUserAnAdmin() != FALSE;
#else
    return false;
#endif
}

ApplyResult applyProfile(const QString& adapter, const NetProfile& profile)
{
    ApplyResult res;
    if (adapter.isEmpty()) {
        res.message = QStringLiteral("未选择网卡");
        return res;
    }

    QList<QStringList> commands;
    if (!profile.dnsOnly) {
        commands << buildAddressArgs(adapter, profile);
    }
    commands << buildDnsArgs(adapter, profile);

    QString out;
    for (const QStringList& args : commands) {
        const int rc = runNetsh(args, out);
        if (rc != 0) {
            const QString lower = out.toLower();
            if (lower.contains(QStringLiteral("拒绝访问")) || lower.contains(QStringLiteral("access denied"))
                || lower.contains(QStringLiteral(" elevation")) || rc == 5) {
                res.needAdmin = true;
            }
            res.ok = false;
            res.message = out.trimmed().isEmpty()
                ? QStringLiteral("命令退出码 %1").arg(rc) : out.trimmed();
            return res;
        }
    }
    res.ok = true;
    res.message = QStringLiteral("已应用到 %1").arg(adapter);
    return res;
}

ApplyResult applyProfileElevated(const QString& adapter, const NetProfile& profile)
{
    ApplyResult res;
#ifdef _WIN32
    // 生成临时批处理，逐条写入 netsh，再以 runas 提权执行
    QStringList batLines;
    batLines << QStringLiteral("@echo off");
    if (!profile.dnsOnly) {
        const QStringList addr = buildAddressArgs(adapter, profile);
        batLines << QStringLiteral("netsh ") + addr.join(QLatin1Char(' '));
    }
    const QStringList dns = buildDnsArgs(adapter, profile);
    batLines << QStringLiteral("netsh ") + dns.join(QLatin1Char(' '));

    const QString bat = netConfigDir() + QStringLiteral("/apply-net.bat");
    QFile f(bat);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        ts << batLines.join(QStringLiteral("\r\n"));
        f.close();
    }

    const std::wstring exe = L"cmd.exe";
    const std::wstring args = (QStringLiteral("/C \"") + bat + QStringLiteral("\"")).toStdWString();
    HINSTANCE h = ShellExecuteW(nullptr, L"runas", exe.c_str(), args.c_str(), nullptr, SW_HIDE);
    if (reinterpret_cast<qintptr>(h) > 32) {
        res.ok = true;
        res.message = QStringLiteral("已发起提权写回（UAC 确认后生效）");
    } else {
        res.needAdmin = true;
        res.message = QStringLiteral("提权被取消或失败，错误码 %1").arg(reinterpret_cast<qintptr>(h));
    }
#else
    res.message = QStringLiteral("当前平台不支持写回");
#endif
    return res;
}

ApplyResult setInterfaceEnabled(const QString& adapter, bool enabled)
{
    ApplyResult res;
    if (adapter.isEmpty()) {
        res.message = QStringLiteral("未选择网卡");
        return res;
    }
    QStringList args;
    args << QStringLiteral("interface") << QStringLiteral("set") << QStringLiteral("interface")
         << QStringLiteral("name=") + netshQuote(adapter)
         << (enabled ? QStringLiteral("admin=enabled") : QStringLiteral("admin=disabled"));

    QString out;
    const int rc = runNetsh(args, out);
    if (rc != 0) {
        const QString lower = out.toLower();
        if (lower.contains(QStringLiteral("拒绝访问")) || lower.contains(QStringLiteral("access denied"))
            || lower.contains(QStringLiteral(" elevation")) || rc == 5) {
            res.needAdmin = true;
        }
        res.ok = false;
        res.message = out.trimmed().isEmpty()
            ? QStringLiteral("命令退出码 %1").arg(rc) : out.trimmed();
        return res;
    }
    res.ok = true;
    res.message = enabled
        ? QStringLiteral("已启用 %1").arg(adapter)
        : QStringLiteral("已禁用 %1").arg(adapter);
    return res;
}

ApplyResult setInterfaceEnabledElevated(const QString& adapter, bool enabled)
{
    ApplyResult res;
#ifdef _WIN32
    const QString batLine = QStringLiteral("netsh interface set interface name=\"%1\" admin=%2")
        .arg(adapter, enabled ? QStringLiteral("enabled") : QStringLiteral("disabled"));
    const QStringList batLines = { QStringLiteral("@echo off"), batLine };

    const QString bat = netConfigDir() + QStringLiteral("/apply-net.bat");
    QFile f(bat);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QTextStream ts(&f);
        ts.setEncoding(QStringConverter::Utf8);
        ts << batLines.join(QStringLiteral("\r\n"));
        f.close();
    }

    const std::wstring exe = L"cmd.exe";
    const std::wstring args = (QStringLiteral("/C \"") + bat + QStringLiteral("\"")).toStdWString();
    HINSTANCE h = ShellExecuteW(nullptr, L"runas", exe.c_str(), args.c_str(), nullptr, SW_HIDE);
    if (reinterpret_cast<qintptr>(h) > 32) {
        res.ok = true;
        res.message = QStringLiteral("已发起提权操作（UAC 确认后生效）");
    } else {
        res.needAdmin = true;
        res.message = QStringLiteral("提权被取消或失败，错误码 %1").arg(reinterpret_cast<qintptr>(h));
    }
#else
    res.message = QStringLiteral("当前平台不支持写回");
#endif
    return res;
}

} // namespace dc::treasure
