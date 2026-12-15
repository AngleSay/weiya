#pragma once
#include <QList>
#include <QSet>
#include <QWidget>
#include "treasure/phonegenerator.h"

class QCheckBox;
class QSpinBox;
class QTextBrowser;
class QPushButton;

namespace dc {

// 百宝箱功能：手机号生成器。
// 按移动 / 联通 / 电信 / 广电号段随机生成 11 位占位手机号，
// 由 TreasurePanel 在点击功能卡片时放入弹窗。
class PhoneGeneratorWidget : public QWidget {
    Q_OBJECT
public:
    explicit PhoneGeneratorWidget(QWidget* parent = nullptr);

private slots:
    void onGenerate();
    void onCopy();
    void onExportCsv();
    void onClear();

private:
    void buildUi();
    void renderNumbers();

    QList<QCheckBox*> carrierChecks_;
    QSpinBox* spinCount_ = nullptr;
    QTextBrowser* result_ = nullptr;
    QList<treasure::GeneratedNumber> generated_;
    QSet<QString> used_;
};

} // namespace dc
