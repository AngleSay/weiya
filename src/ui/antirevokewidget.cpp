#include "antirevokewidget.h"
#include "apptheme.h"

#include <QCheckBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTextBrowser>
#include <QVBoxLayout>
#include <QtConcurrent>
#include <QFutureWatcher>

namespace dc {

namespace {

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
    default:                        return "#8A9BA9";
    }
}

} // namespace

AntiRevokeWidget::AntiRevokeWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void AntiRevokeWidget::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 14);
    layout->setSpacing(12);

    // 补丁信息状态条
    auto* infoCard = new QFrame(this);
    infoCard->setObjectName("card");
    auto* infoRow = new QHBoxLayout(infoCard);
    infoRow->setContentsMargins(16, 10, 16, 10);
    infoRow->setSpacing(10);
    patchStatus_ = new QLabel("等待补丁信息…", this);
    patchStatus_->setObjectName("secondary");
    btnRefreshInfo_ = new QPushButton("获取最新补丁信息", this);
    btnRefreshInfo_->setFixedHeight(32);
    infoRow->addWidget(patchStatus_, 1);
    infoRow->addWidget(btnRefreshInfo_);
    layout->addWidget(infoCard);
    connect(btnRefreshInfo_, &QPushButton::clicked, this, [this] {
        setPatchInfoStatus("正在获取最新补丁信息…");
        emit statusChanged();   // 面板接到后触发网络刷新
        emit requestRefreshPatch();
    });

    // 应用卡片容器（按补丁目录动态生成）
    cardsHost_ = new QWidget(this);
    cardsLayout_ = new QVBoxLayout(cardsHost_);
    cardsLayout_->setContentsMargins(0, 0, 0, 0);
    cardsLayout_->setSpacing(12);
    layout->addWidget(cardsHost_, 1);

    // 操作日志
    auto* logCard = new QFrame(this);
    logCard->setObjectName("card");
    auto* logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(16, 12, 16, 12);
    auto* logTitle = new QLabel("操作日志", this);
    logTitle->setObjectName("cardTitle");
    log_ = new QTextBrowser(this);
    log_->setMaximumHeight(130);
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
}

void AntiRevokeWidget::setCatalog(const treasure::PatchCatalog& catalog)
{
    catalog_ = catalog;
    if (catalog_.isEmpty()) {
        setPatchInfoStatus("未获取到补丁信息，请点击「获取最新补丁信息」。");
    } else {
        setPatchInfoStatus(QStringLiteral("补丁信息就绪（数据日期 %1，程序版本 %2）")
                               .arg(catalog_.patchVersion, catalog_.latestVersion));
    }
    rebuildAppCards();
}

AntiRevokeWidget::AppRow* AntiRevokeWidget::rowFor(const QString& appKey)
{
    for (AppRow* r : rows_) if (r->appKey == appKey) return r;
    return nullptr;
}

QStringList AntiRevokeWidget::selectedCategoryList(const AppRow* row) const
{
    QStringList cats;
    for (const QCheckBox* c : row->categoryChecks) {
        if (!c->isEnabled()) continue;   // 已安装且禁用的分类不参与重复打补丁
        if (c->isChecked()) cats << c->text();
    }
    return cats;
}

void AntiRevokeWidget::rebuildAppCards()
{
    qDeleteAll(rows_);
    rows_.clear();
    evals_.clear();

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

        connect(btnPatch, &QPushButton::clicked, this, [this, key = app.key] { installPatch(key); });
        connect(btnRestore, &QPushButton::clicked, this, [this, key = app.key] { restorePatch(key); });
        connect(btnBrowse, &QPushButton::clicked, this, [this, row] {
            const QString dir = QFileDialog::getExistingDirectory(this, "选择安装目录", row->path->text());
            if (!dir.isEmpty()) {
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

void AntiRevokeWidget::evaluateAll()
{
    if (evaluating_ || catalog_.isEmpty()) { onEvalFinished(); return; }
    evaluating_ = true;

    const treasure::PatchCatalog snapshot = catalog_;
    using Watcher = QFutureWatcher<EvalMap>;
    Watcher* watcher = new Watcher(this);
    connect(watcher, &Watcher::finished, this, [this, watcher] {
        evaluating_ = false;
        evals_ = watcher->result();
        watcher->deleteLater();
        onEvalFinished();
        emit statusChanged();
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

void AntiRevokeWidget::onEvalFinished()
{
    for (AppRow* row : rows_) {
        const auto it = evals_.constFind(row->appKey);
        if (it == evals_.constEnd()) continue;
        const treasure::AppEval& ev = it.value();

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

        treasure::PatchStatus worst = treasure::PatchStatus::Installed;
        QStringList cats;
        bool anyPending = false;
        QStringList installedCats;
        QStringList unmatchedCats;
        bool aboveRange = false;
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
            for (const QString& c : fe.installedCategories)
                if (!installedCats.contains(c)) installedCats << c;
            for (const QString& c : fe.unmatchedCategories)
                if (!unmatchedCats.contains(c)) unmatchedCats << c;
            aboveRange = aboveRange || fe.aboveSupportedRange;
        }
        if (anyPending) {
            worst = treasure::PatchStatus::NotInstalled;
        } else if (!installedCats.isEmpty()) {
            worst = treasure::PatchStatus::Installed;
        }

        QString statusSuffix;
        if (worst == treasure::PatchStatus::Installed && !installedCats.isEmpty()) {
            statusSuffix = QStringLiteral("（%1 已安装）").arg(installedCats.join("、"));
        } else if (worst == treasure::PatchStatus::NotInstalled) {
            if (!installedCats.isEmpty())
                statusSuffix += QStringLiteral("（%1 已安装）").arg(installedCats.join("、"));
            if (aboveRange)
                statusSuffix += QStringLiteral("（版本未在官方实测清单）");
            if (!unmatchedCats.isEmpty())
                statusSuffix += QStringLiteral("（%1 暂不匹配）").arg(unmatchedCats.join("、"));
        }
        row->status->setText(statusText(worst) + statusSuffix);
        row->status->setStyleSheet(QString("color: %1; font-weight: 600;").arg(statusColor(worst)));

        for (QCheckBox* c : row->categoryChecks) {
            c->setParent(nullptr);
            c->deleteLater();
        }
        row->categoryChecks.clear();
        if (auto* cardLayout = qobject_cast<QVBoxLayout*>(row->card->layout())) {
            if (auto* catRow = qobject_cast<QHBoxLayout*>(cardLayout->itemAt(2)->layout())) {
                while (QLayoutItem* ci = catRow->takeAt(0)) { delete ci; }
                // 候选 = 可装分类 + 已装分类；失配分类不列出
                QStringList candidates = cats;
                for (const QString& c : installedCats)
                    if (!candidates.contains(c)) candidates << c;
                if (candidates.isEmpty()) {
                    auto* l = new QLabel("无可选功能", row->card);
                    l->setObjectName("secondary");
                    catRow->addWidget(l);
                } else {
                    for (const QString& c : candidates) {
                        auto* chk = new QCheckBox(c, row->card);
                        const bool already = installedCats.contains(c);
                        chk->setChecked(already || c == QStringLiteral("防撤回") || cats.size() == 1);
                        if (already) chk->setEnabled(false);   // 已安装：勾选并禁用，避免重复打补丁
                        row->categoryChecks << chk;
                        catRow->addWidget(chk);
                    }
                }
                catRow->addStretch(1);
            }
        }

        row->btnPatch->setEnabled(anyPending);
        row->btnRestore->setEnabled(!ev.files.isEmpty() &&
            QFileInfo::exists(treasure::backupPathFor(ev.files.first().filePath)));
    }
}

void AntiRevokeWidget::installPatch(const QString& appKey)
{
    const auto it = catalog_.apps.constFind(appKey);
    if (it == catalog_.apps.constEnd()) return;
    const treasure::AppPatchInfo app = it.value();
    AppRow* row = rowFor(appKey);
    if (!row) return;

    const QStringList procs = treasure::guardProcessesFor(appKey);
    if (treasure::isAnyProcessRunning(procs)) {
        auto* m = dc::makeMessageBox("warning", this, "无法安装",
            QStringLiteral("检测到 %1 正在运行，请先完全退出后再安装补丁。").arg(procs.join(" / ")),
            QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    const QStringList cats = selectedCategoryList(row);
    if (cats.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "请先勾选要安装的功能。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    const auto eit = evals_.constFind(appKey);
    if (eit == evals_.constEnd()) return;
    const treasure::AppEval ev = eit.value();

    auto* q = dc::makeMessageBox("question", this, "确认安装防撤回",
        QStringLiteral("将为 %1 安装所选功能：%2。\n\n"
                       "操作会修改应用目录下的 %3，已做备份并可随时还原；"
                       "安全软件提示时请选择放行。是否继续？")
            .arg(ev.appName, cats.join("、"),
                 [&] { QStringList n; for (const auto& t : app.targets) n << t.name; return n.join("、"); }()));
    const int ret = q->exec();
    delete q;
    if (ret != QMessageBox::Yes) return;

    row->btnPatch->setEnabled(false);
    log(QStringLiteral("==== 开始为 %1 安装补丁（%2）====").arg(ev.appName, cats.join("、")));

    QFutureWatcher<bool>* watcher = new QFutureWatcher<bool>(this);
    connect(watcher, &QFutureWatcher<bool>::finished, this, [this, watcher, appKey] {
        watcher->deleteLater();
        const bool ok = watcher->result();
        log(ok ? QStringLiteral("==== 安装完成 ====") : QStringLiteral("==== 安装未完成，详见上方日志 ===="));
        evaluateAll();
    });
    watcher->setFuture(QtConcurrent::run([this, app, ev, cats]() -> bool {
        bool allOk = true;
        for (const treasure::FileEval& fe : ev.files) {
            if (fe.status != treasure::PatchStatus::NotInstalled) continue;
            log(QStringLiteral("[%1] 开始处理…").arg(fe.fileName));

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

void AntiRevokeWidget::restorePatch(const QString& appKey)
{
    const auto eit = evals_.constFind(appKey);
    if (eit == evals_.constEnd()) return;
    const treasure::AppEval ev = eit.value();

    if (treasure::isAnyProcessRunning(treasure::guardProcessesFor(appKey))) {
        auto* m = dc::makeMessageBox("warning", this, "无法还原", "请先退出对应应用再还原备份。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    auto* q = dc::makeMessageBox("question", this, "确认还原",
        QStringLiteral("将用备份还原 %1 的原始文件，是否继续？").arg(ev.appName));
    const int ret = q->exec();
    delete q;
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

void AntiRevokeWidget::log(const QString& message)
{
    QMetaObject::invokeMethod(this, [this, message] {
        if (!log_) return;
        log_->append(message);
    }, Qt::QueuedConnection);
}

void AntiRevokeWidget::setPatchInfoStatus(const QString& text)
{
    if (patchStatus_) patchStatus_->setText(text);
}

} // namespace dc
