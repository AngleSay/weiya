#include "netconnections.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#include <QMap>
#include <QHostAddress>
#endif

namespace dc {

#ifdef _WIN32
namespace {

QMap<quint64, QString> processNameMap()
{
    QMap<quint64, QString> names;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return names;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            names[pe.th32ProcessID] = QString::fromWCharArray(pe.szExeFile);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return names;
}

QString ipStr(DWORD addr)
{
    in_addr a;
    a.S_un.S_addr = addr;
    char buf[INET_ADDRSTRLEN] = {0};
    inet_ntop(AF_INET, &a, buf, sizeof(buf));
    return QString::fromLatin1(buf);
}

QString tcpState(DWORD s)
{
    switch (s) {
    case 1:  return "已关闭";
    case 2:  return "监听";
    case 3:  return "SYN_SENT";
    case 4:  return "SYN_RCVD";
    case 5:  return "已建立";
    case 6:  return "FIN_WAIT1";
    case 7:  return "FIN_WAIT2";
    case 8:  return "TIME_WAIT";
    case 9:  return "已关闭";
    case 10: return "CLOSE_WAIT";
    case 11: return "LAST_ACK";
    case 12: return "LISTEN";
    case 13: return "ESTABLISHED";
    }
    return QString::number(s);
}

} // namespace
#endif

QList<NetConn> listConnections()
{
    QList<NetConn> out;
#ifdef _WIN32
    const QMap<quint64, QString> names = processNameMap();

    // ---- TCP ----
    DWORD size = 0;
    GetExtendedTcpTable(nullptr, &size, FALSE, AF_INET, TCP_TABLE_OWNER_PID_ALL, 0);
    if (size > 0) {
        QByteArray buf(size, 0);
        auto* table = reinterpret_cast<MIB_TCPTABLE2*>(buf.data());
        if (GetExtendedTcpTable(table, &size, FALSE, AF_INET,
                                 TCP_TABLE_OWNER_PID_ALL, 0) == NO_ERROR) {
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                const MIB_TCPROW2& r = table->table[i];
                NetConn c;
                c.protocol = "TCP";
                c.localAddr  = ipStr(r.dwLocalAddr)  + ":" + QString::number(ntohs(static_cast<u_short>(r.dwLocalPort)));
                c.remoteAddr = ipStr(r.dwRemoteAddr) + ":" + QString::number(ntohs(static_cast<u_short>(r.dwRemotePort)));
                c.state = tcpState(r.dwState);
                c.pid = r.dwOwningPid;
                c.processName = names.value(c.pid);
                out << c;
            }
        }
    }

    // ---- UDP（GetExtendedUdpTable 取占用 PID）----
    DWORD usize = 0;
    GetExtendedUdpTable(nullptr, &usize, FALSE, AF_INET, UDP_TABLE_OWNER_PID, 0);
    if (usize > 0) {
        QByteArray ubuf(usize, 0);
        auto* utable = reinterpret_cast<MIB_UDPTABLE_OWNER_PID*>(ubuf.data());
        if (GetExtendedUdpTable(utable, &usize, FALSE, AF_INET,
                                UDP_TABLE_OWNER_PID, 0) == NO_ERROR) {
            for (DWORD i = 0; i < utable->dwNumEntries; ++i) {
                const MIB_UDPROW_OWNER_PID& r = utable->table[i];
                NetConn c;
                c.protocol = "UDP";
                c.localAddr  = ipStr(r.dwLocalAddr) + ":" + QString::number(ntohs(static_cast<u_short>(r.dwLocalPort)));
                c.remoteAddr = "*";
                c.pid = r.dwOwningPid;
                c.processName = names.value(c.pid);
                out << c;
            }
        }
    }
#endif
    return out;
}

} // namespace dc
