#pragma once
#include <QWidget>
#include "theme.h"

class QComboBox;
class QPushButton;
class QLabel;
class QLineEdit;
class QFrame;

namespace dc {

// 外观设置页：主题色预设、背景纯色 / 图片切换，改动持久化并实时生效。
class AppearancePanel : public QWidget {
    Q_OBJECT
public:
    explicit AppearancePanel(QWidget* parent = nullptr);

signals:
    void themeApplied(const ThemeConfig& cfg);

private slots:
    void onPresetChanged(int index);
    void onBgModeChanged(int index);
    void onPickColor();
    void onPickImage();
    void onApply();
    void onReset();

private:
    void buildUi();
    void syncControls();
    void commit();   // 持久化当前配置并通知主窗口实时应用

    ThemeConfig cfg_;

    QComboBox*  comboPreset_ = nullptr;
    QComboBox*  comboBgMode_ = nullptr;
    QPushButton* btnColor_   = nullptr;
    QPushButton* btnImage_   = nullptr;
    QLineEdit*  editImage_   = nullptr;
    QFrame*     previewBar_  = nullptr;
    QLabel*     previewBody_ = nullptr;
    QPushButton* btnApply_   = nullptr;
    QPushButton* btnReset_   = nullptr;
};

} // namespace dc
