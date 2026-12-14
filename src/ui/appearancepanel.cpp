#include "appearancepanel.h"
#include "apptheme.h"

#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QColorDialog>
#include <QFileDialog>
#include <QApplication>
#include <QColor>
#include <QFileInfo>

namespace dc {

AppearancePanel::AppearancePanel(QWidget* parent) : QWidget(parent)
{
    cfg_ = ThemeConfig::load();
    buildUi();
    syncControls();
}

void AppearancePanel::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 22, 24, 18);
    layout->setSpacing(14);

    auto* title = new QLabel("外观", this);
    title->setObjectName("pageTitle");
    layout->addWidget(title);

    auto* hint = new QLabel("选择主题色与背景样式，改动即时生效并自动保存，下次启动恢复。", this);
    hint->setObjectName("secondary");
    layout->addWidget(hint);

    // 卡片：主题与背景
    auto* card = new QFrame;
    card->setObjectName("card");
    auto* cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(18, 16, 18, 16);
    cardLayout->setSpacing(14);

    // 主题色
    auto* presetRow = new QHBoxLayout;
    presetRow->setSpacing(12);
    auto* presetLabel = new QLabel("主题色", this);
    presetLabel->setFixedWidth(80);
    comboPreset_ = new QComboBox(this);
    for (const ThemePreset& p : themePresets()) comboPreset_->addItem(p.name, p.key);
    presetRow->addWidget(presetLabel);
    presetRow->addWidget(comboPreset_, 1);
    cardLayout->addLayout(presetRow);

    // 背景模式
    auto* bgRow = new QHBoxLayout;
    bgRow->setSpacing(12);
    auto* bgLabel = new QLabel("背景模式", this);
    bgLabel->setFixedWidth(80);
    comboBgMode_ = new QComboBox(this);
    comboBgMode_->addItem("纯色", "color");
    comboBgMode_->addItem("图片", "image");
    bgRow->addWidget(bgLabel);
    bgRow->addWidget(comboBgMode_, 1);
    cardLayout->addLayout(bgRow);

    // 背景颜色
    auto* colorRow = new QHBoxLayout;
    colorRow->setSpacing(12);
    auto* colorLabel = new QLabel("背景颜色", this);
    colorLabel->setFixedWidth(80);
    btnColor_ = new QPushButton(this);
    btnColor_->setFixedHeight(34);
    btnColor_->setMinimumWidth(150);
    colorRow->addWidget(colorLabel);
    colorRow->addWidget(btnColor_);
    colorRow->addStretch(1);
    cardLayout->addLayout(colorRow);

    // 背景图片
    auto* imageRow = new QHBoxLayout;
    imageRow->setSpacing(12);
    auto* imageLabel = new QLabel("背景图片", this);
    imageLabel->setFixedWidth(80);
    editImage_ = new QLineEdit(this);
    editImage_->setPlaceholderText("选择本地图片作为背景（留空则纯色）");
    btnImage_ = new QPushButton("浏览…", this);
    btnImage_->setFixedHeight(34);
    imageRow->addWidget(imageLabel);
    imageRow->addWidget(editImage_, 1);
    imageRow->addWidget(btnImage_);
    cardLayout->addLayout(imageRow);

    layout->addWidget(card);

    // 预览卡片
    auto* previewCard = new QFrame;
    previewCard->setObjectName("card");
    auto* previewOuter = new QVBoxLayout(previewCard);
    previewOuter->setContentsMargins(16, 14, 16, 14);
    previewOuter->setSpacing(12);
    auto* previewHead = new QLabel("效果预览", this);
    previewHead->setObjectName("cardTitle");
    previewOuter->addWidget(previewHead);
    auto* previewRow = new QHBoxLayout;
    previewRow->setSpacing(12);
    previewBar_ = new QFrame(this);
    previewBar_->setFixedWidth(60);
    previewBody_ = new QLabel(this);
    previewBody_->setMinimumHeight(130);
    previewBody_->setAlignment(Qt::AlignCenter);
    previewBody_->setText("预览");
    previewRow->addWidget(previewBar_);
    previewRow->addWidget(previewBody_, 1);
    previewOuter->addLayout(previewRow);
    layout->addWidget(previewCard);

    // 操作行
    auto* actionRow = new QHBoxLayout;
    btnApply_ = new QPushButton("应用", this);
    btnApply_->setObjectName("primary");
    btnReset_ = new QPushButton("恢复默认", this);
    actionRow->addWidget(btnApply_);
    actionRow->addWidget(btnReset_);
    actionRow->addStretch(1);
    layout->addLayout(actionRow);

    connect(comboPreset_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &AppearancePanel::onPresetChanged);
    connect(comboBgMode_,  QOverload<int>::of(&QComboBox::currentIndexChanged), this, &AppearancePanel::onBgModeChanged);
    connect(btnColor_,  &QPushButton::clicked, this, &AppearancePanel::onPickColor);
    connect(btnImage_,  &QPushButton::clicked, this, &AppearancePanel::onPickImage);
    connect(btnApply_,  &QPushButton::clicked, this, &AppearancePanel::onApply);
    connect(btnReset_,  &QPushButton::clicked, this, &AppearancePanel::onReset);
}

void AppearancePanel::syncControls()
{
    for (int i = 0; i < comboPreset_->count(); ++i) {
        if (comboPreset_->itemData(i).toString() == cfg_.preset) {
            comboPreset_->blockSignals(true);
            comboPreset_->setCurrentIndex(i);
            comboPreset_->blockSignals(false);
            break;
        }
    }
    const int modeIdx = cfg_.bgMode == "image" ? 1 : 0;
    comboBgMode_->blockSignals(true);
    comboBgMode_->setCurrentIndex(modeIdx);
    comboBgMode_->blockSignals(false);
    editImage_->setText(cfg_.bgImage);
    btnColor_->setText(cfg_.bgColor);
    btnColor_->setStyleSheet(QString("background-color: %1; color: #1C2E3F;").arg(cfg_.bgColor));

    // 预览块：左侧主题渐变侧栏，右侧背景纯色 / 图片
    previewBar_->setStyleSheet(
        QString("background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %2); border-radius: 10px;")
            .arg(cfg_.primary(), cfg_.dark()));

    QString bodyStyle = QString("background-color: %1; border-radius: 10px;").arg(cfg_.bgColor);
    bool imageOk = false;
    if (cfg_.bgMode == "image" && !cfg_.bgImage.isEmpty()) {
        if (QFileInfo::exists(cfg_.bgImage)) {
            QString p = cfg_.bgImage;
            p.replace('\\', '/');
            bodyStyle += QString("background-image: url(\"%1\"); background-position: center; background-repeat: no-repeat; background-size: cover;")
                             .arg(p);
            imageOk = true;
        }
    }
    editImage_->setStyleSheet(imageOk ? QString() : (cfg_.bgMode == "image" && !cfg_.bgImage.isEmpty()
                                                          ? "border-color: #F2555A;" : QString()));
    previewBody_->setStyleSheet(bodyStyle);
}

void AppearancePanel::commit()
{
    cfg_.save();
    emit themeApplied(cfg_);
}

void AppearancePanel::onPresetChanged(int index)
{
    cfg_.preset = comboPreset_->itemData(index).toString();
    syncControls();
    commit();
}

void AppearancePanel::onBgModeChanged(int index)
{
    cfg_.bgMode = comboBgMode_->itemData(index).toString();
    syncControls();
    commit();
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
