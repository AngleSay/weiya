#include "appearancepanel.h"
#include "apptheme.h"

#include <QButtonGroup>
#include <QColorDialog>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace dc {

namespace {

// 设置卡片的栏目标题（小字、灰色、 uppercase 感）
QLabel* makeCaption(const QString& text, bool light, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setStyleSheet(QStringLiteral("background: transparent; color: %1; font-size: 12px; font-weight: 600;")
        .arg(light ? QStringLiteral("#5A6B7B") : QStringLiteral("#A6B6C4")));
    return l;
}

} // namespace

AppearancePanel::AppearancePanel(QWidget* parent) : QWidget(parent)
{
    cfg_ = ThemeConfig::load();
    buildUi();
    syncControls();
}

void AppearancePanel::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 20, 24, 18);
    layout->setSpacing(14);

    auto* columns = new QHBoxLayout;
    columns->setSpacing(14);

    // ================= 左栏：主题与背景配置 =================
    auto* configCard = new QFrame(this);
    configCard->setObjectName("card");
    configCard->setFixedWidth(400);
    auto* configLayout = new QVBoxLayout(configCard);
    configLayout->setContentsMargins(20, 18, 20, 18);
    configLayout->setSpacing(12);

    configLayout->addWidget(makeCaption("主题色", cfg_.isLight(), this));
    auto* swatchRow = new QHBoxLayout;
    swatchRow->setSpacing(12);
    QButtonGroup* swatchGroup = new QButtonGroup(this);
    for (const ThemePreset& p : themePresets()) {
        auto* sw = new QPushButton(p.name, configCard);
        sw->setCheckable(true);
        sw->setFixedSize(76, 64);
        sw->setProperty("presetKey", p.key);
        sw->setCursor(Qt::PointingHandCursor);
        swatchGroup->addButton(sw);
        presetSwatches_ << sw;
        swatchRow->addWidget(sw);
        connect(sw, &QPushButton::clicked, this, [this, key = p.key] {
            cfg_.preset = key;
            syncControls();
            commit();
        });
    }
    swatchRow->addStretch(1);
    configLayout->addLayout(swatchRow);

    configLayout->addWidget(makeCaption("外观模式", cfg_.isLight(), this));
    auto* modeSeg = new QFrame(configCard);
    modeSeg->setObjectName("segmented");
    modeSeg->setFixedWidth(260);
    auto* modeLayout = new QHBoxLayout(modeSeg);
    modeLayout->setContentsMargins(3, 3, 3, 3);
    modeLayout->setSpacing(2);
    QButtonGroup* modeGroup = new QButtonGroup(this);
    segDark_   = new QPushButton("深色", modeSeg);
    segLight_  = new QPushButton("浅色", modeSeg);
    segSystem_ = new QPushButton("跟随系统", modeSeg);
    for (QPushButton* b : {segDark_, segLight_, segSystem_}) {
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(30);
        modeGroup->addButton(b);
        modeLayout->addWidget(b, 1);
    }
    configLayout->addWidget(modeSeg);
    connect(segDark_, &QPushButton::clicked, this, [this] {
        cfg_.themeMode = "dark"; syncControls(); commit();
    });
    connect(segLight_, &QPushButton::clicked, this, [this] {
        cfg_.themeMode = "light"; syncControls(); commit();
    });
    connect(segSystem_, &QPushButton::clicked, this, [this] {
        cfg_.themeMode = "system"; syncControls(); commit();
    });

    auto* divider1 = new QFrame(configCard);
    divider1->setFrameShape(QFrame::HLine);
    divider1->setStyleSheet(QStringLiteral("background: %1; max-height: 1px; border: none;")
        .arg(cfg_.isLight() ? QStringLiteral("rgba(15,35,55,0.10)")
                            : QStringLiteral("rgba(255,255,255,0.08)")));
    configLayout->addWidget(divider1);

    configLayout->addWidget(makeCaption("背景模式", cfg_.isLight(), this));
    segmented_ = new QFrame(configCard);
    segmented_->setObjectName("segmented");
    segmented_->setFixedWidth(180);
    auto* segLayout = new QHBoxLayout(segmented_);
    segLayout->setContentsMargins(3, 3, 3, 3);
    segLayout->setSpacing(2);
    QButtonGroup* segGroup = new QButtonGroup(this);
    segColor_ = new QPushButton("纯色", segmented_);
    segImage_ = new QPushButton("图片", segmented_);
    for (QPushButton* b : {segColor_, segImage_}) {
        b->setCheckable(true);
        b->setCursor(Qt::PointingHandCursor);
        b->setFixedHeight(30);
        segGroup->addButton(b);
        segLayout->addWidget(b, 1);
    }
    segColor_->setChecked(true);
    configLayout->addWidget(segmented_);
    connect(segColor_, &QPushButton::clicked, this, [this] {
        cfg_.bgMode = "color";
        syncControls();
        commit();
    });
    connect(segImage_, &QPushButton::clicked, this, [this] {
        cfg_.bgMode = "image";
        syncControls();
        commit();
    });

    configLayout->addWidget(makeCaption("背景颜色", cfg_.isLight(), this));
    btnColor_ = new QPushButton(configCard);
    btnColor_->setFixedHeight(36);
    connect(btnColor_, &QPushButton::clicked, this, &AppearancePanel::onPickColor);
    configLayout->addWidget(btnColor_);

    configLayout->addWidget(makeCaption("背景图片", cfg_.isLight(), this));
    auto* imageRow = new QHBoxLayout;
    imageRow->setSpacing(8);
    editImage_ = new QLineEdit(configCard);
    editImage_->setPlaceholderText("选择本地图片（留空则纯色）");
    btnImage_ = new QPushButton("浏览…", configCard);
    btnImage_->setFixedWidth(76);
    btnImage_->setFixedHeight(34);
    imageRow->addWidget(editImage_, 1);
    imageRow->addWidget(btnImage_);
    configLayout->addLayout(imageRow);
    configLayout->addStretch(1);

    auto* footnote = new QLabel("改动即时生效，并自动保存供下次启动恢复。", configCard);
    footnote->setObjectName("secondary");
    footnote->setWordWrap(true);
    configLayout->addWidget(footnote);
    columns->addWidget(configCard);

    // ================= 右栏：效果预览 =================
    auto* rightCol = new QVBoxLayout;
    rightCol->setSpacing(14);

    auto* previewCard = new QFrame(this);
    previewCard->setObjectName("card");
    auto* previewOuter = new QVBoxLayout(previewCard);
    previewOuter->setContentsMargins(20, 18, 20, 18);
    previewOuter->setSpacing(12);

    auto* previewHead = new QLabel("效果预览", this);
    previewHead->setObjectName("cardTitle");
    previewOuter->addWidget(previewHead);

    // 迷你窗口模型：标题栏 +（渐变侧栏 | 内容区）
    previewWindow_ = new QFrame(previewCard);
    previewWindow_->setObjectName("previewWindow");
    previewWindow_->setMinimumHeight(280);
    auto* winLayout = new QVBoxLayout(previewWindow_);
    winLayout->setContentsMargins(0, 0, 0, 0);
    winLayout->setSpacing(0);

    previewTitle_ = new QFrame(previewWindow_);
    previewTitle_->setFixedHeight(34);
    auto* winTitleLayout = new QHBoxLayout(previewTitle_);
    winTitleLayout->setContentsMargins(14, 0, 14, 0);
    winTitleLayout->setSpacing(6);
    for (const char* dotColor : {"#F2555A", "#FFA726", "#26A69A"}) {
        auto* dot = new QFrame(previewTitle_);
        dot->setFixedSize(10, 10);
        dot->setStyleSheet(QString("background: %1; border-radius: 5px; border: none;").arg(dotColor));
        winTitleLayout->addWidget(dot);
    }
    previewBrand_ = new QLabel("WeiYa", previewTitle_);
    winTitleLayout->addWidget(previewBrand_);
    winTitleLayout->addStretch(1);
    winLayout->addWidget(previewTitle_);

    auto* winBody = new QFrame(previewWindow_);
    winBody->setStyleSheet("background: transparent; border: none;");
    auto* winBodyLayout = new QHBoxLayout(winBody);
    winBodyLayout->setContentsMargins(0, 0, 0, 0);
    winBodyLayout->setSpacing(0);

    // 渐变侧栏 + 三个仿真导航项
    previewSide_ = new QFrame(winBody);
    previewSide_->setFixedWidth(92);
    auto* sideLayout = new QVBoxLayout(previewSide_);
    sideLayout->setContentsMargins(12, 14, 12, 14);
    sideLayout->setSpacing(10);
    sideLayout->addSpacing(6);
    for (int i = 0; i < 3; ++i) {
        auto* item = new QFrame(previewSide_);
        item->setFixedHeight(22);
        item->setProperty("active", i == 0);
        skeletonBars_ << item;
        sideLayout->addWidget(item);
    }
    sideLayout->addStretch(1);
    winBodyLayout->addWidget(previewSide_);

    // 内容区：背景色 / 图片 + 骨架条
    previewContent_ = new QFrame(winBody);
    auto* contentLayout = new QVBoxLayout(previewContent_);
    contentLayout->setContentsMargins(20, 22, 20, 22);
    contentLayout->setSpacing(12);
    for (int i = 0; i < 3; ++i) {
        auto* bar = new QFrame(previewContent_);
        bar->setFixedHeight(14);
        skeletonBars_ << bar;
        contentLayout->addWidget(bar);
    }
    auto* bar2 = new QFrame(previewContent_);
    bar2->setFixedHeight(14);
    bar2->setFixedWidth(160);
    skeletonBars_ << bar2;
    contentLayout->addWidget(bar2);
    contentLayout->addStretch(1);
    winBodyLayout->addWidget(previewContent_, 1);
    winLayout->addWidget(winBody, 1);
    previewOuter->addWidget(previewWindow_, 1);
    rightCol->addWidget(previewCard, 1);

    auto* actionRow = new QHBoxLayout;
    actionRow->setSpacing(10);
    btnApply_ = new QPushButton("应用", this);
    btnApply_->setObjectName("primary");
    btnApply_->setFixedHeight(36);
    btnReset_ = new QPushButton("恢复默认", this);
    btnReset_->setFixedHeight(36);
    actionRow->addWidget(btnApply_);
    actionRow->addWidget(btnReset_);
    actionRow->addStretch(1);
    rightCol->addLayout(actionRow);

    columns->addLayout(rightCol, 1);
    layout->addLayout(columns, 1);

    connect(btnImage_, &QPushButton::clicked, this, &AppearancePanel::onPickImage);
    connect(btnApply_, &QPushButton::clicked, this, &AppearancePanel::onApply);
    connect(btnReset_, &QPushButton::clicked, this, &AppearancePanel::onReset);
}

void AppearancePanel::syncControls()
{
    // 色板选中态（每块显示各自预设色）
    const auto presets = themePresets();
    for (QPushButton* sw : presetSwatches_) {
        const QString key = sw->property("presetKey").toString();
        QString color = QStringLiteral("#B9C6D2");
        for (const ThemePreset& tp : presets) {
            if (tp.key == key) { color = tp.primary; break; }
        }
        const bool on = key == cfg_.preset;
        const QString ring = on
            ? QStringLiteral("border: 2px solid %1;").arg(color)
            : QStringLiteral("border: 2px solid transparent;");
        sw->setStyleSheet(QString(
            "QPushButton { background: %1; color: rgba(255,255,255,0.95); border-radius: 12px;"
            " font-size: 12px; font-weight: 600; %2 }"
            "QPushButton:hover { border: 2px solid rgba(255, 255, 255, 0.30); }")
            .arg(color, ring));
    }

    segDark_->setChecked(cfg_.themeMode == "dark");
    segLight_->setChecked(cfg_.themeMode == "light");
    segSystem_->setChecked(cfg_.themeMode == "system");

    segColor_->setChecked(cfg_.bgMode != "image");
    segImage_->setChecked(cfg_.bgMode == "image");

    editImage_->setText(cfg_.bgImage);

    // 颜色块：色块 + 十六进制文字
    QColor bg(cfg_.bgColor);
    const bool darkText = bg.lightness() > 150;
    btnColor_->setText(QStringLiteral("    %1").arg(cfg_.bgColor.toUpper()));
    btnColor_->setStyleSheet(QString(
        "QPushButton { background: %1; color: %2; border: 1px solid %3;"
        " border-radius: 10px; text-align: left; padding-left: 40px; font-weight: 600; }")
        .arg(cfg_.bgColor, darkText ? QStringLiteral("#1C2E3F") : QStringLiteral("#FFFFFF"),
             cfg_.isLight() ? QStringLiteral("rgba(15,35,55,0.15)")
                            : QStringLiteral("rgba(255,255,255,0.15)")));

    applyPreviewTheme();
}

void AppearancePanel::applyPreviewTheme()
{
    const ThemePreset& p = cfg_.currentPreset();
    const bool light = cfg_.isLight();

    // 预览窗明暗跟随当前模式：浅色用白 / 浅灰板色与深色半透明骨架，深色维持深板色与白色半透明骨架
    const QString winBg     = light ? QStringLiteral("#FFFFFF") : QStringLiteral("#171F29");
    const QString winBorder = light ? QStringLiteral("rgba(15,30,45,0.10)")
                                    : QStringLiteral("rgba(255,255,255,0.08)");
    previewWindow_->setStyleSheet(QString(
        "QFrame#previewWindow { background: %1; border: 1px solid %2; border-radius: 14px; }")
        .arg(winBg, winBorder));

    const QString lineColor = light ? QStringLiteral("rgba(15,30,45,0.10)")
                                    : QStringLiteral("rgba(255,255,255,0.08)");
    previewTitle_->setStyleSheet(QString(
        "background: transparent; border: none; border-bottom: 1px solid %1;").arg(lineColor));
    previewBrand_->setStyleSheet(QString(
        "background: transparent; color: %1; font-size: 12px; font-weight: 700;")
        .arg(light ? QStringLiteral("#1C2E3F") : QStringLiteral("#F2F6FA")));

    const QString skNormal = light ? QStringLiteral("rgba(15,30,45,0.10)")
                                   : QStringLiteral("rgba(255,255,255,0.10)");
    const QString skActive = light ? QStringLiteral("rgba(15,30,45,0.18)")
                                    : QStringLiteral("rgba(255,255,255,0.18)");
    for (QFrame* bar : skeletonBars_) {
        const QString bg = bar->property("active").toBool() ? skActive : skNormal;
        bar->setStyleSheet(QString("background: %1; border: none; border-radius: 7px;").arg(bg));
    }

    previewSide_->setStyleSheet(QString(
        "background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %2);"
        "border: none; border-radius: 0 0 0 13px;")
        .arg(p.dark, p.primary));

    QString contentStyle = QString(
        "background-color: %1; border: none; border-radius: 0 0 13px 0;")
        .arg(cfg_.bgColor);
    bool imageOk = false;
    if (cfg_.bgMode == "image" && !cfg_.bgImage.isEmpty() && QFileInfo::exists(cfg_.bgImage)) {
        QString path = cfg_.bgImage;
        path.replace('\\', '/');
        contentStyle += QString(
            "background-image: url(\"%1\"); background-position: center;"
            " background-repeat: no-repeat; background-size: cover; border-radius: 0 0 13px 0;")
            .arg(path);
        imageOk = true;
    }
    previewContent_->setStyleSheet(contentStyle);
    editImage_->setStyleSheet(imageOk || cfg_.bgImage.isEmpty() || cfg_.bgMode != "image"
                                  ? QString()
                                  : QStringLiteral("border-color: #F2555A;"));
}

void AppearancePanel::commit()
{
    cfg_.save();
    emit themeApplied(cfg_);
}

void AppearancePanel::onPickColor()
{
    const QColor c = QColorDialog::getColor(QColor(cfg_.bgColor), this, "选择背景颜色");
    if (!c.isValid()) return;
    cfg_.bgColor = c.name();
    cfg_.bgMode = "color";
    syncControls();
    commit();
}

void AppearancePanel::onPickImage()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "选择背景图片", QString(),
        "图片文件 (*.png *.jpg *.jpeg *.bmp *.webp)");
    if (path.isEmpty()) return;
    cfg_.bgImage = path;
    cfg_.bgMode = "image";
    syncControls();
    commit();
}

void AppearancePanel::onApply()
{
    commit();
}

void AppearancePanel::onReset()
{
    cfg_ = ThemeConfig{};
    syncControls();
    commit();
}

} // namespace dc
