#include "dnsbench.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QUdpSocket>

namespace dc::treasure {

QList<DnsProvider> builtinDns()
{
    return {
        { QStringLiteral("阿里 DNS"),   QStringLiteral("223.5.5.5"),   QStringLiteral("国内") },
        { QStringLiteral("阿里 DNS"),   QStringLiteral("223.6.6.6"),   QStringLiteral("国内") },
        { QStringLiteral("腾讯 DNS"),   QStringLiteral("119.29.29.29"), QStringLiteral("国内") },
        { QStringLiteral("腾讯 DNS"),   QStringLiteral("182.254.116.116"), QStringLiteral("国内") },
        { QStringLiteral("百度 DNS"),   QStringLiteral("180.76.76.76"), QStringLiteral("国内") },
        { QStringLiteral("114 DNS"),    QStringLiteral("114.114.114.114"), QStringLiteral("国内") },
        { QStringLiteral("114 DNS"),    QStringLiteral("114.114.115.115"), QStringLiteral("国内") },
        { QStringLiteral("CNNIC"),      QStringLiteral("1.2.4.8"),     QStringLiteral("国内") },
        { QStringLiteral("CNNIC"),      QStringLiteral("210.21.196.6"), QStringLiteral("国内") },
        { QStringLiteral("360 DNS"),     QStringLiteral("101.226.4.6"), QStringLiteral("国内") },
        { QStringLiteral("360 DNS"),     QStringLiteral("123.150.150.150"), QStringLiteral("国内") },
        { QStringLiteral("Cloudflare"), QStringLiteral("1.1.1.1"),    QStringLiteral("海外") },
        { QStringLiteral("Cloudflare"), QStringLiteral("1.0.0.1"),    QStringLiteral("海外") },
        { QStringLiteral("Google"),      QStringLiteral("8.8.8.8"),     QStringLiteral("海外") },
        { QStringLiteral("Google"),      QStringLiteral("8.8.4.4"),     QStringLiteral("海外") },
        { QStringLiteral("Quad9"),      QStringLiteral("9.9.9.9"),     QStringLiteral("海外") },
        { QStringLiteral("AdGuard"),     QStringLiteral("94.140.14.14"), QStringLiteral("海外") },
        { QStringLiteral("AdGuard"),     QStringLiteral("94.140.15.15"), QStringLiteral("海外") },
    };
}

namespace {

QByteArray encodeName(const QString& domain)
{
    QByteArray out;
    const QStringList labels = domain.split(QLatin1Char('.'), Qt::SkipEmptyParts);
    for (const QString& l : labels) {
        const QByteArray b = l.toLatin1();
        out.append(static_cast<char>(b.size()));
        out.append(b);
    }
    out.append('\0');
    return out;
}

QByteArray buildQuery(const QString& domain)
{
    QByteArray p;
    p.append(static_cast<char>(0x12)); p.append(static_cast<char>(0x34)); // ID
    p.append(static_cast<char>(0x01)); p.append(static_cast<char>(0x00)); // flags
    p.append(static_cast<char>(0x00)); p.append(static_cast<char>(0x01)); // QDCOUNT=1
    p.append(static_cast<char>(0x00)); p.append(static_cast<char>(0x00)); // ANCOUNT
    p.append(static_cast<char>(0x00)); p.append(static_cast<char>(0x00)); // NSCOUNT
    p.append(static_cast<char>(0x00)); p.append(static_cast<char>(0x00)); // ARCOUNT
    p.append(encodeName(domain));
    p.append(static_cast<char>(0x00)); p.append(static_cast<char>(0x01)); // QTYPE=A
    p.append(static_cast<char>(0x00)); p.append(static_cast<char>(0x01)); // QCLASS=IN
    return p;
}

// 校验响应：至少 12 字节头，ANCOUNT>0
bool parseAnswer(const QByteArray& resp)
{
    if (resp.size() < 12) return false;
    const quint16 an = (static_cast<quint16>(resp[6]) << 8) | static_cast<quint16>(resp[7]);
    return an > 0;
}

} // namespace

int queryDnsLatency(const QString& dnsIp, const QString& domain, bool tcp, int timeoutMs)
{
    const QByteArray query = buildQuery(domain);

    if (!tcp) {
        QUdpSocket sock;
        if (!sock.bind(QHostAddress::AnyIPv4, 0)) return -1;
        QElapsedTimer timer;
        timer.start();
        sock.writeDatagram(query, QHostAddress(dnsIp), 53);
        if (!sock.waitForReadyRead(timeoutMs)) return -1;
        QByteArray resp;
        resp.resize(sock.pendingDatagramSize());
        QHostAddress from; quint16 port;
        sock.readDatagram(resp.data(), resp.size(), &from, &port);
        if (!parseAnswer(resp)) return -1;
        return static_cast<int>(timer.elapsed());
    }

    QTcpSocket sock;
    QElapsedTimer timer;
    timer.start();
    sock.connectToHost(QHostAddress(dnsIp), 53);
    if (!sock.waitForConnected(timeoutMs)) return -1;
    QByteArray framed;
    framed.append(static_cast<char>((query.size() >> 8) & 0xFF));
    framed.append(static_cast<char>(query.size() & 0xFF));
    framed.append(query);
    sock.write(framed);
    sock.flush();
    if (!sock.waitForReadyRead(timeoutMs)) return -1;
    const QByteArray resp = sock.readAll();
    if (!parseAnswer(resp)) return -1;
    return static_cast<int>(timer.elapsed());
}

QList<DnsResult> benchmarkDns(const QList<DnsProvider>& providers, const QString& domain,
                               bool tcp, bool coldQuery, int timeoutMs)
{
    QList<DnsResult> results;
    for (const DnsProvider& p : providers) {
        QString d = domain;
        if (coldQuery) {
            d = QStringLiteral("q%1.%2")
                .arg(QRandomGenerator::global()->bounded(100000, 999999)).arg(domain);
        }
        DnsResult r;
        r.provider = p;
        r.latencyMs = queryDnsLatency(p.ip, d, tcp, timeoutMs);
        r.ok = r.latencyMs >= 0;
        results << r;
    }
    return results;
}

} // namespace dc::treasure
