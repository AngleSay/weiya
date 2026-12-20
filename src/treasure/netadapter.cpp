#include "netadapter.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <qglobal.h>
#endif

#include <QString>

namespace dc::treasure {

#ifdef _WIN32
namespace {

QString sockaddrText(const SOCKADDR* sa)
{
    if (!sa) return {};
    if (sa->sa_family == AF_INET) {
        const auto* in = reinterpret_cast<const sockaddr_in*>(sa);
        char buf[INET_ADDRSTRLEN] = {};
        inet_ntop(AF_INET, &in->sin_addr, buf, sizeof(buf));
        return QString::fromLatin1(buf);
    }
    if (sa->sa_family == AF_INET6) {
        const auto* in6 = reinterpret_cast<const sockaddr_in6*>(sa);
        char buf[INET6_ADDRSTRLEN] = {};
        inet_ntop(AF_INET6, &in6->sin6_addr, buf, sizeof(buf));
        return QString::fromLatin1(buf);
    }
    return {};
}

QString formatMacBytes(const BYTE* mac, ULONG len)
{
    QStringList parts;
    for (ULONG i = 0; i < len; ++i) {
        parts << QString::number(mac[i], 16).rightJustified(2, QLatin1Char('0')).toUpper();
    }
    return parts.join(QLatin1Char(':'));
}

} // namespace
#endif

QString prefixLengthToMask(int prefix)
{
    if (prefix <= 0) return {};
    if (prefix >= 32) return QStringLiteral("255.255.255.255");
    quint32 mask = 0xFFFFFFFFu << (32 - prefix);
    const auto b0 = static_cast<int>((mask >> 24) & 0xFF);
    const auto b1 = static_cast<int>((mask >> 16) & 0xFF);
    const auto b2 = static_cast<int>((mask >> 8) & 0xFF);
    const auto b3 = static_cast<int>(mask & 0xFF);
    return QStringLiteral("%1.%2.%3.%4").arg(b0).arg(b1).arg(b2).arg(b3);
}

QString formatLinkSpeed(quint64 speed100ns)
{
    // LinkSpeed 单位为 100 纳秒
    if (speed100ns == 0) return QStringLiteral("—");
    const double bps = static_cast<double>(speed100ns) / 100.0;
    if (bps >= 1000000000.0) return QStringLiteral("%1 Gbps").arg(bps / 1000000000.0, 0, 'f', 2);
    if (bps >= 1000000.0)    return QStringLiteral("%1 Mbps").arg(bps / 1000000.0, 0, 'f', 1);
    if (bps >= 1000.0)       return QStringLiteral("%1 Kbps").arg(bps / 1000.0, 0, 'f', 1);
    return QStringLiteral("%1 Bps").arg(bps, 0, 'f', 0);
}

QString formatRate(qint64 bytesPerSec)
{
    if (bytesPerSec < 0) bytesPerSec = 0;
    const double v = static_cast<double>(bytesPerSec);
    if (v < 1024) return QStringLiteral("%1 B/s").arg(v, 0, 'f', 0);
    if (v < 1024.0 * 1024) return QStringLiteral("%1 KB/s").arg(v / 1024.0, 0, 'f', 1);
    return QStringLiteral("%1 MB/s").arg(v / (1024.0 * 1024.0), 0, 'f', 2);
}

QString formatBytes(qint64 bytes)
{
    if (bytes < 0) bytes = 0;
    const double v = static_cast<double>(bytes);
    if (v < 1024) return QStringLiteral("%1 B").arg(v, 0, 'f', 0);
    if (v < 1024.0 * 1024) return QStringLiteral("%1 KB").arg(v / 1024.0, 0, 'f', 1);
    if (v < 1024.0 * 1024 * 1024) return QStringLiteral("%1 MB").arg(v / (1024.0 * 1024.0), 0, 'f', 1);
    return QStringLiteral("%1 GB").arg(v / (1024.0 * 1024 * 1024), 0, 'f', 2);
}

QList<AdapterInfo> enumerateAdapters(QString* err)
{
    QList<AdapterInfo> result;
#ifdef _WIN32
    ULONG flags = GAA_FLAG_INCLUDE_PREFIX | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG size = 0;
    DWORD rc = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, nullptr, &size);
    if (rc != ERROR_BUFFER_OVERFLOW) {
        if (err) *err = QStringLiteral("GetAdaptersAddresses 取缓冲区失败: %1").arg(rc);
        return result;
    }

    QByteArray buf(static_cast<int>(size), 0);
    auto* addrs = reinterpret_cast<PIP_ADAPTER_ADDRESSES>(buf.data());
    rc = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, addrs, &size);
    if (rc != ERROR_SUCCESS) {
        if (err) *err = QStringLiteral("GetAdaptersAddresses 枚举失败: %1").arg(rc);
        return result;
    }

    for (auto* a = addrs; a; a = a->Next) {
        AdapterInfo info;
        info.guid = QString::fromLocal8Bit(a->AdapterName);
        info.name = QString::fromWCharArray(a->FriendlyName);
        info.description = QString::fromWCharArray(a->Description);
        info.mac = formatMacBytes(a->PhysicalAddress, a->PhysicalAddressLength);
        info.up = (a->OperStatus == IfOperStatusUp);
        info.dhcp4 = (a->Dhcpv4Server.lpSockaddr != nullptr);

        // 单播地址
        for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
            const QString text = sockaddrText(u->Address.lpSockaddr);
            if (text.isEmpty()) continue;
            IpAddress ip;
            ip.address = text;
            ip.prefixLength = static_cast<int>(u->OnLinkPrefixLength);
            if (u->Address.lpSockaddr->sa_family == AF_INET) {
                ip.prefix = prefixLengthToMask(ip.prefixLength);
                info.v4 << ip;
            } else if (u->Address.lpSockaddr->sa_family == AF_INET6) {
                ip.prefix = QStringLiteral("/%1").arg(ip.prefixLength);
                info.v6 << ip;
            }
        }

        // 网关
        for (auto* g = a->FirstGatewayAddress; g; g = g->Next) {
            const QString text = sockaddrText(g->Address.lpSockaddr);
            if (text.isEmpty()) continue;
            if (g->Address.lpSockaddr->sa_family == AF_INET) {
                if (info.gateway4.isEmpty()) info.gateway4 = text;
            } else if (g->Address.lpSockaddr->sa_family == AF_INET6) {
                if (info.gateway6.isEmpty()) info.gateway6 = text;
            }
        }

        // DNS
        for (auto* d = a->FirstDnsServerAddress; d; d = d->Next) {
            const QString text = sockaddrText(d->Address.lpSockaddr);
            if (text.isEmpty()) continue;
            if (d->Address.lpSockaddr->sa_family == AF_INET) info.dns4 << text;
            else if (d->Address.lpSockaddr->sa_family == AF_INET6) info.dns6 << text;
        }

        // 收发字节（64 位）与链路速率
        MIB_IF_ROW2 row;
        ZeroMemory(&row, sizeof(row));
        row.InterfaceIndex = a->IfIndex;
        if (GetIfEntry2(&row) == NO_ERROR) {
            info.bytesSent = static_cast<qint64>(row.OutOctets);
            info.bytesRecv = static_cast<qint64>(row.InOctets);
            info.linkSpeed = formatLinkSpeed(row.TransmitLinkSpeed);
        }

        result << info;
    }
#else
    if (err) *err = QStringLiteral("当前平台不支持网卡枚举");
#endif
    return result;
}

} // namespace dc::treasure
