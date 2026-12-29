#include "installedappscanner.h"
#include "filesystemutil.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QSet>
#include <QMap>
#include <QDateTime>
#include <QStringList>
#include <QRegularExpression>
#include <qglobal.h>

namespace dc {

namespace {

// 从发布者 / 软件名提取用于匹配 AppData 目录的小写关键词（长度 ≥ 3）。
QStringList brandTokens(const QString& publisher, const QString& name)
{
    QStringList tokens;
    const auto push = [&](const QString& raw) {
        QString s = raw.toLower();
        // 去掉版本号、括号内容与常见公司后缀
        s.remove(QRegularExpression("[\\(\\)\\[\\]]"));
        const QStringList stop = {"s.r.o.", "inc.", "ltd.", "llc.", "corp.", "co.", "gmbh", "pty", "sa", "srl", "technologies", "software"};
        for (const QString& w : stop) s.replace(w, " ");
        const QStringList parts = s.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        for (const QString& p : parts) {
            if (p.length() >= 3 && !tokens.contains(p)) tokens << p;
        }
    };
    if (!publisher.isEmpty()) push(publisher);
    if (!name.isEmpty()) push(name);
    return tokens;
}

// 已知品牌在用户目录下的常见缓存 / 配置子目录（相对 Local / Roaming / LocalLow）。
QStringList knownDirs(const QStringList& tokens)
{
    static const QMap<QString, QStringList> map = {
        {"jetbrains", {"JetBrains"}},
        {"google",    {"Google"}},
        {"microsoft", {"Microsoft"}},
        {"mozilla",   {"Mozilla", "Firefox"}},
        {"firefox",   {"Mozilla", "Firefox"}},
        {"adobe",     {"Adobe"}},
        {"python",    {"pip", "Python"}},
        {"node",      {"npm", "npm-cache", "node"}},
        {"npm",       {"npm", "npm-cache"}},
        {"github",    {"GitHub"}},
        {"docker",    {"Docker"}},
        {"code",      {"Code"}},
        {"vscode",    {"Code"}},
        {"oracle",    {"Oracle"}},
        {"java",      {".jscene", "Java"}},
    };
    QStringList out;
    for (const QString& t : tokens) {
        auto it = map.constFind(t);
        if (it != map.constEnd()) {
            for (const QString& d : it.value()) if (!out.contains(d)) out << d;
        }
    }
    return out;
}

// 在安装目录下查找常见日志 / 缓存 / 配置子目录。
QStringList installSubDirs(const QString& installLocation)
{
    QStringList out;
    if (installLocation.isEmpty()) return out;
    static const QStringList rel = {
        "logs", "log", "cache", "Cache", "logs\\crash", "Crashpad", "crashpad",
        "config", "conf", "data", "tmp", "CrashReports"
    };
    for (const QString& r : rel) {
        const QString cand = installLocation + QDir::separator() + r;
        if (QFileInfo::exists(cand)) out << QDir::toNativeSeparators(cand);
    }
    return out;
}

// 遍历用户 AppData 根目录，按品牌关键词匹配缓存 / 配置目录。
QStringList matchUserDirs(const QStringList& tokens)
{
    QStringList out;
    if (tokens.isEmpty()) return out;
    const QString home = QDir::homePath();
    const QStringList bases = {
        home + "/AppData/Local", home + "/AppData/Roaming", home + "/AppData/LocalLow"
    };
    const QStringList known = knownDirs(tokens);

    for (const QString& base : bases) {
        QDir dir(base);
        if (!dir.exists()) continue;
        const QFileInfoList entries = dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo& fi : entries) {
            const QString leaf = fi.fileName();
            const QString leafLow = leaf.toLower();
            bool hit = false;
            for (const QString& k : known) {
                if (leafLow == k.toLower()) { hit = true; break; }
            }
            if (!hit) {
                for (const QString& k : tokens) {
                    if (leafLow.contains(k)) { hit = true; break; }
                }
            }
            if (hit) out << QDir::toNativeSeparators(fi.absoluteFilePath());
        }
    }
    return out;
}

QDateTime parseInstallDate(const QString& yyyymmdd)
{
    if (yyyymmdd.trimmed().length() == 8) {
        return QDateTime::fromString(yyyymmdd.trimmed(), "yyyyMMdd");
    }
    return {};
}

// 规范化安装位置：去首尾空白、剥离成对引号、统一为原生分隔符。
QString normalizeLocation(const QString& raw)
{
    QString s = raw.trimmed();
    if (s.size() >= 2 &&
        ((s.startsWith('"') && s.endsWith('"')) ||
         (s.startsWith('\'') && s.endsWith('\'')))) {
        s = s.mid(1, s.size() - 2).trimmed();
    }
    return QDir::toNativeSeparators(s);
}

} // namespace

void InstalledAppScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
#ifdef _WIN32
    const QStringList uninstallRoots = {
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Microsoft\\Windows\\CurrentVersion\\Uninstall",
        "HKEY_CURRENT_USER\\SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
    };

    QSet<QString> seen;
    int count = 0;
    int total = 0;

    // 先统计子键总数，便于回调进度。
    for (const QString& root : uninstallRoots) {
        QSettings reg(root, QSettings::NativeFormat);
        total += reg.childGroups().size();
    }

    int done = 0;
    for (const QString& root : uninstallRoots) {
        QSettings reg(root, QSettings::NativeFormat);
        const QStringList subKeys = reg.childGroups();
        for (const QString& sub : subKeys) {
            if (count >= topN_) break;

            QSettings app(root + "\\" + sub, QSettings::NativeFormat);
            const QString name = app.value("DisplayName").toString().trimmed();
            if (name.isEmpty()) continue;
            // 跳过系统组件与补丁包
            if (app.value("SystemComponent", 0).toInt() == 1) continue;
            const QString displayVersion = app.value("DisplayVersion").toString().trimmed();
            const QString publisher     = app.value("Publisher").toString().trimmed();
            const QString location      = normalizeLocation(app.value("InstallLocation").toString());
            const QString installDate   = app.value("InstallDate").toString().trimmed();
            const quint64 estKb         = app.value("EstimatedSize", 0).toULongLong();

            const QString dedup = name + "|" + location;
            if (seen.contains(dedup)) continue;
            seen.insert(dedup);

            // 卸载命令：交互式与静默串分别采集，卸载时优先静默
            const QString quietCmd = app.value("QuietUninstallString").toString().trimmed();
            const QString normalCmd = app.value("UninstallString").toString().trimmed();
            const QString uninstallCmd = normalCmd.isEmpty() ? quietCmd : normalCmd;

            const QStringList tokens = brandTokens(publisher, name);
            QStringList residual = matchUserDirs(tokens);
            const QStringList installDirs = installSubDirs(location);
            residual << installDirs;
            residual.removeDuplicates();

            ResultItem item;
            item.category    = Category::InstalledApp;
            item.subCategory = SubCategory::InstalledApp;
            item.entryName   = name;
            item.path        = location;
            item.version     = displayVersion;
            item.publisher   = publisher;
            item.cachePath   = residual.join("; ");
            item.uninstallCmd = uninstallCmd;
            item.regKey      = root + "\\" + sub;
            item.residualDirs = residual;
            item.drive       = fsutil::driveOf(item.path);
            item.lastUsed    = parseInstallDate(installDate);
            item.description = name;
            item.isDirectory = !location.isEmpty();

            // 占用：优先递归统计安装目录大小；取不到时退回注册表 EstimatedSize（KB）。
            // 安装目录大小遍历限深并封顶条目，避免大型软件目录（IDE、运行时）拖慢整轮扫描。
            if (!location.isEmpty() && QFileInfo::exists(location)) {
                item.sizeBytes = fsutil::directorySize(location, 4, 8000);
                if (item.sizeBytes < 0) item.sizeBytes = static_cast<qint64>(estKb) * 1024;
            } else {
                item.sizeBytes = static_cast<qint64>(estKb) * 1024;
            }
            out.push_back(item);
            ++count;

            ++done;
            if (cb && total > 0) cb(done * 100 / total);
        }
    }
#else
    Q_UNUSED(out);
#endif
    if (cb) cb(100);
}

} // namespace dc
