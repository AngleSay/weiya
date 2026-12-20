#pragma once
#include <QList>
#include <QString>

namespace dc::treasure {

struct DnsProvider {
    QString name;
    QString ip;
    QString region;   // 国内 / 海外
};

struct DnsResult {
    DnsProvider provider;
    int  latencyMs = -1;  // -1 = 超时 / 失败
    bool ok = false;
};

// 内置公共 DNS 表（国内外）
QList<DnsProvider> builtinDns();

// 向指定 DNS 解析 domain（A 记录），返回解析时延毫秒；失败 / 超时返回 -1。
// tcp=true 走 TCP DNS，否则 UDP。
int queryDnsLatency(const QString& dnsIp, const QString& domain, bool tcp, int timeoutMs);

// 批量测速（供后台线程调用）；results 与 providers 等序。
QList<DnsResult> benchmarkDns(const QList<DnsProvider>& providers, const QString& domain,
                               bool tcp, bool coldQuery, int timeoutMs);

} // namespace dc::treasure
