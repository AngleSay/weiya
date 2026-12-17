#include "idcardgeneratorwidget.h"
#include "apptheme.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QTextBrowser>
#include <QTextStream>
#include <QVBoxLayout>

namespace dc {

IdCardGeneratorWidget::IdCardGeneratorWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void IdCardGeneratorWidget::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 14);
    layout->setSpacing(12);

    auto* hint = new QLabel(
        "按省份 / 出生日期 / 性别规则随机生成 18 位占位身份证号，可用于测试数据填充 / 表单占位。", this);
    hint->setObjectName("secondary");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    // 选项行：性别 + 年龄区间 + 数量
    auto* optionRow = new QHBoxLayout;
    optionRow->setSpacing(10);

    auto* genderLabel = new QLabel("性别", this);
    genderLabel->setObjectName("secondary");
    genderCombo_ = new QComboBox(this);
    genderCombo_->addItem("随机", static_cast<int>(treasure::Gender::Random));
    genderCombo_->addItem("男", static_cast<int>(treasure::Gender::Male));
    genderCombo_->addItem("女", static_cast<int>(treasure::Gender::Female));
    genderCombo_->setFixedWidth(96);
    optionRow->addWidget(genderLabel);
    optionRow->addWidget(genderCombo_);

    auto* ageLabel = new QLabel("年龄区间", this);
    ageLabel->setObjectName("secondary");
    spinMinAge_ = new QSpinBox(this);
    spinMinAge_->setRange(0, 120);
    spinMinAge_->setValue(18);
    spinMinAge_->setFixedWidth(64);
    spinMaxAge_ = new QSpinBox(this);
    spinMaxAge_->setRange(0, 120);
    spinMaxAge_->setValue(70);
    spinMaxAge_->setFixedWidth(64);
    auto* ageSep = new QLabel("~", this);
    optionRow->addWidget(ageLabel);
    optionRow->addWidget(spinMinAge_);
    optionRow->addWidget(ageSep);
    optionRow->addWidget(spinMaxAge_);

    auto* countLabel = new QLabel("生成数量", this);
    countLabel->setObjectName("secondary");
    spinCount_ = new QSpinBox(this);
    spinCount_->setRange(1, 1000);
    spinCount_->setValue(20);
    spinCount_->setFixedWidth(110);
    optionRow->addWidget(countLabel);
    optionRow->addWidget(spinCount_);
    optionRow->addStretch(1);

    auto* btnGenerate = new QPushButton("生成号码", this);
    btnGenerate->setObjectName("primary");
    btnGenerate->setFixedHeight(34);
    auto* btnCopy = new QPushButton("复制全部", this);
    btnCopy->setFixedHeight(34);
    auto* btnExport = new QPushButton("导出 CSV", this);
    btnExport->setFixedHeight(34);
    auto* btnClear = new QPushButton("清空结果", this);
    btnClear->setFixedHeight(34);
    optionRow->addWidget(btnGenerate);
    optionRow->addWidget(btnCopy);
    optionRow->addWidget(btnExport);
    optionRow->addWidget(btnClear);
    layout->addLayout(optionRow);

    result_ = new QTextBrowser(this);
    result_->setMaximumHeight(220);
    result_->setPlaceholderText("生成结果将显示在这里…");
    layout->addWidget(result_);

    auto* note = new QLabel(
        "说明：号码为随机占位号，校验位按国标计算，但不对应任何真实实名用户；请勿用于实名、开户等真实场景。", this);
    note->setObjectName("secondary");
    note->setWordWrap(true);
    layout->addWidget(note);
    layout->addStretch(1);

    connect(btnGenerate, &QPushButton::clicked, this, &IdCardGeneratorWidget::onGenerate);
    connect(btnCopy, &QPushButton::clicked, this, &IdCardGeneratorWidget::onCopy);
    connect(btnExport, &QPushButton::clicked, this, &IdCardGeneratorWidget::onExportCsv);
    connect(btnClear, &QPushButton::clicked, this, &IdCardGeneratorWidget::onClear);
}

void IdCardGeneratorWidget::onGenerate()
{
    int minAge = spinMinAge_->value();
    int maxAge = spinMaxAge_->value();
    if (minAge > maxAge) qSwap(minAge, maxAge);

    const auto gender = static_cast<treasure::Gender>(
        genderCombo_->currentData().toInt());

    const QList<treasure::GeneratedIdCard> fresh =
        treasure::generateIdCards(gender, minAge, maxAge, spinCount_->value(), used_);
    if (fresh.isEmpty()) {
        auto* m = dc::makeMessageBox("warning", this, "生成失败", "号码资源冲突，请减少生成数量后重试。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    generated_.append(fresh);
    renderCards();
}

void IdCardGeneratorWidget::renderCards()
{
    if (!result_) return;
    result_->clear();
    for (int i = 0; i < generated_.size(); ++i) {
        const treasure::GeneratedIdCard& g = generated_.at(i);
        result_->append(QStringLiteral("%1. %2  （%3 · %4 · %5）")
                            .arg(i + 1)
                            .arg(g.number)
                            .arg(g.regionName)
                            .arg(g.birthDate)
                            .arg(g.genderName));
    }
}

void IdCardGeneratorWidget::onCopy()
{
    if (generated_.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "暂无可复制的号码，请先生成。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    QStringList lines;
    for (const auto& g : generated_) lines << g.number;
    QApplication::clipboard()->setText(lines.join("\n"));
    auto* m = dc::makeMessageBox("information", this, "复制成功",
        QStringLiteral("已复制 %1 个号码到剪贴板。").arg(generated_.size()),
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

void IdCardGeneratorWidget::onExportCsv()
{
    if (generated_.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "暂无可导出的号码，请先生成。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, "导出身份证号", "id-cards.csv", "CSV 文件 (*.csv)");
    if (path.isEmpty()) return;

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        auto* m = dc::makeMessageBox("warning", this, "导出失败", "无法写入文件：" + path, QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    // 写 UTF-8 BOM，保证 Excel 打开中文不乱码
    f.write("\xEF\xBB\xBF");
    QTextStream ts(&f);
    ts.setEncoding(QStringConverter::Utf8);
    ts << "序号,身份证号,省份,出生日期,性别,导出时间\n";
    const QString now = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    for (int i = 0; i < generated_.size(); ++i) {
        const auto& g = generated_.at(i);
        ts << i + 1 << ',' << g.number << ',' << g.regionName << ','
           << g.birthDate << ',' << g.genderName << ',' << now << '\n';
    }
    f.close();
    auto* m = dc::makeMessageBox("information", this, "导出完成",
        QStringLiteral("已导出 %1 个号码到：\n%2").arg(generated_.size()).arg(path),
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

void IdCardGeneratorWidget::onClear()
{
    generated_.clear();
    used_.clear();
    if (result_) result_->clear();
}

} // namespace dc
