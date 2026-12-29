#include <QApplication>
#include <QCommandLineParser>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QTextStream>
#include <QTimer>
#include <QLocalServer>
#include <QLocalSocket>
#include "mainwindow.h"
#include "apptheme.h"
#include "theme.h"
#include "filesystemutil.h"
#include "splashscreen.h"
#include "ruleconfig.h"
#include "cleaner/cleaner.h"
#include "scanner/basescanner.h"
#include "scanner/emptyfolderscanner.h"
#include "scanner/junkfilescanner.h"
#include "scanner/largefilescanner.h"
#include "scanner/duplicatefilescanner.h"
#include "scanner/similarimagescanner.h"
#include "scanner/idlefilescanner.h"
#include "scanner/shortcutscanner.h"
#include "scanner/chatcachescanner.h"
#include "scanner/privacytracescanner.h"

namespace {

// 命令行模式默认清理的安全细分类（可再生缓存，无需人工判断）
QSet<dc::SubCategory> cliSafeSubs(bool deep)
{
    QSet<dc::SubCategory> subs = {
        dc::SubCategory::TempFile,
        dc::SubCategory::Prefetch,
        dc::SubCategory::LogFile,
        dc::SubCategory::CrashDump,
        dc::SubCategory::Thumbnail,
        dc::SubCategory::RecycleBin,
        dc::SubCategory::BrowserChrome,
        dc::SubCategory::BrowserEdge,
        dc::SubCategory::BrowserFirefox,
        dc::SubCategory::UpdateCache,
        dc::SubCategory::DevCache,
        dc::SubCategory::ChatCache,
        dc::SubCategory::SiteData,
    };
    if (deep) {
        subs << dc::SubCategory::EmptyFolder
             << dc::SubCategory::BrokenShortcut
             << dc::SubCategory::PrivacyTrace
             << dc::SubCategory::LargeFile
             << dc::SubCategory::DuplicateFile
             << dc::SubCategory::SimilarImage
             << dc::SubCategory::IdleActive
             << dc::SubCategory::IdleLow
             << dc::SubCategory::IdleOld
             << dc::SubCategory::IdleStale;
    }
    return subs;
}

int runCli(const QCommandLineParser& parser, const QString& drive,
           const QString& outFile)
{
    const bool asJson  = parser.isSet("json");
    const bool doClean = parser.isSet("clean");
    const bool deep    = parser.isSet("deep");

    // 细分类：--subs 指定时按显示名匹配，否则用安全默认集
    QSet<dc::SubCategory> enabled;
    if (parser.isSet("subs")) {
        const QStringList names = parser.value("subs").split(",", Qt::SkipEmptyParts);
        for (const QString& n : names) {
            bool hit = false;
            for (int i = 0; i < 64; ++i) {
                const auto sub = static_cast<dc::SubCategory>(i);
                if (dc::subCategoryName(sub) == n.trimmed()) {
                    enabled << sub;
                    hit = true;
                    break;
                }
            }
            if (!hit) {
                QTextStream(stderr) << "未知细分类: " << n << "\n";
                return 2;
            }
        }
    } else {
        enabled = cliSafeSubs(deep);
    }

    const QStringList roots = drive.isEmpty()
        ? dc::fsutil::listScannableRoots()
        : QStringList{ drive + "/" };
    // 遍历型扫描器收口到用户侧目录，不遍历系统盘与程序目录。
    const QStringList userRoots = dc::fsutil::listUserScanRoots();

    QList<dc::BaseScanner*> scanners;
    scanners << new dc::JunkFileScanner()
             << new dc::ChatCacheScanner();
    if (deep) {
        scanners << new dc::EmptyFolderScanner()
                 << new dc::ShortcutScanner()
                 << new dc::PrivacyTraceScanner()
                 << new dc::LargeFileScanner()
                 << new dc::DuplicateFileScanner()
                 << new dc::SimilarImageScanner()
                 << new dc::IdleFileScanner();
    }

    const dc::rules::ScanThresholds th = dc::rules::loadScanThresholds();
    QList<dc::ResultItem> items;
    for (dc::BaseScanner* s : scanners) {
        s->setRoots(roots);
        s->setEnabledSubs(enabled);
        // 遍历型扫描器收口到用户侧根目录。
        if (dynamic_cast<dc::LargeFileScanner*>(s) ||
            dynamic_cast<dc::DuplicateFileScanner*>(s) ||
            dynamic_cast<dc::SimilarImageScanner*>(s) ||
            dynamic_cast<dc::IdleFileScanner*>(s) ||
            dynamic_cast<dc::EmptyFolderScanner*>(s)) {
            s->setRoots(userRoots);
        }
        if (auto* lfs = dynamic_cast<dc::LargeFileScanner*>(s)) {
            lfs->setMinSizeMB(th.largeFileMinMB);
            lfs->setTopN(th.largeFileTopN);
        } else if (auto* dfs = dynamic_cast<dc::DuplicateFileScanner*>(s)) {
            dfs->setMinSizeMB(th.duplicateMinMB);
        } else if (auto* idle = dynamic_cast<dc::IdleFileScanner*>(s)) {
            idle->setActiveDays(th.idleActiveDays);
            idle->setLowDays(th.idleLowDays);
            idle->setOldDays(th.idleOldDays);
            idle->setMinSizeMB(th.idleMinMB);
            idle->setTopN(th.idleTopN);
        }
        s->scan(items, nullptr);
        delete s;
    }

    // 路径规范化 + 跨扫描器去重（与界面扫描保持一致）
    {
        QSet<QString> dedup;
        QList<dc::ResultItem> unique;
        for (dc::ResultItem& it : items) {
            if (it.path.isEmpty()) { unique << it; continue; }
            it.path = QDir::toNativeSeparators(it.path);
            if (it.drive.isEmpty()) it.drive = dc::fsutil::driveOf(it.path);
            const QString key = QString::number(static_cast<int>(it.category)) + "|"
                + QString::number(static_cast<int>(it.subCategory)) + "|"
                + QDir::cleanPath(it.path).toLower();
            if (dedup.contains(key)) continue;
            dedup.insert(key);
            unique << it;
        }
        items = unique;
    }

    // 只保留勾选的细分类条目 + 盘符过滤
    QList<dc::ResultItem> kept;
    for (const dc::ResultItem& it : items) {
        if (!enabled.contains(it.subCategory)) continue;
        if (!drive.isEmpty() && !it.drive.isEmpty() && it.drive != drive) continue;
        kept << it;
    }
    items = kept;

    qint64 totalBytes = 0;
    for (const dc::ResultItem& it : items) totalBytes += it.sizeBytes;

    // 先执行清理（选中全部扫描结果），再生成输出，报告里带上清理结果
    dc::CleanReport report;
    if (doClean) {
        for (dc::ResultItem& it : items) it.selected = true;
        dc::Cleaner cleaner;
        report = cleaner.clean(items);
    }

    QString output;
    if (asJson) {
        QJsonArray arr;
        for (const dc::ResultItem& it : items) {
            QJsonObject o;
            o["sub"]   = dc::subCategoryName(it.subCategory);
            o["path"]  = it.path;
            o["size"]  = QString::number(it.sizeBytes);
            o["isDir"] = it.isDirectory;
            arr.append(o);
        }
        QJsonObject root;
        root["scannedAt"] = QDateTime::currentDateTime().toString(Qt::ISODate);
        root["drive"]     = drive.isEmpty() ? QString("ALL") : drive;
        root["items"]     = arr;
        root["count"]     = items.size();
        root["totalBytes"] = QString::number(totalBytes);
        if (doClean) {
            root["cleaned"]   = report.success;
            root["cleanFailed"] = report.failed;
            root["freedBytes"] = QString::number(report.freedBytes);
        }
        output = QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Indented));
    } else {
        QTextStream ts(&output);
        ts.setEncoding(QStringConverter::Utf8);
        ts << "扫描完成：" << items.size() << " 项，共 "
           << dc::fsutil::formatSize(totalBytes) << "\n";
        for (const dc::ResultItem& it : items) {
            ts << "[" << dc::subCategoryName(it.subCategory) << "] "
               << dc::fsutil::formatSize(it.sizeBytes) << "  " << it.path << "\n";
        }
        if (doClean) {
            ts << "清理结果：成功 " << report.success
               << " 项，失败 " << report.failed
               << " 项，释放 " << dc::fsutil::formatSize(report.freedBytes) << "\n";
        }
    }

    QTextStream(stdout).setEncoding(QStringConverter::Utf8);
    QTextStream(stdout) << output;
    if (!outFile.isEmpty()) {
        QFile f(outFile);
        if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            f.write(output.toUtf8());
        }
    }
    return 0;
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("WeiYa");
    QApplication::setOrganizationName("WeiYa");
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/icons/app_icon.png")));

    QCommandLineParser parser;
    parser.setApplicationDescription("WeiYa - 本地磁盘清理工具（命令行模式）");
    parser.addHelpOption();
    parser.addOption({{"s", "scan"}, "扫描（默认安全细分类，可配合 --subs / --deep）"});
    parser.addOption({{"c", "clean"}, "清理扫描结果（需同时指定 --yes）"});
    parser.addOption({{"y", "yes"}, "跳过确认，直接执行 --clean"});
    parser.addOption({{"d", "deep"}, "启用深度细分类（大文件 / 重复文件 / 闲置 / 空目录等）"});
    parser.addOption({{"D", "drive"}, "限制盘符（如 C:）", "drive"});
    parser.addOption({{"j", "json"}, "以 JSON 输出结果"});
    parser.addOption({{"o", "out"}, "同时把输出写入文件", "file"});
    parser.addOption(QCommandLineOption(QStringList{"subs"},
                                        "细分类列表（逗号分隔的显示名，覆盖默认集）", "list"));
    parser.addOption(QCommandLineOption(QStringList{"auto-scan"},
                                        "GUI 启动后自动执行一次扫描"));
    parser.process(app);

    const bool cliMode = parser.isSet("scan") || parser.isSet("clean");
    if (cliMode) {
        if (parser.isSet("clean") && !parser.isSet("yes")) {
            QTextStream(stderr) << "--clean 需要同时指定 --yes 确认。\n";
            return 2;
        }
        if (!parser.isSet("scan")) {
            QTextStream(stderr) << "命令行模式需要至少指定 --scan。\n";
            return 2;
        }
        return runCli(parser, parser.value("drive").toUpper(), parser.value("out"));
    }

    // 单实例：已有进程在运行则直接退出，避免重复开窗
    {
        QLocalSocket probe;
        probe.connectToServer(QStringLiteral("WeiYa-SingleInstance"));
        if (probe.waitForConnected(200)) {
            probe.write("focus");
            probe.flush();
            probe.waitForBytesWritten(200);
            return 0;
        }
    }

    auto* instanceServer = new QLocalServer(&app);
    QLocalServer::removeServer(QStringLiteral("WeiYa-SingleInstance"));
    instanceServer->listen(QStringLiteral("WeiYa-SingleInstance"));

    const dc::ThemeConfig cfg = dc::ThemeConfig::load();
    dc::applyTheme(app, cfg);

    // 启动闪屏：照片背景 + 进度动画，主窗口就绪后淡出。
    // 堆对象 + WA_DeleteOnClose：淡出结束由事件循环安全回收，避免与栈析构双重释放。
    auto* splash = new dc::SplashScreen;
    splash->show();
    splash->setProgress(25, QStringLiteral("正在加载界面…"));
    QApplication::processEvents();

    dc::MainWindow window;
    splash->setProgress(70, QStringLiteral("正在初始化功能模块…"));
    QApplication::processEvents();

    // 第二实例启动时唤醒并聚焦已有主窗口
    QObject::connect(instanceServer, &QLocalServer::newConnection, &window, [&window] {
        window.showNormal();
        window.raise();
        window.activateWindow();
    });

    window.show();
    splash->setProgress(100, QStringLiteral("准备好了"));

    // 主窗口显示后淡出闪屏
    splash->fadeOut();

    // 隐藏参数：启动后自动执行一次扫描（用于演示与界面验证）
    if (parser.isSet("auto-scan")) {
        QTimer::singleShot(800, &window, [&window] {
            QMetaObject::invokeMethod(&window, "onScan");
        });
    }

    return app.exec();
}
