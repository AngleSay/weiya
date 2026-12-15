#include "treasurepanel.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPushButton>
#include <QTextBrowser>
#include <QTimer>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <QFutureWatcher>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace dc {

namespace {

// 补丁数据版本（对应上游 Data/<版本>/patch.json）
const char* kDataVersion = "2.2";

QStringList mirrorUrls()
{
    return {
        QStringLiteral("https://revoke-msg.oss-cn-hangzhou.aliyuncs.com/%1/patch.json").arg(kDataVersion),
        QStringLiteral("https://raw.gitmirror.com/huiyadanli/RevokeMsgPatcher/master/RevokeMsgPatcher.Assistant/Data/%1/patch.json").arg(kDataVersion),
        QStringLiteral("https://cdn.jsdelivr.net/gh/huiyadanli/RevokeMsgPatcher@master/RevokeMsgPatcher.Assistant/Data/%1/patch.json").arg(kDataVersion),
        QStringLiteral("https://raw.githubusercontent.com/huiyadanli/RevokeMsgPatcher/master/RevokeMsgPatcher.Assistant/Data/%1/patch.json").arg(kDataVersion),
    };
}

QString cacheFilePath()
{
#ifdef _WIN32
    const QString base = QDir::homePath() + QStringLiteral("/AppData/Roaming/WeiYa");
#else
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
#endif
    QDir().mkpath(base);
    return base + QStringLiteral("/patch-cache.json");
}

QString statusText(treasure::PatchStatus s)
{
    using treasure::PatchStatus;
    switch (s) {
    case PatchStatus::FileMissing:       return "文件缺失";
    case PatchStatus::Unsupported:       return "暂不支持";
    case PatchStatus::OutOfRange:        return "版本不在支持范围";
    case PatchStatus::NotInstalled:      return "可安装";
    case PatchStatus::Installed:         return "已安装";
    case PatchStatus::PartiallyInstalled: return "部分安装";
    }
    return "未知";
}

QString statusColor(treasure::PatchStatus s)
{
    using treasure::PatchStatus;
    switch (s) {
    case PatchStatus::NotInstalled: return "#0E9F6E";
    case PatchStatus::Installed:    return "#1296DB";
    case PatchStatus::PartiallyInstalled: return "#D97706";
    default:                        return "#8496A9";
    }
}

} // namespace

TreasurePanel::TreasurePanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
    refreshPatchInfo(false);   // 先读缓存立即展示，网络刷新随后
    refreshPatchInfo(true);
}

void TreasurePanel::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("百宝箱", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* hint = new QLabel("特色功能合集。消息防撤回：为 QQ / 微信安装防撤回补丁，对方撤回后消息仍保留。", this);
    hint->setObjectName("secondary");
    layout->addWidget(hint);

    // 补丁信息状态条
    auto* infoCard = new QFrame(this);
    infoCard->setObjectName("card");
    auto* infoRow = new QHBoxLayout(infoCard);
    infoRow->setContentsMargins(16, 10, 16, 10);
    infoRow->setSpacing(10);
    patchStatus_ = new QLabel("正在加载补丁信息…", this);
    patchStatus_->setObjectName("secondary");
    btnRefreshInfo_ = new QPushButton("获取最新补丁信息", this);
    btnRefreshInfo_->setFixedHeight(32);
    infoRow->addWidget(patchStatus_, 1);
    infoRow->addWidget(btnRefreshInfo_);
    layout->addWidget(infoCard);
    connect(btnRefreshInfo_, &QPushButton::clicked, this, [this] { refreshPatchInfo(true); });

    // 应用卡片容器（按补丁目录动态生成）
    cardsHost_ = new QWidget(this);
    cardsLayout_ = new QVBoxLayout(cardsHost_);
    cardsLayout_->setContentsMargins(0, 0, 0, 0);
    cardsLayout_->setSpacing(12);
    layout->addWidget(cardsHost_);

    // 操作日志
    auto* logCard = new QFrame(this);
    logCard->setObjectName("card");
    auto* logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(16, 12, 16, 12);
    auto* logTitle = new QLabel("操作日志", this);
    logTitle->setObjectName("cardTitle");
    log_ = new QTextBrowser(this);
    log_->setMaximumHeight(140);
    logLayout->addWidget(logTitle);
    logLayout->addWidget(log_);
    layout->addWidget(logCard);

    // 提示与免责
    auto* foot = new QLabel(
        "注意：操作前请退出微信 / QQ；安全软件可能拦截 DLL 修改，放行即可；"
        "应用更新后需重新安装补丁。特征数据来自 RevokeMsgPatcher（GPLv3，github.com/huiyadanli/RevokeMsgPatcher）。", this);
    foot->setObjectName("secondary");
    foot->setWordWrap(true);
    layout->addWidget(foot);
    layout->addStretch(0);
}

TreasurePanel::AppRow* TreasurePanel::rowFor(const QString& appKey)
{
    for (AppRow* r : rows_) if (r->appKey == appKey) return r;
    return nullptr;
}

QStringList TreasurePanel::selectedCategoryList(const AppRow* row) const
{
    QStringList cats;
    for (const QCheckBox* c : row->categoryChecks) {
        if (c->isChecked()) cats << c->text();
    }
    return cats;
}

void TreasurePanel::rebuildAppCards()
{
    qDeleteAll(rows_);
    rows_.clear();
    evals_.clear();

    // 清空旧卡片
    while (QLayoutItem* item = cardsLayout_->takeAt(0)) {
        if (QWidget* w = item->widget()) w->deleteLater();
        delete item;
    }

    if (catalog_.isEmpty()) {
        auto* empty = new QLabel("未获取到补丁信息，请点击上方「获取最新补丁信息」。", cardsHost_);
        empty->setObjectName("secondary");
        cardsLayout_->addWidget(empty);
        return;
    }

    for (const treasure::AppPatchInfo& app : catalog_.apps) {
        auto* card = new QFrame(cardsHost_);
        card->setObjectName("card");
        auto* cardLayout = new QVBoxLayout(card);
        cardLayout->setContentsMargins(16, 14, 16, 14);
        cardLayout->setSpacing(10);

        auto* headRow = new QHBoxLayout;
        auto* title = new QLabel(app.name, card);
        title->setObjectName("cardTitle");
        auto* status = new QLabel("检测中…", card);
        status->setObjectName("secondary");
        headRow->addWidget(title);
        headRow->addStretch(1);
        headRow->addWidget(status);
        cardLayout->addLayout(headRow);

        auto* pathRow = new QHBoxLayout;
        auto* pathLabel = new QLabel("安装路径：检测中…", card);
        pathLabel->setObjectName("secondary");
        pathLabel->setWordWrap(true);
        auto* btnBrowse = new QPushButton("浏览…", card);
        btnBrowse->setFixedHeight(30);
        pathRow->addWidget(pathLabel, 1);
        pathRow->addWidget(btnBrowse);
        cardLayout->addLayout(pathRow);

        auto* catRow = new QHBoxLayout;
        catRow->setSpacing(16);
        cardLayout->addLayout(catRow);

        auto* btnRow = new QHBoxLayout;
        auto* btnPatch = new QPushButton("安装补丁", card);
        btnPatch->setObjectName("primary");
        btnPatch->setFixedHeight(34);
        auto* btnRestore = new QPushButton("还原备份", card);
        btnRestore->setFixedHeight(34);
        btnRow->addWidget(btnPatch);
        btnRow->addWidget(btnRestore);
        btnRow->addStretch(1);
        cardLayout->addLayout(btnRow);

        AppRow* row = new AppRow{app.key, title, status, pathLabel, {}, btnPatch, btnRestore, btnBrowse, card};
        rows_ << row;

        // 动态功能分类（初始为空，评估后生成）
        connect(btnPatch, &QPushButton::clicked, this, [this, key = app.key] { installPatch(key); });
        connect(btnRestore, &QPushButton::clicked, this, [this, key = app.key] { restorePatch(key); });
        connect(btnBrowse, &QPushButton::clicked, this, [this, row] {
            const QString dir = QFileDialog::getExistingDirectory(this, "选择安装目录", row->path->text());
            if (!dir.isEmpty()) {
                // 评估时优先使用手动路径
                auto it = catalog_.apps.find(row->appKey);
                if (it != catalog_.apps.end()) {
                    treasure::AppEval ev = treasure::evaluateApp(*it, dir, {});
                    evals_[row->appKey] = ev;
                    onEvalFinished();
                }
            }
        });

        cardsLayout_->addWidget(card);
    }
    cardsLayout_->addStretch(1);
    evaluateAll();
}

void TreasurePanel::refreshPatchInfo(bool forceNetwork)
{
    // 已有请求进行中：非强制请求忽略；强制请求置标志并中止，等中止信号返回后统一重启
    if (currentReply_) {
        if (!forceNetwork) return;
        pendingRestart_ = true;
        currentReply_->abort();
        return;
    }

    // 非强制刷新：先尝试本地缓存，命中则立即展示（网络静默刷新仍随后进行）
    if (!forceNetwork) {
        QFile f(cacheFilePath());
        if (f.open(QIODevice::ReadOnly)) {
            QString err;
            const treasure::PatchCatalog c = treasure::parsePatchCatalog(f.readAll(), &err);
            if (!c.isEmpty()) {
                catalog_ = c;
                setPatchInfoStatus(QStringLiteral("补丁信息已加载（数据日期 %1）").arg(c.patchVersion));
                rebuildAppCards();
                return;
            }
        }
        // 缓存不可用：回落到网络
    }

    setPatchInfoStatus(forceNetwork ? "正在获取最新补丁信息…" : "本地无缓存，正在获取补丁信息…");
    startFetch(0);
}

void TreasurePanel::startFetch(int mirrorIndex)
{
    if (!nam_) nam_ = new QNetworkAccessManager(this);
    mirrorIndex_ = mirrorIndex;
    QNetworkRequest req{QUrl(mirrorUrls().at(mirrorIndex_))};
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  "Mozilla/5.0 (Windows NT 10.0; Win64; x64) WeiYa");
    currentReply_ = nam_->get(req);
    connect(currentReply_, &QNetworkReply::finished, this, &TreasurePanel::onFetchFinished);
}

void TreasurePanel::onFetchFinished()
{
    auto* reply = qobject_cast<QNetworkReply*>(sender());
    if (!reply) return;
    currentReply_ = nullptr;

    // 强制刷新触发的中止：丢弃旧请求，从首个镜像重新获取
    if (reply->error() == QNetworkReply::OperationCanceledError && pendingRestart_) {
        pendingRestart_ = false;
        reply->deleteLater();
        startFetch(0);
        return;
    }

    const QByteArray data = reply->readAll();
    const bool ok = reply->error() == QNetworkReply::NoError
        && data.contains("LatestVersion");
    reply->deleteLater();

    if (!ok) {
        if (mirrorIndex_ + 1 < mirrorUrls().size()) {
            setPatchInfoStatus(QStringLiteral("镜像源 %1 失败，正在尝试下一个…").arg(mirrorIndex_ + 1));
            startFetch(mirrorIndex_ + 1);
            return;
        }
        setPatchInfoStatus("获取补丁信息失败（网络不可用？），使用本地缓存。");
        QFile f(cacheFilePath());
        if (f.open(QIODevice::ReadOnly)) {
            QString err;
            const treasure::PatchCatalog c = treasure::parsePatchCatalog(f.readAll(), &err);
            if (!c.isEmpty()) {
                catalog_ = c;
                rebuildAppCards();
            }
        }
        return;
    }

    // 成功：写缓存 + 重建
    QFile f(cacheFilePath());
    if (f.open(QIODevice::WriteOnly)) f.write(data);

    QString err;
    const treasure::PatchCatalog c = treasure::parsePatchCatalog(data, &err);
    if (c.isEmpty()) {
        setPatchInfoStatus("补丁信息内容异常：" + err);
        return;
    }
    catalog_ = c;
    setPatchInfoStatus(QStringLiteral("补丁信息获取成功（数据日期 %1，程序版本 %2）")
                           .arg(c.patchVersion, c.latestVersion));
    rebuildAppCards();
}

void TreasurePanel::evaluateAll()
{
    if (evaluating_ || catalog_.isEmpty()) return;
    evaluating_ = true;

    // 快照目录：worker 线程操作隐式共享副本，主线程后续赋值不影响其数据
    const treasure::PatchCatalog snapshot = catalog_;

    using Watcher = QFutureWatcher<EvalMap>;
    Watcher* watcher = new Watcher(this);
    connect(watcher, &Watcher::finished, this, [this, watcher] {
        evaluating_ = false;
        evals_ = watcher->result();   // 跨线程结果传递（信号槽自带同步）
        watcher->deleteLater();
        onEvalFinished();
    });
    watcher->setFuture(QtConcurrent::run([snapshot]() -> EvalMap {
        EvalMap out;
        for (auto it = snapshot.apps.constBegin(); it != snapshot.apps.constEnd(); ++it) {
            const QString path = treasure::detectInstallPath(it.value());
            out[it.key()] = treasure::evaluateApp(it.value(), path, {});
        }
        return out;
    }));
}

void TreasurePanel::onEvalFinished()
{
    for (AppRow* row : rows_) {
        const auto it = evals_.constFind(row->appKey);
        if (it == evals_.constEnd()) continue;
        const treasure::AppEval& ev = it.value();

        // 标题与状态
        QString titleText = ev.appName;
        if (!ev.version.isEmpty()) titleText += QStringLiteral("  %1").arg(ev.version);
        row->title->setText(titleText);

        if (!ev.pathDetected) {
            row->status->setText("未安装该应用");
            row->path->setText("安装路径：未检测到，可手动选择");
            row->btnPatch->setEnabled(false);
            row->btnRestore->setEnabled(false);
            continue;
        }
        row->path->setText(QStringLiteral("安装路径：%1").arg(ev.installPath));

        // 汇总各文件状态（取最需关注的一个）
        treasure::PatchStatus worst = treasure::PatchStatus::Installed;
        QStringList cats;
        bool anyPending = false;
        QString range;
        QStringList installedCats;
        for (const treasure::FileEval& fe : ev.files) {
            using treasure::PatchStatus;
            if (fe.status == PatchStatus::NotInstalled) {
                worst = PatchStatus::NotInstalled;
                anyPending = true;
                for (const QString& c : fe.availableCategories) if (!cats.contains(c)) cats << c;
            } else if (fe.status == PatchStatus::PartiallyInstalled &&
                       worst == PatchStatus::Installed) {
                worst = PatchStatus::PartiallyInstalled;
            } else if (fe.status == PatchStatus::OutOfRange &&
                       (worst == PatchStatus::Installed || worst == PatchStatus::PartiallyInstalled)) {
                worst = PatchStatus::OutOfRange;
            } else if (fe.status == PatchStatus::FileMissing) {
                worst = PatchStatus::FileMissing;
            }
            if (!fe.matchedRange.isEmpty() && range.isEmpty()) range = fe.matchedRange;
            for (const QString& c : fe.installedCategories)
                if (!installedCats.contains(c)) installedCats << c;
        }
        if (anyPending) {
            worst = treasure::PatchStatus::NotInstalled;
        } else if (!installedCats.isEmpty()) {
            worst = treasure::PatchStatus::Installed;
        }

        row->status->setText(QStringLiteral("%1%2")
            .arg(statusText(worst),
                 worst == treasure::PatchStatus::Installed && !installedCats.isEmpty()
                     ? QStringLiteral("（%1）").arg(installedCats.join("、")) : QString()));
        row->status->setStyleSheet(QString("color: %1; font-weight: 600;").arg(statusColor(worst)));

        // 动态生成功能分类勾选
        for (QCheckBox* c : row->categoryChecks) {
            c->setParent(nullptr);
            c->deleteLater();
        }
        row->categoryChecks.clear();
        // 重新填充分类行
        if (auto* cardLayout = qobject_cast<QVBoxLayout*>(row->card->layout())) {
            if (auto* catRow = qobject_cast<QHBoxLayout*>(cardLayout->itemAt(2)->layout())) {
                while (QLayoutItem* ci = catRow->takeAt(0)) { delete ci; }
                if (cats.isEmpty()) {
                    auto* l = new QLabel("无可选功能", row->card);
                    l->setObjectName("secondary");
                    catRow->addWidget(l);
                } else {
                    for (const QString& c : cats) {
                        auto* chk = new QCheckBox(c, row->card);
                        chk->setChecked(c == QStringLiteral("防撤回") || cats.size() == 1);
                        row->categoryChecks << chk;
                        catRow->addWidget(chk);
                    }
                }
                catRow->addStretch(1);
            }
        }

        row->btnPatch->setEnabled(anyPending);
        row->btnRestore->setEnabled(QFileInfo::exists(treasure::backupPathFor(ev.files.isEmpty() ? QString() : ev.files.first().filePath)));
    }
}

void TreasurePanel::installPatch(const QString& appKey)
{
    const auto it = catalog_.apps.constFind(appKey);
    if (it == catalog_.apps.constEnd()) return;
    const treasure::AppPatchInfo app = it.value();
    AppRow* row = rowFor(appKey);
    if (!row) return;

    // 1) 运行检查
    const QStringList procs = treasure::guardProcessesFor(appKey);
    if (treasure::isAnyProcessRunning(procs)) {
        QMessageBox::warning(this, "无法安装",
            QStringLiteral("检测到 %1 正在运行，请先完全退出后再安装补丁。").arg(procs.join(" / ")));
        return;
    }

    const QStringList cats = selectedCategoryList(row);
    if (cats.isEmpty()) {
        QMessageBox::information(this, "提示", "请先勾选要安装的功能。");
        return;
    }

    const auto eit = evals_.constFind(appKey);
    if (eit == evals_.constEnd()) return;
    const treasure::AppEval ev = eit.value();

    const int ret = QMessageBox::question(
        this, "确认安装防撤回",
        QStringLiteral("将为 %1 安装所选功能：%2。\n\n"
                       "操作会修改应用目录下的 %3，已做备份并可随时还原；"
                       "安全软件提示时请选择放行。是否继续？")
            .arg(ev.appName, cats.join("、"),
                 [&] { QStringList n; for (const auto& t : app.targets) n << t.name; return n.join("、"); }()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    row->btnPatch->setEnabled(false);
    log(QStringLiteral("==== 开始为 %1 安装补丁（%2）====").arg(ev.appName, cats.join("、")));

    QFutureWatcher<bool>* watcher = new QFutureWatcher<bool>(this);
    connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher, appKey, row] {
        watcher->deleteLater();
        const bool ok = watcher->result();
        log(ok ? QStringLiteral("==== 安装完成 ====") : QStringLiteral("==== 安装未完成，详见上方日志 ===="));
        evaluateAll();
        Q_UNUSED(row);
    });
    watcher->setFuture(QtConcurrent::run([this, app, ev, cats]() -> bool {
        bool allOk = true;
        for (const treasure::FileEval& fe : ev.files) {
            if (fe.status != treasure::PatchStatus::NotInstalled) continue;
            log(QStringLiteral("[%1] 开始处理…").arg(fe.fileName));

            // 定位该文件命中的特征集
            const QList<treasure::CommonModifyInfo> infos = app.commonInfos.value(fe.fileName);
            bool done = false;
            for (const treasure::CommonModifyInfo& ci : infos) {
                if (fe.matchedRange != ci.startVersion + QStringLiteral(" ~ ")
                        + (ci.endVersion.isEmpty() ? QStringLiteral("最新") : ci.endVersion)) {
                    continue;
                }
                const treasure::FindResult fr = treasure::findChanges(fe.filePath, ci.patterns, cats);
                if (fr.error != treasure::FindError::None) {
                    log(QStringLiteral("[%1] 特征匹配失败：%2").arg(fe.fileName, fr.message));
                    allOk = false;
                    break;
                }
                QString err;
                if (!treasure::backupFile(fe.filePath, nullptr, &err)) {
                    log(QStringLiteral("[%1] %2").arg(fe.fileName, err));
                    allOk = false;
                    break;
                }
                log(QStringLiteral("[%1] 已备份（%2 处变更待写入）").arg(fe.fileName).arg(fr.changes.size()));
                if (!treasure::applyChangesAtomic(fe.filePath, fr.changes, &err)) {
                    log(QStringLiteral("[%1] 写入失败：%2").arg(fe.fileName, err));
                    allOk = false;
                    break;
                }
                // 写入后双重校验：特征应转为已安装 + 与备份逐字节比对差异恰好等于变更集
                const treasure::FindResult verify = treasure::findChanges(fe.filePath, ci.patterns, cats);
                QString verr;
                if (verify.error != treasure::FindError::AlreadyInstalled ||
                    !treasure::verifyAgainstBackup(fe.filePath, fr.changes, &verr)) {
                    log(QStringLiteral("[%1] 写入校验未通过：%2 %3")
                            .arg(fe.fileName, verify.message, verr));
                    QString rerr;
                    if (treasure::restoreBackup(fe.filePath, &rerr)) {
                        log(QStringLiteral("[%1] 已自动回滚到备份").arg(fe.fileName));
                    } else {
                        log(QStringLiteral("[%1] 回滚失败：%2（请手动将 .weiya.bak 复制覆盖原文件）").arg(fe.fileName, rerr));
                    }
                    allOk = false;
                    break;
                }
                log(QStringLiteral("[%1] 写入并校验通过 ✓（差异 %2 字节）")
                        .arg(fe.fileName).arg(fr.changes.size()));
                done = true;
                break;
            }
            if (!done && fe.status == treasure::PatchStatus::NotInstalled) {
                allOk = false;
            }
        }
        return allOk;
    }));
}

void TreasurePanel::restorePatch(const QString& appKey)
{
    const auto eit = evals_.constFind(appKey);
    if (eit == evals_.constEnd()) return;
    const treasure::AppEval ev = eit.value();

    const auto it = catalog_.apps.constFind(appKey);
    if (it == catalog_.apps.constEnd()) return;
    if (treasure::isAnyProcessRunning(treasure::guardProcessesFor(appKey))) {
        QMessageBox::warning(this, "无法还原", "请先退出对应应用再还原备份。");
        return;
    }

    const int ret = QMessageBox::question(
        this, "确认还原", QStringLiteral("将用备份还原 %1 的原始文件，是否继续？").arg(ev.appName),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    log(QStringLiteral("==== 还原 %1 的备份 ====").arg(ev.appName));
    for (const treasure::FileEval& fe : ev.files) {
        QString err;
        if (treasure::restoreBackup(fe.filePath, &err)) {
            log(QStringLiteral("[%1] 已还原 ✓").arg(fe.fileName));
        } else {
            log(QStringLiteral("[%1] 还原失败：%2").arg(fe.fileName, err));
        }
    }
    evaluateAll();
}

void TreasurePanel::log(const QString& message)
{
    QMetaObject::invokeMethod(this, [this, message] {
        if (!log_) return;
        log_->append(message);
    }, Qt::QueuedConnection);
}

void TreasurePanel::setPatchInfoStatus(const QString& text)
{
    if (patchStatus_) patchStatus_->setText(text);
}

} // namespace dc
