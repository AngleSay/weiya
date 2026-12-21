#include "antirevoke.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSettings>
#include <QSet>
#include <QCryptographicHash>
#include <limits>

#ifdef _WIN32
#ifndef _WIN32_DCOM
#define _WIN32_DCOM
#endif
#include <windows.h>
#include <tlhelp32.h>
#endif

#include <algorithm>
#include <functional>

namespace dc::treasure {

namespace {

// 读取整个文件；失败返回 false
bool readFile(const QString& path, QByteArray* out)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;
    *out = f.readAll();
    return true;
}

// 把 "72,137,63,..." 数组解析为字节串
QByteArray bytesFromJson(const QJsonArray& arr)
{
    QByteArray out;
    out.reserve(arr.size());
    for (const QJsonValue& v : arr) {
        out.append(static_cast<char>(v.toInt(0) & 0xFF));
    }
    return out;
}

QList<ReplacePattern> patternsFromJson(const QJsonArray& arr)
{
    QList<ReplacePattern> out;
    for (const QJsonValue& v : arr) {
        const QJsonObject o = v.toObject();
        ReplacePattern p;
        p.search   = bytesFromJson(o.value("Search").toArray());
        p.replace  = bytesFromJson(o.value("Replace").toArray());
        p.category = o.value("Category").toString();
        p.tips     = o.value("Tips").toString();
        if (p.search.size() != p.replace.size() || p.search.isEmpty()) continue;
        out.push_back(p);
    }
    return out;
}

// 匹配内容在 [from, to) 范围内是否与带通配符的查找串一致
bool wildcardEqual(const QByteArray& content, qint64 start, const QByteArray& pattern)
{
    if (start < 0 || start + pattern.size() > content.size()) return false;
    const char* c = content.constData() + start;
    const char* p = pattern.constData();
    for (int i = 0; i < pattern.size(); ++i) {
        if (static_cast<unsigned char>(p[i]) == wildcardByte()) continue;
        if (c[i] != p[i]) return false;
    }
    return true;
}

// 生成实际写入字节：替换串中的通配位保留文件原字节（与上游写盘语义一致，
// 避免把 0x3F 当字面量写入损坏二进制）
QByteArray mergedReplace(const QByteArray& content, qint64 start,
                         const QByteArray& replace)
{
    QByteArray out = replace;
    for (int i = 0; i < out.size(); ++i) {
        if (static_cast<unsigned char>(out[i]) == wildcardByte()) {
            out[i] = content[start + i];
        }
    }
    return out;
}

// 选取最长连续固定片段作为定位头串，返回其偏移
QByteArray longestFixedRun(const QByteArray& pattern, int* offset)
{
    int bestStart = 0, bestLen = 0, runStart = 0;
    for (int i = 0; i < pattern.size(); ++i) {
        if (static_cast<unsigned char>(pattern[i]) == wildcardByte()) {
            runStart = i + 1;
        } else if (i - runStart + 1 > bestLen) {
            bestStart = runStart;
            bestLen = i - runStart + 1;
        }
    }
    *offset = bestStart;
    return pattern.mid(bestStart, bestLen);
}

// {version} 占位：取前缀目录下版本号最大的子目录（与原版语义一致）
QString resolveVersionedPath(const QString& installPath, const QString& relativePath)
{
    const int idx = relativePath.indexOf(QLatin1String("{version}"));
    if (idx < 0) return QDir(installPath).absoluteFilePath(relativePath);

    const QString prefix = relativePath.left(idx);
    const QString suffix = relativePath.mid(idx + QStringLiteral("{version}").size());
    const QDir searchDir(QDir(installPath).absoluteFilePath(prefix));
    if (!searchDir.exists()) return {};

    QString bestName;
    QList<int> bestParts;
    const QRegularExpression dotRe(QLatin1String("[.-]"));
    const QFileInfoList dirs = searchDir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QFileInfo& d : dirs) {
        const QString name = d.fileName();
        if (name.count(QLatin1Char('.')) < 2) continue;
        QList<int> parts;
        bool ok = true;
        for (const QString& s : name.split(dotRe, Qt::SkipEmptyParts)) {
            bool numOk = false;
            const int n = s.toInt(&numOk);
            if (!numOk) { ok = false; break; }
            parts << n;
        }
        if (!ok || parts.isEmpty()) continue;
        // 与当前最优比较（逐段，缺失按 0）
        bool greater = parts.size() > bestParts.size();
        const int n = qMax(parts.size(), bestParts.size());
        for (int i = 0; i < n && !greater; ++i) {
            const int a = i < parts.size() ? parts[i] : 0;
            const int b = i < bestParts.size() ? bestParts[i] : 0;
            if (a != b) { greater = a > b; break; }
        }
        if (bestName.isEmpty() || greater) {
            bestName = name;
            bestParts = parts;
        }
    }
    if (bestName.isEmpty()) return {};
    return QDir(installPath).absoluteFilePath(prefix + bestName + suffix);
}

// 注册表读取安装信息：先 UninstallString（去引号取目录），再 InstallLocation
QString registryInstallDir(const QString& wowKey, const QString& key)
{
    const QString root = QStringLiteral(
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\%1Microsoft\\Windows\\CurrentVersion\\Uninstall\\%2");
    for (const QString& k : { root.arg(QStringLiteral("WOW6432Node\\"), wowKey),
                              root.arg(QStringLiteral(""), key) }) {
        QSettings reg(k, QSettings::NativeFormat);
        QString v = reg.value("UninstallString").toString().trimmed();
        if (!v.isEmpty()) {
            if (v.startsWith('"')) {
                const int end = v.indexOf('"', 1);
                v = end > 1 ? v.mid(1, end - 1) : v.mid(1);
            } else {
                v = v.section(QLatin1Char(' '), 0, 0);
            }
            return QFileInfo(v).absolutePath();
        }
        v = reg.value("InstallLocation").toString().trimmed();
        if (!v.isEmpty()) return v;
    }
    return {};
}

// 默认安装目录：<各盘>Program Files (x86) / Program Files 下的候选
QStringList defaultInstallDirs(const QString& relative)
{
    QStringList out;
    for (const QFileInfo& drive : QDir::drives()) {
        for (const QString& pf : { QStringLiteral("Program Files (x86)"),
                                   QStringLiteral("Program Files") }) {
            const QString p = drive.absoluteFilePath() + QLatin1Char('/') + pf
                + QLatin1Char('/') + relative;
            if (QFileInfo::exists(p) && !out.contains(p)) out << p;
        }
    }
    return out;
}

// 目录内是否包含目标文件（{version} 路径只校验前缀目录存在）
bool dirContainsTargets(const QString& dir, const AppPatchInfo& app)
{
    if (dir.isEmpty()) return false;
    int ok = 0;
    for (const TargetInfo& t : app.targets) {
        if (t.relativePath.contains(QLatin1String("{version}"))) {
            const QString prefix = t.relativePath.left(t.relativePath.indexOf(QLatin1String("{version}")));
            if (QFileInfo::exists(QDir(dir).absoluteFilePath(prefix))) ++ok;
        } else if (QFileInfo::exists(QDir(dir).absoluteFilePath(t.relativePath))) {
            ++ok;
        }
    }
    return ok == app.targets.size() && ok > 0;
}

// 与原版一致：微信目录结构随版本变化，在子目录（按修改时间倒序）中找含全部目标的目录
QString newestSubdirWithTargets(const QString& base, const AppPatchInfo& app)
{
    if (dirContainsTargets(base, app)) return base;
    QDir d(base);
    if (!d.exists()) return {};
    QFileInfoList subs = d.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    std::sort(subs.begin(), subs.end(), [](const QFileInfo& a, const QFileInfo& b) {
        return a.lastModified() > b.lastModified();
    });
    for (const QFileInfo& s : subs) {
        if (dirContainsTargets(s.absoluteFilePath(), app)) return s.absoluteFilePath();
    }
    return {};
}

QStringList filterCategories(const QList<ReplacePattern>& patterns,
                             const QStringList& categories)
{
    QStringList out;
    for (const ReplacePattern& p : patterns) {
        if (!p.category.isEmpty() && !out.contains(p.category)) out << p.category;
    }
    if (!categories.isEmpty()) {
        // 保留既存在于数据又被选中的分类
        QStringList kept;
        for (const QString& c : out) if (categories.contains(c)) kept << c;
        return kept;
    }
    return out;
}

bool allReplaced(const QByteArray& content, const ReplacePattern& p)
{
    return fuzzyMatchAll(content, p.search).isEmpty()
        && !fuzzyMatchAll(content, p.replace).isEmpty();
}

} // namespace

// ============ JSON 解析 ============

PatchCatalog parsePatchCatalog(const QByteArray& json, QString* error)
{
    PatchCatalog catalog;
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(json, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (error) *error = QStringLiteral("补丁信息解析失败：%1").arg(err.errorString());
        return catalog;
    }
    const QJsonObject root = doc.object();
    catalog.latestVersion = root.value("LatestVersion").toString();
    // PatchVersion 在上游 JSON 中是数字（如 20261109），按数值读取
    catalog.patchVersion = root.value("PatchVersion").isDouble()
        ? QString::number(root.value("PatchVersion").toDouble(), 'f', 0)
        : root.value("PatchVersion").toString();
    catalog.notice        = root.value("Notice").toString();
    catalog.noticeUrl     = root.value("NoticeUrl").toString();

    const QJsonObject apps = root.value("Apps").toObject();
    for (auto it = apps.constBegin(); it != apps.constEnd(); ++it) {
        const QJsonObject o = it.value().toObject();
        AppPatchInfo app;
        app.key  = it.key();
        app.name = o.value("Name").toString(app.key);

        const QJsonObject targets = o.value("FileTargetInfos").toObject();
        for (auto t = targets.constBegin(); t != targets.constEnd(); ++t) {
            const QJsonObject to = t.value().toObject();
            TargetInfo info;
            info.name         = to.value("Name").toString(t.key());
            info.relativePath = to.value("RelativePath").toString(info.name);
            info.startVersion = to.value("StartVersion").toString();
            info.endVersion   = to.value("EndVersion").toString();
            app.targets << info;
        }

        const QJsonObject exact = o.value("FileModifyInfos").toObject();
        for (auto e = exact.constBegin(); e != exact.constEnd(); ++e) {
            QList<ModifyInfo> list;
            for (const QJsonValue& v : e.value().toArray()) {
                const QJsonObject mo = v.toObject();
                ModifyInfo mi;
                mi.name       = mo.value("Name").toString();
                mi.version    = mo.value("Version").toString();
                mi.sha1Before = mo.value("SHA1Before").toString().toLower();
                mi.sha1After  = mo.value("SHA1After").toString().toLower();
                for (const QJsonValue& cv : mo.value("Changes").toArray()) {
                    const QJsonObject co = cv.toObject();
                    ExactChange c;
                    c.offset = static_cast<qint64>(co.value("Offset").toDouble());
                    c.data   = bytesFromJson(co.value("Data").toArray());
                    mi.changes << c;
                }
                list << mi;
            }
            app.exactInfos.insert(e.key(), list);
        }

        const QJsonObject common = o.value("FileCommonModifyInfos").toObject();
        for (auto c = common.constBegin(); c != common.constEnd(); ++c) {
            QList<CommonModifyInfo> list;
            for (const QJsonValue& v : c.value().toArray()) {
                const QJsonObject co = v.toObject();
                CommonModifyInfo ci;
                ci.startVersion = co.value("StartVersion").toString();
                ci.endVersion   = co.value("EndVersion").toString();
                ci.patterns     = patternsFromJson(co.value("ReplacePatterns").toArray());
                if (!ci.patterns.isEmpty()) list << ci;
            }
            app.commonInfos.insert(c.key(), list);
        }

        if (!app.targets.isEmpty()) catalog.apps.insert(app.key, app);
    }
    return catalog;
}

// ============ 特征匹配 ============

QList<qint64> fuzzyMatchAll(const QByteArray& content, const QByteArray& pattern)
{
    QList<qint64> out;
    if (pattern.isEmpty() || content.size() < pattern.size()) return out;

    int headOffset = 0;
    const QByteArray head = longestFixedRun(pattern, &headOffset);
    const qint64 lastStart = content.size() - pattern.size();

    auto first = content.constData();
    auto last  = first + content.size();
    std::boyer_moore_searcher searcher(head.constData(), head.constData() + head.size());
    auto it = std::search(first, last, searcher);
    while (it != last) {
        const qint64 headIndex = it - first;
        const qint64 index = headIndex - headOffset;
        if (index >= 0 && index <= lastStart &&
            (head.size() == pattern.size() || wildcardEqual(content, index, pattern))) {
            out << index;
        }
        // 从下一个位置继续
        it = std::search(it + 1, last, searcher);
    }
    return out;
}

FindResult findChanges(const QString& filePath,
                       const QList<ReplacePattern>& patterns,
                       const QStringList& categories)
{
    FindResult res;
    QByteArray content;
    if (!readFile(filePath, &content)) {
        res.error = FindError::FileRead;
        res.message = QStringLiteral("无法读取文件：%1").arg(filePath);
        return res;
    }

    qint64 matchNum = 0;
    for (const ReplacePattern& p : patterns) {
        if (!categories.isEmpty() && !categories.contains(p.category)) continue;
        const QList<qint64> hits = fuzzyMatchAll(content, p.search);
        matchNum += hits.size();
        for (const qint64 idx : hits) {
            if (!wildcardEqual(content, idx, p.replace)) {
                Change c;
                c.offset = idx;
                c.data   = mergedReplace(content, idx, p.replace);
                res.changes << c;
            }
        }
    }
    res.matchCount = matchNum;

    const qint64 expected = [&] {
        qint64 n = 0;
        for (const ReplacePattern& p : patterns) {
            if (!categories.isEmpty() && !categories.contains(p.category)) continue;
            ++n;
        }
        return n;
    }();

    if (matchNum < expected) {
        // 判断是「已安装」还是「部分安装 / 特征变化」
        for (const ReplacePattern& p : patterns) {
            if (allReplaced(content, p)) {
                res.installedCategories << p.category;
            }
        }
        res.installedCategories.removeDuplicates();
        if (static_cast<int>(res.installedCategories.size()) ==
            [&] { int n = 0; for (const ReplacePattern& p : patterns) if (categories.isEmpty() || categories.contains(p.category)) ++n; return n; }()) {
            res.error = FindError::AlreadyInstalled;
            res.message = QStringLiteral("所选功能已全部安装");
        } else if (!res.installedCategories.isEmpty()) {
            res.error = FindError::PartiallyInstalled;
            res.message = QStringLiteral("部分功能已安装：%1").arg(res.installedCategories.join("、"));
        } else {
            res.error = FindError::UnexpectedMatchCount;
            res.message = QStringLiteral("特征码匹配数 %1 与期望 %2 不一致（版本可能过新，或 DLL 已被其他补丁修改）")
                              .arg(matchNum).arg(expected);
        }
        return res;
    }

    if (matchNum != res.changes.size()) {
        res.error = FindError::PartiallyInstalled;
        res.message = QStringLiteral("部分特征已被替换，请确认是否使用过其他补丁");
        res.changes.clear();
        return res;
    }
    return res;
}

// ============ 版本与校验 ============

int compareVersion(const QString& a, const QString& b)
{
    const QStringList pa = a.split(QLatin1Char('.'));
    const QStringList pb = b.split(QLatin1Char('.'));
    const int n = qMax(pa.size(), pb.size());
    for (int i = 0; i < n; ++i) {
        const int va = i < pa.size() ? pa[i].toInt() : 0;
        const int vb = i < pb.size() ? pb[i].toInt() : 0;
        if (va != vb) return va < vb ? -1 : 1;
    }
    return 0;
}

QString fileVersion(const QString& path)
{
#ifdef _WIN32
    const QString abs = QFileInfo(path).absoluteFilePath();
    const DWORD size = GetFileVersionInfoSizeW(
        reinterpret_cast<LPCWSTR>(abs.utf16()), nullptr);
    if (size == 0) return {};
    QByteArray buf(static_cast<int>(size), 0);
    if (!GetFileVersionInfoW(reinterpret_cast<LPCWSTR>(abs.utf16()),
                             0, size, buf.data())) {
        return {};
    }
    VS_FIXEDFILEINFO* info = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), L"\\",
                        reinterpret_cast<void**>(&info), &len) || !info) {
        return {};
    }
    return QStringLiteral("%1.%2.%3.%4")
        .arg(HIWORD(info->dwFileVersionMS)).arg(LOWORD(info->dwFileVersionMS))
        .arg(HIWORD(info->dwFileVersionLS)).arg(LOWORD(info->dwFileVersionLS));
#else
    Q_UNUSED(path);
    return {};
#endif
}

QString fileSha1(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha1);
    constexpr qint64 kChunk = 4 * 1024 * 1024;
    while (!f.atEnd()) {
        const QByteArray chunk = f.read(kChunk);
        if (chunk.isEmpty()) break;
        hash.addData(chunk);
    }
    return QString::fromLatin1(hash.result().toHex()).toLower();
}

// ============ 备份与原子写入 ============

QString backupPathFor(const QString& filePath) { return filePath + QStringLiteral(".weiya.bak"); }

static QString manifestPathFor(const QString& filePath)
{
    return backupPathFor(filePath) + QStringLiteral(".json");
}

bool backupFile(const QString& filePath, QString* backupPath, QString* error)
{
    const QString bak = backupPathFor(filePath);
    const QString version = fileVersion(filePath);
    const QString sha1 = fileSha1(filePath);

    // 已有同版本备份则不覆盖；版本不同说明应用已更新，重新备份
    if (!QFileInfo::exists(manifestPathFor(bak))) {
        QFile mf(manifestPathFor(bak));
        if (mf.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(mf.readAll()).object();
            if (o.value("version").toString() == version &&
                o.value("sha1").toString() == sha1) {
                if (backupPath) *backupPath = bak;
                return true;
            }
        }
    }

    // QFile::copy 不会覆盖已存在文件：先删除旧备份再写入
    if (QFileInfo::exists(bak) && !QFile::remove(bak)) {
        if (error) *error = QStringLiteral("备份失败：无法清理旧备份 %1（文件被占用？）").arg(bak);
        return false;
    }
    if (!QFile::copy(filePath, bak)) {
        if (error) *error = QStringLiteral("备份失败：无法写入 %1").arg(bak);
        return false;
    }

    QJsonObject m;
    m["file"]     = filePath;
    m["version"]  = version;
    m["sha1"]     = sha1;
    m["backedUpAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    QFile mf(manifestPathFor(bak));
    if (mf.open(QIODevice::WriteOnly)) {
        mf.write(QJsonDocument(m).toJson(QJsonDocument::Compact));
    }
    if (backupPath) *backupPath = bak;
    return true;
}

bool applyChangesAtomic(const QString& filePath, const QList<Change>& changes,
                        QString* error)
{
    // 1) 读取并应用全部变更到内存
    QByteArray content;
    if (!readFile(filePath, &content)) {
        if (error) *error = QStringLiteral("无法读取目标文件");
        return false;
    }
    for (const Change& c : changes) {
        if (c.offset < 0 || c.offset + c.data.size() > content.size()) {
            if (error) *error = QStringLiteral("变更偏移越界：%1").arg(c.offset);
            return false;
        }
        std::memcpy(content.data() + c.offset, c.data.constData(),
                    static_cast<size_t>(c.data.size()));
    }

    // 2) 写同目录临时文件
    const QString tmp = filePath + QStringLiteral(".weiya-tmp");
    {
        QFile tf(tmp);
        if (!tf.open(QIODevice::WriteOnly)) {
            if (error) *error = QStringLiteral("无法写入临时文件（权限不足？）");
            return false;
        }
        tf.write(content);
        tf.flush();
    }

    // 3) 原子替换（保留原文件属性 / ACL），失败时清理临时文件
#ifdef _WIN32
    QFile::setPermissions(tmp, QFile::permissions(filePath));
    const bool ok = ReplaceFileW(
        reinterpret_cast<LPCWSTR>(filePath.utf16()),
        reinterpret_cast<LPCWSTR>(tmp.utf16()),
        nullptr, REPLACEFILE_IGNORE_MERGE_ERRORS, 0, 0) != FALSE;
    if (!ok) {
        QFile::remove(tmp);
        if (error) *error = QStringLiteral("替换文件失败（目标是否正在运行？）错误码 %1")
                              .arg(static_cast<int>(GetLastError()));
        return false;
    }
    return true;
#else
    QFile::remove(filePath);
    const bool ok = QFile::rename(tmp, filePath);
    if (!ok && error) *error = QStringLiteral("替换文件失败");
    return ok;
#endif
}

bool verifyAgainstBackup(const QString& filePath, const QList<Change>& changes,
                         QString* error)
{
    const QString bak = backupPathFor(filePath);
    QByteArray before, after;
    if (!readFile(bak, &before) || !readFile(filePath, &after)) {
        if (error) *error = QStringLiteral("校验失败：无法读取文件或备份");
        return false;
    }
    if (before.size() != after.size()) {
        if (error) *error = QStringLiteral("校验失败：文件大小发生变化");
        return false;
    }

    // 期望差异集：每个变更中与备份不同的字节位置
    QSet<qint64> expected;
    for (const Change& c : changes) {
        for (int i = 0; i < c.data.size(); ++i) {
            const qint64 pos = c.offset + i;
            if (pos < 0 || pos >= before.size()) {
                if (error) *error = QStringLiteral("校验失败：变更偏移越界");
                return false;
            }
            if (before[pos] != c.data[i]) expected.insert(pos);
        }
    }

    qint64 diffCount = 0;
    for (qint64 i = 0; i < before.size(); ++i) {
        if (before[i] == after[i]) continue;
        ++diffCount;
        if (!expected.contains(i)) {
            if (error) *error = QStringLiteral("校验失败：出现计划外差异 @%1").arg(i);
            return false;
        }
    }

    // 期望的每个差异位都必须真的不同，且当前值等于变更字节
    for (const Change& c : changes) {
        for (int i = 0; i < c.data.size(); ++i) {
            const qint64 pos = c.offset + i;
            if (before[pos] != c.data[i] && after[pos] != c.data[i]) {
                if (error) *error = QStringLiteral("校验失败：@%1 写入值不符").arg(pos);
                return false;
            }
        }
    }

    if (diffCount != static_cast<qint64>(expected.size())) {
        if (error) *error = QStringLiteral("校验失败：差异数 %1 与期望 %2 不符")
                              .arg(diffCount).arg(expected.size());
        return false;
    }
    return true;
}

bool restoreBackup(const QString& filePath, QString* error)
{
    const QString bak = backupPathFor(filePath);
    if (!QFileInfo::exists(bak)) {
        if (error) *error = QStringLiteral("备份文件不存在：%1").arg(bak);
        return false;
    }
    const QString curVersion  = fileVersion(filePath);
    const QString bakVersion  = fileVersion(bak);
    if (!curVersion.isEmpty() && !bakVersion.isEmpty() && curVersion != bakVersion) {
        if (error) *error = QStringLiteral("当前文件版本 %1 与备份版本 %2 不一致，为安全起见拒绝还原")
                              .arg(curVersion, bakVersion);
        return false;
    }
    // QFile::copy 不会覆盖已存在文件：先删除目标再写回
    if (QFileInfo::exists(filePath) && !QFile::remove(filePath)) {
        if (error) *error = QStringLiteral("还原失败：无法替换 %1（目标应用是否正在运行？）").arg(filePath);
        return false;
    }
    if (!QFile::copy(bak, filePath)) {
        if (error) *error = QStringLiteral("还原失败：无法写回 %1").arg(filePath);
        return false;
    }
    return true;
}

// ============ 安装路径发现 ============

QString detectInstallPath(const AppPatchInfo& app)
{
    struct Probe { QString wowKey; QString key; QString relDefault; bool subdir; };
    static const QHash<QString, Probe> kProbes = {
        { QStringLiteral("Wechat"), { QStringLiteral("WeChat"), QStringLiteral("Wechat"),
                                      QStringLiteral("Tencent/WeChat"), true } },
        { QStringLiteral("Weixin"), { QStringLiteral("Weixin"), QStringLiteral("Weixin"),
                                      QStringLiteral("Tencent/Weixin"), true } },
        { QStringLiteral("QQNT"),   { QStringLiteral("QQ"), QStringLiteral("QQNT"),
                                      QStringLiteral("Tencent/QQNT"), false } },
        { QStringLiteral("TIM"),    { QStringLiteral("TIM"), QStringLiteral("TIM"),
                                      QStringLiteral("Tencent/TIM"), false } },
    };
    const Probe probe = kProbes.value(app.key);
    if (!probe.wowKey.isEmpty()) {
        const QString reg = registryInstallDir(probe.wowKey, probe.key);
        if (!reg.isEmpty()) {
            const QString real = probe.subdir ? newestSubdirWithTargets(reg, app) : reg;
            if (dirContainsTargets(real, app)) return real;
        }
    }
    for (const QString& dir : defaultInstallDirs(probe.relDefault.isEmpty()
                                                 ? QStringLiteral("Tencent/") + app.name
                                                 : probe.relDefault)) {
        const QString real = probe.subdir ? newestSubdirWithTargets(dir, app) : dir;
        if (dirContainsTargets(real, app)) return real;
    }
    return {};
}

// ============ 运行状态 ============

bool isAnyProcessRunning(const QStringList& processNames)
{
#ifdef _WIN32
    if (processNames.isEmpty()) return false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            const QString name = QString::fromWCharArray(pe.szExeFile);
            if (processNames.contains(name, Qt::CaseInsensitive)) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
#else
    Q_UNUSED(processNames);
    return false;
#endif
}

QStringList guardProcessesFor(const QString& appKey)
{
    static const QHash<QString, QStringList> kMap = {
        { QStringLiteral("Wechat"), { QStringLiteral("WeChat.exe") } },
        { QStringLiteral("Weixin"), { QStringLiteral("Weixin.exe"), QStringLiteral("WeChat.exe") } },
        { QStringLiteral("QQNT"),   { QStringLiteral("QQ.exe") } },
        { QStringLiteral("TIM"),    { QStringLiteral("TIM.exe") } },
    };
    return kMap.value(appKey);
}

// ============ 状态评估 ============

AppEval evaluateApp(const AppPatchInfo& app, const QString& installPath,
                    const QStringList& wantCategories)
{
    AppEval ev;
    ev.appKey  = app.key;
    ev.appName = app.name;
    ev.installPath = installPath;
    ev.pathDetected = !installPath.isEmpty();

    for (const TargetInfo& t : app.targets) {
        FileEval fe;
        fe.fileName = t.name;
        fe.filePath = resolveVersionedPath(installPath, t.relativePath);
        if (!QFileInfo::exists(fe.filePath)) {
            fe.status = PatchStatus::FileMissing;
            ev.files << fe;
            continue;
        }
        fe.version = fileVersion(fe.filePath);
        fe.sha1    = fileSha1(fe.filePath);

        // 1) 精确 SHA1 补丁（优先级最高）
        const QList<ModifyInfo> exactList = app.exactInfos.value(t.name);
        for (const ModifyInfo& mi : exactList) {
            if (fe.sha1 == mi.sha1After) {
                fe.status = PatchStatus::Installed;
                fe.matchedRange = mi.version;
                break;
            }
            if (fe.sha1 == mi.sha1Before) {
                fe.status = PatchStatus::NotInstalled;
                fe.matchedRange = mi.version;
                break;
            }
        }
        if (fe.status != PatchStatus::Unsupported || !exactList.isEmpty()) {
            ev.files << fe;
            continue;
        }

        // 2) 版本范围特征补丁（按分类独立评估：某一分类特征失配不连累其他分类）
        const QList<CommonModifyInfo> commonList = app.commonInfos.value(t.name);
        bool inAnyRange = false;

        // 目录内所有有界区间的最大上沿，用于判断当前版本是否超出官方实测范围
        QString maxBoundedEnd;
        for (const CommonModifyInfo& ci : commonList) {
            if (ci.endVersion.isEmpty()) continue;
            if (maxBoundedEnd.isEmpty() || compareVersion(ci.endVersion, maxBoundedEnd) > 0)
                maxBoundedEnd = ci.endVersion;
        }

        for (const CommonModifyInfo& ci : commonList) {
            const bool lowerOk = ci.startVersion.isEmpty()
                || (!fe.version.isEmpty() && compareVersion(fe.version, ci.startVersion) > 0);
            const bool upperOk = ci.endVersion.isEmpty()
                || (!fe.version.isEmpty() && compareVersion(fe.version, ci.endVersion) <= 0);
            if (!lowerOk || !upperOk) continue;
            inAnyRange = true;

            const QStringList allCats = filterCategories(ci.patterns, wantCategories);
            qint64 totalMatch = 0;
            qint64 pending = 0;
            bool partially = false;
            for (const QString& cat : allCats) {
                const FindResult fr = findChanges(fe.filePath, ci.patterns, QStringList{cat});
                totalMatch += fr.matchCount;
                pending    += fr.changes.size();
                if (fr.error == FindError::None) {
                    fe.availableCategories << cat;
                } else if (fr.error == FindError::AlreadyInstalled) {
                    fe.installedCategories << cat;
                } else if (fr.error == FindError::PartiallyInstalled) {
                    fe.installedCategories << cat;
                    partially = true;
                } else {
                    fe.unmatchedCategories << cat;
                }
            }
            fe.matchCount   = totalMatch;
            fe.pendingCount = pending;

            if (!fe.availableCategories.isEmpty()) {
                fe.status = PatchStatus::NotInstalled;
            } else if (!fe.installedCategories.isEmpty()) {
                fe.status = partially ? PatchStatus::PartiallyInstalled : PatchStatus::Installed;
            } else {
                fe.status = PatchStatus::OutOfRange;
            }

            // 落入开口规则且版本高于所有有界区间上沿：未在官方实测清单，但特征仍可能命中
            fe.aboveSupportedRange = ci.endVersion.isEmpty()
                && !maxBoundedEnd.isEmpty() && !fe.version.isEmpty()
                && compareVersion(fe.version, maxBoundedEnd) > 0;

            fe.matchedRange = ci.startVersion + QStringLiteral(" ~ ")
                + (ci.endVersion.isEmpty() ? QStringLiteral("最新") : ci.endVersion);
            break;
        }
        if (!inAnyRange) fe.status = PatchStatus::OutOfRange;
        ev.files << fe;
    }

    // 应用版本取第一个有效文件版本
    for (const FileEval& fe : ev.files) {
        if (!fe.version.isEmpty()) { ev.version = fe.version; break; }
    }
    return ev;
}

} // namespace dc::treasure
