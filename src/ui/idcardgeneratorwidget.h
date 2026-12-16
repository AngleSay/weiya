#pragma once
#include <QList>
#include <QSet>
#include <QWidget>
#include "treasure/idcardgenerator.h"

class QComboBox;
class QSpinBox;
class QTextBrowser;
class QPushButton;

namespace dc {

// 百宝箱功能：身份证生成器。
// 按省份 / 出生日期 / 性别规则随机生成 18 位占位身份证号（含校验位），
// 由 TreasurePanel 在点击功能卡片时放入弹窗。
class IdCardGeneratorWidget : public QWidget {
    Q_OBJECT
public:
    explicit IdCardGeneratorWidget(QWidget* parent = nullptr);

private slots:
    void onGenerate();
    void onCopy();
    void onExportCsv();
    void onClear();

private:
    void buildUi();
    void renderCards();

    QComboBox* genderCombo_ = nullptr;
    QSpinBox* spinMinAge_ = nullptr;
    QSpinBox* spinMaxAge_ = nullptr;
    QSpinBox* spinCount_ = nullptr;
    QTextBrowser* result_ = nullptr;
    QList<treasure::GeneratedIdCard> generated_;
    QSet<QString> used_;
};

} // namespace dc
