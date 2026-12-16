#include "hostsmanager.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>

namespace dc::treasure {

namespace {

const QRegularExpression kLineSep(QStringLiteral("\\r?\\n"));
const QRegularExpression kTokenSep(QStringLiteral("\\s+"));

} // namespace

QString systemHostsPath()
{
#ifdef _WIN32
    const QString sysRoot = QString::fromLocal8Bit(qgetenv("SystemRoot"));
    const QString root = sysRoot.isEmpty() ? QStringLiteral("C:/Windows") : sysRoot;
    return root + QStringLiteral("/System32/drivers/etc/hosts");
#else
    return QStringLiteral("/etc/hosts");
#endif
}

QString appDataDir()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + QStringLiteral("/AppData/Roaming/WeiYa");
#else
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(base);
    return base;
}

QString schemesConfigPath()
{
    return appDataDir() + QStringLiteral("/hosts-schemes.json");
}

QString readSystemHosts(QString* err)
{
    QFile f(systemHostsPath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        if (err) *err = f.errorString();
        return {};
    }
    const QString text = QString::fromUtf8(f.readAll());
    f.close();
    return text;
}

void parseHostsText(const QString& text, QList<HostEntry>& entries)
{
    entries.clear();
    const QStringList lines = text.split(kLineSep);
    for (const QString& raw : lines) {
        const QString line = raw.trimmed();
        if (line.isEmpty()) continue;

        // 注释行原样保留为禁用条目
        if (line.startsWith(QLatin1Char('#'))) {
            HostEntry e;
            e.enabled = false;
            e.comment = line;
            entries.append(e);
            continue;
        }

        // 分离行内注释
        QString body = line;
        QString comment;
        const int hash = line.indexOf(QLatin1Char('#'));
        if (hash >= 0) {
            body = line.left(hash).trimmed();
            comment = line.mid(hash + 1).trimmed();
        }
        const QStringList tokens = body.split(kTokenSep, Qt::SkipEmptyParts);
        if (tokens.isEmpty()) continue;

        HostEntry e;
        e.ip = tokens.first();
        e.host = tokens.mid(1).join(QLatin1Char(' '));
        e.comment = comment;
        e.enabled = true;
        entries.append(e);
    }
}

QString renderScheme(const HostScheme& scheme)
{
    QStringList out;
    for (const HostEntry& e : scheme.entries) {
        // 注释条目：原样输出注释行
        if (e.ip.isEmpty() && e.host.isEmpty()) {
            if (!e.comment.isEmpty()) {
                QString c = e.comment;
                if (!c.startsWith(QLatin1Char('#'))) c = QStringLiteral("# ") + c;
                out << c;
            }
            continue;
        }
        QString line = e.ip + QStringLiteral("  ") + e.host;
        if (!e.comment.isEmpty()) line += QStringLiteral("  # ") + e.comment;
        if (!e.enabled) line = QStringLiteral("# ") + line;
        out << line;
    }
    return out.join(QLatin1Char('\n'));
}

QString renderCombined(const QList<HostScheme>& schemes)
{
    QStringList out;
    out << QStringLiteral("# ----------------------------------------------------------------");
    out << QStringLiteral("# 本文件由 WeiYa 百宝箱「Hosts 管理」自动生成，请勿手工编辑映射。");
    out << QStringLiteral("# 生成时间：%1").arg(
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    out << QStringLiteral("# ----------------------------------------------------------------");

    for (const HostScheme& s : schemes) {
        if (!s.enabled) continue;
        out << QString();
        out << QStringLiteral("# ===== 方案：%1 =====").arg(s.name);
        out << renderScheme(s);
    }
    return out.join(QLatin1Char('\n')) + QLatin1Char('\n');
}

bool writeSystemHosts(const QString& content, QString* err)
{
    QString bErr;
    const QString backup = backupSystemHosts(&bErr);
    if (backup.isEmpty()) {
        if (err) *err = QStringLiteral("备份当前 hosts 失败：%1").arg(bErr);
        return false;
    }

    QFile f(systemHostsPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (err) *err = QStringLiteral("无法写入系统 hosts（需要管理员权限）：%1").arg(f.errorString());
        return false;
    }
    f.write(content.toUtf8());
    f.close();
    return true;
}

QString backupSystemHosts(QString* err)
{
    const QString dir = appDataDir() + QStringLiteral("/hosts-backups");
    QDir().mkpath(dir);
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString target = QStringLiteral("%1/hosts-%2.bak").arg(dir, stamp);

    QString original = readSystemHosts(err);

    QFile out(target);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (err) *err = out.errorString();
        return {};
    }
    out.write(original.toUtf8());
    out.close();
    return target;
}

bool loadSchemes(QList<HostScheme>& schemes, QString* err)
{
    schemes.clear();
    QFile f(schemesConfigPath());
    if (!f.exists()) return true;
    if (!f.open(QIODevice::ReadOnly)) {
        if (err) *err = f.errorString();
        return false;
    }
    const QString json = QString::fromUtf8(f.readAll());
    f.close();
    return schemesFromJson(json, schemes, err);
}

bool saveSchemes(const QList<HostScheme>& schemes, QString* err)
{
    QFile f(schemesConfigPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        if (err) *err = f.errorString();
        return false;
    }
    f.write(schemesToJson(schemes).toUtf8());
    f.close();
    return true;
}

QList<HostScheme> loadSchemeSnapshot(QString* err)
{
    QList<HostScheme> schemes;
    loadSchemes(schemes, err);
    return schemes;
}

bool isValidIp(const QString& s)
{
    // 每段 0-255：25[0-5] / 2[0-4]0-9 / 100-199 / 0-99
    static const QString seg = QStringLiteral("(25[0-5]|2[0-4]\\d|1\\d\\d|[1-9]?\\d)");
    static const QRegularExpression v4(
        QStringLiteral("^%1\\.%1\\.%1\\.%1$").arg(seg));
    static const QRegularExpression v6(QStringLiteral("^[0-9a-fA-F:]+$"));
    return v4.match(s).hasMatch() || (s.contains(QLatin1Char(':')) && v6.match(s).hasMatch());
}

bool isValidHost(const QString& s)
{
    if (s == QStringLiteral("localhost")) return true;
    static const QRegularExpression host(
        QStringLiteral("^[a-zA-Z0-9]([a-zA-Z0-9-]*[a-zA-Z0-9])?"
                       "(\\.[a-zA-Z0-9]([a-zA-Z0-9-]*[a-zA-Z0-9])?)*$"));
    return host.match(s).hasMatch();
}

QString generateSchemeId()
{
    return QStringLiteral("sch-%1-%2")
        .arg(QDateTime::currentDateTime().toMSecsSinceEpoch())
        .arg(QRandomGenerator::global()->bounded(100000, 999999));
}

QString schemesToJson(const QList<HostScheme>& schemes)
{
    QJsonArray arr;
    for (const HostScheme& s : schemes) {
        QJsonObject so;
        so[QStringLiteral("id")] = s.id;
        so[QStringLiteral("name")] = s.name;
        so[QStringLiteral("group")] = s.group;
        so[QStringLiteral("remote")] = s.remote;
        so[QStringLiteral("url")] = s.url;
        so[QStringLiteral("enabled")] = s.enabled;
        so[QStringLiteral("autoRefresh")] = s.autoRefresh;
        so[QStringLiteral("refreshMinutes")] = s.refreshMinutes;
        so[QStringLiteral("lastFetchedMs")] = static_cast<double>(s.lastFetchedMs);

        QJsonArray ea;
        for (const HostEntry& e : s.entries) {
            QJsonObject eo;
            eo[QStringLiteral("ip")] = e.ip;
            eo[QStringLiteral("host")] = e.host;
            eo[QStringLiteral("enabled")] = e.enabled;
            eo[QStringLiteral("comment")] = e.comment;
            ea.append(eo);
        }
        so[QStringLiteral("entries")] = ea;
        arr.append(so);
    }
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("schemes")] = arr;
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
}

bool schemesFromJson(const QString& json, QList<HostScheme>& schemes, QString* err)
{
    schemes.clear();
    QJsonParseError pe;
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8(), &pe);
    if (pe.error != QJsonParseError::NoError) {
        if (err) *err = pe.errorString();
        return false;
    }
    const QJsonArray arr = doc.object()[QStringLiteral("schemes")].toArray();
    for (const QJsonValue& sv : arr) {
        const QJsonObject so = sv.toObject();
        HostScheme s;
        s.id = so[QStringLiteral("id")].toString();
        s.name = so[QStringLiteral("name")].toString();
        s.group = so[QStringLiteral("group")].toString();
        s.remote = so[QStringLiteral("remote")].toBool();
        s.url = so[QStringLiteral("url")].toString();
        s.enabled = so[QStringLiteral("enabled")].toBool();
        s.autoRefresh = so[QStringLiteral("autoRefresh")].toBool(false);
        s.refreshMinutes = so[QStringLiteral("refreshMinutes")].toInt(30);
        s.lastFetchedMs = static_cast<qint64>(so[QStringLiteral("lastFetchedMs")].toDouble(0));

        const QJsonArray ea = so[QStringLiteral("entries")].toArray();
        for (const QJsonValue& ev : ea) {
            const QJsonObject eo = ev.toObject();
            HostEntry e;
            e.ip = eo[QStringLiteral("ip")].toString();
            e.host = eo[QStringLiteral("host")].toString();
            e.enabled = eo[QStringLiteral("enabled")].toBool(true);
            e.comment = eo[QStringLiteral("comment")].toString();
            s.entries.append(e);
        }
        if (s.id.isEmpty()) s.id = generateSchemeId();
        schemes.append(s);
    }
    return true;
}

} // namespace dc::treasure
