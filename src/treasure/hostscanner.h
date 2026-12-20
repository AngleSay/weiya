#pragma once
#include <atomic>
#include <QList>
#include <QString>

namespace dc::treasure {

struct ScannedHost {
    QString ip;
    QString hostname;
    QString mac;
    bool    online = false;
    qint64  lastSeenMs = 0;
};

// 以 baseIp 所在 /24 网段为范围做 ICMP 探测（1..254），SendARP 补 MAC，
// getnameinfo 反查主机名。cancel 置位后尽快退出。超时返回超时项。
QList<ScannedHost> scanSubnet(const QString& baseIp, int timeoutMs,
                            const std::atomic<bool>* cancel, QString* err = nullptr);

// 在线主机历史持久化（本机 AppData）：读取 / 写入最近在线记录，供跨次保留。
bool loadHostHistory(QList<ScannedHost>& hosts, QString* err = nullptr);
bool saveHostHistory(const QList<ScannedHost>& hosts, QString* err = nullptr);

} // namespace dc::treasure
