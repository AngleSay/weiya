#include "healthreport.h"
#include "systeminfo.h"
#include "filesystemutil.h"

#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QWidget>
#include <QStringList>
#include <QMap>
#include <QSet>

namespace dc {

namespace {

QString esc(const QString& s)
{
    QString o = s;
    o.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;");
    return o;
}

} // namespace

QString HealthReport::generate(const QList<ResultItem>& items, const Options& opt)
{
    const sysinfo::SysInfo sys = sysinfo::collect();
    const QDateTime now = QDateTime::currentDateTime();

    int safe = 0, caution = 0, locked = 0;
    qint64 safeBytes = 0, cautionBytes = 0, lockedBytes = 0;
    int procCount = 0, startupCount = 0, disableCount = 0;
    qint64 procMem = 0;
    QMap<QString, qint64> bySub;
    QMap<QString, qint64> byDrive;

    for (const ResultItem& it : items) {
        switch (it.risk) {
        case RiskLevel::Safe:    ++safe;    safeBytes    += it.sizeBytes; break;
        case RiskLevel::Caution: ++caution;  cautionBytes += it.sizeBytes; break;
        case RiskLevel::Locked:  ++locked;   lockedBytes  += it.sizeBytes; break;
        }
        bySub[subCategoryName(it.subCategory)] += it.sizeBytes;
        if (!it.drive.isEmpty()) byDrive[it.drive] += it.sizeBytes;

        if (it.category == Category::RunningProcess) {
            ++procCount;
            procMem += it.sizeBytes;
            if (it.advice == Advice::Disable) ++disableCount;
        } else if (it.category == Category::StartupEntry) {
            ++startupCount;
            if (it.advice == Advice::Disable) ++disableCount;
        }
    }

    const int total = safe + caution + locked;
    int health = 100;
    if (total > 0) health = qBound(0, 100 - qMin(40, caution * 2) - qMin(40, locked * 3), 100);

    const bool html = opt.html;
    QStringList lines;

    if (html) {
        lines << "<!DOCTYPE html><html lang=\"zh-CN\"><head><meta charset=\"utf-8\">"
                 "<title>WeiYa 体检报告</title>"
                 "<style>body{font-family:-apple-system,'Segoe UI',sans-serif;margin:0;padding:32px;color:#1B242E;background:#F5F7FA;}"
                 ".card{background:#fff;border-radius:14px;padding:20px 24px;margin-bottom:18px;box-shadow:0 1px 4px rgba(15,35,55,.08);}"
                 "h1{font-size:22px;margin:0 0 6px;}h2{font-size:16px;margin:0 0 12px;}"
                 ".score{font-size:34px;font-weight:700;color:#4C8BF5;}table{border-collapse:collapse;width:100%;}td,th{padding:8px 10px;border-bottom:1px solid #EEF2F6;}"
                 "th{text-align:left;color:#5A6B7B;}</style></head><body>";
        lines << "<div class=\"card\"><h1>WeiYa 设备体检报告</h1>"
                  "<div>生成时间：" + esc(now.toString("yyyy-MM-dd HH:mm:ss")) + "</div>"
                  "<div class=\"score\">健康分 " + QString::number(health) + "</div></div>";
        lines << "<div class=\"card\"><h2>系统信息</h2><table>"
                 "<tr><th>操作系统</th><td>" + esc(sys.osCaption) + "（Build " + esc(sys.osBuild) + "）</td></tr>"
                 "<tr><th>架构</th><td>" + esc(sys.arch) + "</td></tr>"
                 "<tr><th>整机</th><td>" + esc(sys.vendor) + " " + esc(sys.model) + "</td></tr>"
                 "</table></div>";
        lines << "<div class=\"card\"><h2>三笔账概览</h2><table>"
                 "<tr><th>类别</th><th>条数</th><th>占用</th></tr>"
                 "<tr><td>可安全清理</td><td>" + QString::number(safe) + "</td><td>" + esc(fsutil::formatSize(safeBytes)) + "</td></tr>"
                 "<tr><td>待确认</td><td>" + QString::number(caution) + "</td><td>" + esc(fsutil::formatSize(cautionBytes)) + "</td></tr>"
                 "<tr><td>受保护</td><td>" + QString::number(locked) + "</td><td>" + esc(fsutil::formatSize(lockedBytes)) + "</td></tr>"
                 "</table></div>";
        lines << "<div class=\"card\"><h2>后台与自启负载</h2><table>"
                 "<tr><th>运行进程</th><td>" + QString::number(procCount) + " 个，合计内存 " + esc(fsutil::formatSize(procMem)) + "</td></tr>"
                 "<tr><th>开机自启</th><td>" + QString::number(startupCount) + " 项</td></tr>"
                 "<tr><th>可按需禁用候选</th><td>" + QString::number(disableCount) + " 项</td></tr>"
                 "</table></div>";

        lines << "<div class=\"card\"><h2>分类占用分布</h2><table><tr><th>类别</th><th>占用</th></tr>";
        for (auto it = bySub.constBegin(); it != bySub.constEnd(); ++it)
            lines << "<tr><td>" + esc(it.key()) + "</td><td>" + esc(fsutil::formatSize(it.value())) + "</td></tr>";
        lines << "</table></div>";

        lines << "<div class=\"card\"><h2>磁盘分布</h2><table><tr><th>盘符</th><th>占用</th></tr>";
        for (auto it = byDrive.constBegin(); it != byDrive.constEnd(); ++it)
            lines << "<tr><td>" + esc(it.key()) + "</td><td>" + esc(fsutil::formatSize(it.value())) + "</td></tr>";
        lines << "</table></div>";
        lines << "</body></html>";
    } else {
        lines << "# WeiYa 设备体检报告";
        lines << "";
        lines << "- 生成时间：" + now.toString("yyyy-MM-dd HH:mm:ss");
        lines << "- 健康分：**" + QString::number(health) + "**";
        lines << "";
        lines << "## 系统信息";
        lines << "- 操作系统：" + sys.osCaption + "（Build " + sys.osBuild + "）";
        lines << "- 架构：" + sys.arch;
        lines << "- 整机：" + sys.vendor + " " + sys.model;
        lines << "";
        lines << "## 三笔账概览";
        lines << "| 类别 | 条数 | 占用 |";
        lines << "| --- | --- | --- |";
        lines << "| 可安全清理 | " + QString::number(safe) + " | " + fsutil::formatSize(safeBytes) + " |";
        lines << "| 待确认 | " + QString::number(caution) + " | " + fsutil::formatSize(cautionBytes) + " |";
        lines << "| 受保护 | " + QString::number(locked) + " | " + fsutil::formatSize(lockedBytes) + " |";
        lines << "";
        lines << "## 后台与自启负载";
        lines << "- 运行进程：" + QString::number(procCount) + " 个，合计内存 " + fsutil::formatSize(procMem);
        lines << "- 开机自启：" + QString::number(startupCount) + " 项";
        lines << "- 可按需禁用候选：" + QString::number(disableCount) + " 项";
        lines << "";
        lines << "## 分类占用分布";
        for (auto it = bySub.constBegin(); it != bySub.constEnd(); ++it)
            lines << "- " + it.key() + "：" + fsutil::formatSize(it.value());
        lines << "";
        lines << "## 磁盘分布";
        for (auto it = byDrive.constBegin(); it != byDrive.constEnd(); ++it)
            lines << "- " + it.key() + "：" + fsutil::formatSize(it.value());
    }
    return lines.join("\n");
}

QString HealthReport::exportToFile(const QList<ResultItem>& items, QWidget* parent)
{
    const QString stamp = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss");
    const QString htmlPath = QFileDialog::getSaveFileName(
        parent, "导出体检报告", "WeiYa-体检报告-" + stamp + ".html",
        "HTML 文件 (*.html);;Markdown 文件 (*.md)");
    if (htmlPath.isEmpty()) return {};

    const bool md = htmlPath.toLower().endsWith(".md");
    const QString text = generate(items, Options{!md});
    QFile f(htmlPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return {};
    f.write(text.toUtf8());
    f.close();
    return htmlPath;
}

} // namespace dc
