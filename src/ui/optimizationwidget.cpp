#include "optimizationwidget.h"
#include "systemtweaks.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QLabel>
#include <QFrame>
#include <QHash>

namespace dc {

OptimizationWidget::OptimizationWidget(QWidget* parent) : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(16, 16, 16, 16);
    root->setSpacing(12);

    auto* intro = new QLabel(
        "以下为 HKCU 级系统开关，切换即时生效；均不触碰系统关键项，可在 Windows 设置中改回。", this);
    intro->setObjectName("secondary");
    intro->setWordWrap(true);
    root->addWidget(intro);

    const QList<Tweak> all = tweaks();

    QHash<QString, QVBoxLayout*> groupLayouts;
    const QStringList order = { "性能", "隐私", "外观" };
    for (const QString& g : order) {
        auto* card = new QFrame(this);
        card->setObjectName("card");
        auto* col = new QVBoxLayout(card);
        col->setContentsMargins(16, 14, 16, 14);
        col->setSpacing(10);
        auto* title = new QLabel(g, card);
        title->setObjectName("heroSummary");
        col->addWidget(title);
        groupLayouts[g] = col;
        root->addWidget(card);
    }

    for (const Tweak& t : all) {
        auto* box = new QCheckBox(t.title, this);
        box->setChecked(t.isOn());
        auto* desc = new QLabel(t.desc, this);
        desc->setObjectName("secondary");
        desc->setWordWrap(true);
        auto* row = new QVBoxLayout;
        row->setSpacing(2);
        row->addWidget(box);
        row->addWidget(desc);
        groupLayouts[t.group]->addLayout(row);

        connect(box, &QCheckBox::toggled, this, [&t](bool on) { t.apply(on); });
        rows_ << Row{&t, box};
    }

    root->addStretch(1);
}

} // namespace dc
