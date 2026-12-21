#pragma once
#include <QList>
#include <QWidget>
#include "theme.h"

class QLabel;
class QPushButton;
class QLineEdit;
class QFrame;

namespace dc {

// 外观设置：左栏配置（主题色色板 / 背景分段切换 / 颜色 / 图片），
// 右栏迷你窗口实时预览；改动即时生效并自动保存。
class AppearancePanel : public QWidget {
    Q_OBJECT
public:
    explicit AppearancePanel(QWidget* parent = nullptr);

signals:
    void themeApplied(const dc::ThemeConfig& cfg);

private slots:
    void onPickColor();
    void onPickImage();
    void onApply();
    void onReset();

private:
    void buildUi();
    void syncControls();
    void commit();
    void applyPreviewTheme();   // 用当前主题色刷新 QSS 里的主题相关样式

    ThemeConfig cfg_;

    // 左栏
    QList<QPushButton*> presetSwatches_;   // 主题色色板（key 存于 property）
    QFrame* segmented_ = nullptr;
    QPushButton* segColor_ = nullptr;
    QPushButton* segImage_ = nullptr;
    QPushButton* segDark_ = nullptr;
    QPushButton* segLight_ = nullptr;
    QPushButton* segSystem_ = nullptr;
    QPushButton* btnColor_ = nullptr;      // 背景颜色（色块 + HEX）
    QLineEdit* editImage_ = nullptr;
    QPushButton* btnImage_ = nullptr;

    // 右栏预览
    QFrame* previewWindow_ = nullptr;
    QFrame* previewSide_ = nullptr;
    QFrame* previewContent_ = nullptr;
    QFrame* previewTitle_ = nullptr;
    QLabel* previewBrand_ = nullptr;
    QList<QFrame*> skeletonBars_;       // 侧栏导航项 + 内容骨架条
    QPushButton* btnApply_ = nullptr;
    QPushButton* btnReset_ = nullptr;
};

} // namespace dc
