#include "hostscanner.h"
#include "netconfig.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#endif

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStringList>

namespace dc::treasure {

#ifdef _WIN32
namespace {

QString arpMac(DWORD ip)
{
    BYTE mac[8] = {};
    ULONG len = sizeof(mac);
    if (SendARP(ip, 0, mac, &len) == NO_ERROR && len >= 6) {
        QStringList parts;
        for (ULONG i = 0; i < 6; ++i)
            parts << QString::number(mac[i], 16).rightJustified(2, QLatin1Char('0')).toUpper();
        return parts.join(QLatin1Char(':'));
    }
    return {};
}

QString reverseName(DWORD ip)
{
    sockaddr_in sa;
    ZeroMemory(&sa, sizeof(sa));
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = ip;
    char host[NI_MAXHOST] = {};
    if (getnameinfo(reinterpret_cast<sockaddr*>(&sa), sizeof(sa),
                    host, sizeof(host), nullptr, 0, NI_NAMEREQD) == 0) {
        return QString::fromLocal8Bit(host);
    }
    return {};
}

} // namespace
#endif

QList<ScannedHost> scanSubnet(const QString& baseIp, int timeoutMs,
                            const std::atomic<bool>* cancel, QString* err)
{
    QList<ScannedHost> hosts;
#ifdef _WIN32
    const QStringList oct = baseIp.split(QLatin1Char('.'));
    if (oct.size() != 4) {
        if (err) *err = QStringLiteral("网段地址格式无效");
        return hosts;
    }
    const QString head = oct[0] + QLatin1Char('.') + oct[1] + QLatin1Char('.') + oct[2];
    const DWORD base = inet_addr(baseIp.toLatin1().constData());
    if (base == INADDR_NONE) {
        if (err) *err = QStringLiteral("无法解析起始地址");
        return hosts;
    }

    const HANDLE icmp = IcmpCreateFile();
    for (int i = 1; i <= 254; ++i) {
        if (cancel && cancel->load()) break;
        const QString ipText = QStringLiteral("%1.%2").arg(head).arg(i);
        const DWORD ip = inet_addr(ipText.toLatin1().constData());

        ICMP_ECHO_REPLY reply;
        BYTE payload[32] = {};
        DWORD ret = IcmpSendEcho(icmp, ip, payload, sizeof(payload), nullptr,
                                 &reply, sizeof(reply), timeoutMs);
        ScannedHost entry;
        entry.ip = ipText;        if (ret != 0 && reply.Status == IP_SUCCESS) {
            entry.online = true;
            entry.lastSeenMs = QDateTime::currentMSecsSinceEpoch();
            entry.mac = arpMac(ip);
            entry.hostname = reverseName(ip);
        }
        hosts << entry;
    }
    if (icmp != INVALID_HANDLE_VALUE) IcmpCloseHandle(icmp);
#else
    Q_UNUSED(baseIp); Q_UNUSED(timeoutMs); Q_UNUSED(cancel);
    if (err) *err = QStringLiteral("当前平台不支持主机扫描");
#endif
    return hosts;
}

namespace {
QString hostHistoryPath()
{
    return netConfigDir() + QStringLiteral("/host-history.json");
}
} // namespace

bool loadHostHistory(QList<ScannedHost>& hosts, QString* err)
{
    hosts.clear();
    QFile f(hostHistoryPath());
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) {
        if (err) *err = f.errorString();
        return false;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject()) {
        if (err) *err = QStringLiteral("历史记录格式错误");
        return false;
    }
    const QJsonArray arr = doc.object().value(QStringLiteral("hosts")).toArray();
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        ScannedHost h;
        h.ip = o.value(QStringLiteral("ip")).toString();
        h.hostname = o.value(QStringLiteral("hostname")).toString();
        h.mac = o.value(QStringLiteral("mac")).toString();
        h.online = o.value(QStringLiteral("online")).toBool(false);
        h.lastSeenMs = o.value(QStringLiteral("lastSeenMs")).toVariant().toLongLong();
        if (!h.ip.isEmpty()) hosts << h;
    }
    return true;
}

bool saveHostHistory(const QList<ScannedHost>& hosts, QString* err)
{
    QJsonArray arr;
    for (const ScannedHost& h : hosts) {
        // 仅保留曾在线过的条目，避免离线空项长期堆积
        if (!h.online && h.lastSeenMs <= 0) continue;
        QJsonObject o;
        o[QStringLiteral("ip")] = h.ip;
        o[QStringLiteral("hostname")] = h.hostname;
        o[QStringLiteral("mac")] = h.mac;
        o[QStringLiteral("online")] = h.online;
        o[QStringLiteral("lastSeenMs")] = QString::number(h.lastSeenMs);
        arr << o;
    }
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("hosts")] = arr;

    QFile f(hostHistoryPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (err) *err = f.errorString();
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    f.close();
    return true;
}

} // namespace dc::treasure
