#include "junkfilescanner.h"
#include "filesystemutil.h"
#include "junkrules.h"
#include "ruleconfig.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFileInfoList>
#include <QStringList>
#include <QSet>

namespace dc {

namespace {

// 规范化路径：统一分隔符、清理冗余、大小写不敏感，作为跨来源去重键。
QString normKey(const QString& p)
{
    return QDir::cleanPath(QDir::toNativeSeparators(p)).toLower();
}

} // namespace

void JunkFileScanner::scan(QList<ResultItem>& out, ProgressCb cb)
{
    QList<rules::JunkTarget> targets = rules::systemJunkTargets();
    targets += rules::browserCacheTargets();
    targets += rules::devCacheTargets();
    targets += rules::loadExternalJunkTargets();

    // 内置兜底与外置配置可能指向同一目录，按规范化路径去重
    QSet<QString> seen;
    for (int i = targets.size() - 1; i >= 0; --i) {
        const QString key = normKey(targets[i].path);
        if (seen.contains(key)) {
            targets.removeAt(i);
        } else {
            seen.insert(key);
        }
    }

    const int total = targets.size();
    for (int i = 0; i < total; ++i) {
        const rules::JunkTarget& t = targets[i];
        if (!isEnabled(t.sub)) {
            if (cb) cb(total ? int(i * 100.0 / total) : 100);
            continue;
        }
        QFileInfo fi(t.path);

        if (fi.isFile()) {
            ResultItem item;
            item.category   = t.category;
            item.subCategory = t.sub;
            item.path       = QDir::toNativeSeparators(t.path);
            item.sizeBytes  = fi.size();
            item.description = t.description;
            item.isDirectory = false;
            out.push_back(item);
        } else if (fi.isDir()) {
            if (!t.nameFilter.isEmpty()) {
                // 通配文件（如缩略图缓存）：逐条列出
                QDir dir(t.path);
                const QFileInfoList files =
                    dir.entryInfoList(QStringList{t.nameFilter}, QDir::Files);
                for (const QFileInfo& f : files) {
                    ResultItem item;
                    item.category   = t.category;
                    item.subCategory = t.sub;
                    item.path       = QDir::toNativeSeparators(f.absoluteFilePath());
                    item.sizeBytes  = f.size();
                    item.description = t.description;
                    out.push_back(item);
                }
            } else {
                // 目录型垃圾：整目录聚合为一条，清理时整目录删除。
                // 占用大小限深遍历并封顶条目，避免临时目录 / 回收站 / 浏览器缓存内海量
                // 小文件把整轮扫描长时间卡在统计目录大小这一步。
                ResultItem item;
                item.category    = t.category;
                item.subCategory = t.sub;
                item.path        = t.path;
                item.sizeBytes   = fsutil::directorySize(t.path, 5, 20000);
                item.description = t.description;
                item.isDirectory = true;
                out.push_back(item);
            }
        }

        if (cb) cb(total ? int(i * 100.0 / total) : 100);
    }
    if (cb) cb(100);
}

} // namespace dc
