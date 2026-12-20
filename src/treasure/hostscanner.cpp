#include "hostscanner.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#endif

#include <QDateTime>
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

} // namespace dc::treasure
