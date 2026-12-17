#include "phonegeneratorwidget.h"
#include "apptheme.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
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

PhoneGeneratorWidget::PhoneGeneratorWidget(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void PhoneGeneratorWidget::buildUi()
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(20, 16, 20, 14);
    layout->setSpacing(12);

    auto* hint = new QLabel(
        "按运营商号段随机生成 11 位大陆手机号，可用于测试数据填充 / 表单占位。", this);
    hint->setObjectName("secondary");
    hint->setWordWrap(true);
    layout->addWidget(hint);

    // 运营商勾选（四大基础运营商）
    auto* carrierRow = new QHBoxLayout;
    carrierRow->setSpacing(18);
    for (const treasure::CarrierInfo& info : treasure::allCarriers()) {
        auto* chk = new QCheckBox(info.name, this);
        chk->setChecked(true);
        chk->setProperty("carrier", static_cast<int>(info.carrier));
        carrierChecks_ << chk;
        carrierRow->addWidget(chk);
    }
    carrierRow->addStretch(1);
    layout->addLayout(carrierRow);

    // 数量 + 操作按钮
    auto* optionRow = new QHBoxLayout;
    optionRow->setSpacing(10);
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
        "说明：号码为随机占位号，不对应任何真实实名用户；号段按初始归属分配，携号转网后可能与实际运营商不符。", this);
    note->setObjectName("secondary");
    note->setWordWrap(true);
    layout->addWidget(note);
    layout->addStretch(1);

    connect(btnGenerate, &QPushButton::clicked, this, &PhoneGeneratorWidget::onGenerate);
    connect(btnCopy, &QPushButton::clicked, this, &PhoneGeneratorWidget::onCopy);
    connect(btnExport, &QPushButton::clicked, this, &PhoneGeneratorWidget::onExportCsv);
    connect(btnClear, &QPushButton::clicked, this, &PhoneGeneratorWidget::onClear);
}

void PhoneGeneratorWidget::onGenerate()
{
    QList<treasure::Carrier> carriers;
    for (const QCheckBox* chk : carrierChecks_) {
        if (chk->isChecked()) {
            carriers << static_cast<treasure::Carrier>(chk->property("carrier").toInt());
        }
    }
    if (carriers.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "请至少勾选一个运营商。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }

    const QList<treasure::GeneratedNumber> fresh =
        treasure::generateNumbers(carriers, spinCount_->value(), used_);
    if (fresh.isEmpty()) {
        auto* m = dc::makeMessageBox("warning", this, "生成失败", "号码资源冲突，请减少生成数量后重试。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    generated_.append(fresh);
    renderNumbers();
}

void PhoneGeneratorWidget::renderNumbers()
{
    if (!result_) return;
    result_->clear();
    for (int i = 0; i < generated_.size(); ++i) {
        const treasure::GeneratedNumber& g = generated_.at(i);
        result_->append(QStringLiteral("%1. %2  （%3）")
                            .arg(i + 1)
                            .arg(g.number)
                            .arg(g.carrierName));
    }
}

void PhoneGeneratorWidget::onCopy()
{
    if (generated_.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "暂无可复制的号码，请先生成。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    QStringList lines;
    for (const treasure::GeneratedNumber& g : generated_) lines << g.number;
    QApplication::clipboard()->setText(lines.join("\n"));
    auto* m = dc::makeMessageBox("information", this, "复制成功",
        QStringLiteral("已复制 %1 个号码到剪贴板。").arg(generated_.size()),
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

void PhoneGeneratorWidget::onExportCsv()
{
    if (generated_.isEmpty()) {
        auto* m = dc::makeMessageBox("information", this, "提示", "暂无可导出的号码，请先生成。", QMessageBox::Ok, QMessageBox::Ok);
        m->exec(); delete m;
        return;
    }
    const QString path = QFileDialog::getSaveFileName(
        this, "导出手机号", "phone-numbers.csv", "CSV 文件 (*.csv)");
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
    ts << "序号,号码,运营商,导出时间\n";
    const QString now = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    for (int i = 0; i < generated_.size(); ++i) {
        const treasure::GeneratedNumber& g = generated_.at(i);
        ts << i + 1 << ',' << g.number << ',' << g.carrierName << ',' << now << '\n';
    }
    f.close();
    auto* m = dc::makeMessageBox("information", this, "导出完成",
        QStringLiteral("已导出 %1 个号码到：\n%2").arg(generated_.size()).arg(path),
        QMessageBox::Ok, QMessageBox::Ok);
    m->exec(); delete m;
}

void PhoneGeneratorWidget::onClear()
{
    generated_.clear();
    used_.clear();
    if (result_) result_->clear();
}

} // namespace dc
