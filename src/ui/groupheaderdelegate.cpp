#include "groupheaderdelegate.h"
#include "resultmodel.h"

#include <QPainter>
#include <QPolygon>
#include <QFont>

namespace dc {

GroupHeaderDelegate::GroupHeaderDelegate(QColor accent, QObject* parent)
    : QStyledItemDelegate(parent), accent_(std::move(accent))
{
}

void GroupHeaderDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                                 const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const bool collapsed = index.data(ResultModel::GroupCollapsedRole).toBool();
    const QRect r = option.rect.adjusted(8, 0, -8, 0);

    // 仅名称列自绘分组头；其余列按默认弱化文本渲染，避免重复画底色/箭头。
    if (index.column() != ResultModel::Name) {
        QStyleOptionViewItem opt(option);
        opt.palette.setColor(QPalette::Text, option.palette.color(QPalette::Text));
        QStyledItemDelegate::paint(painter, opt, index);
        painter->restore();
        return;
    }

    // 分组头底色：比条目行略深的中性底，配合加粗标题形成层级。
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(128, 140, 150, 22));
    painter->drawRoundedRect(r, 6, 6);

    // 三角箭头：展开向右下，收起向右（▶ 旋转）。箭头纵向居中。
    const int ax = r.left() + kNameIndent - kArrowGap - kArrowSize / 2;
    const int ay = r.center().y();
    QPolygon tri;
    if (collapsed) {
        // 收起：朝右 ▶
        tri << QPoint(ax - kArrowSize / 2, ay - kArrowSize / 2)
            << QPoint(ax - kArrowSize / 2, ay + kArrowSize / 2)
            << QPoint(ax + kArrowSize / 2, ay);
    } else {
        // 展开：朝下 ▼
        tri << QPoint(ax - kArrowSize / 2, ay - kArrowSize / 2)
            << QPoint(ax + kArrowSize / 2, ay - kArrowSize / 2)
            << QPoint(ax, ay + kArrowSize / 2);
    }
    painter->setBrush(accent_);
    painter->drawPolygon(tri);

    // 名称文字：加粗、略大；其余辅助列交给默认弱化渲染。
    QFont f = painter->font();
    f.setBold(true);
    f.setPointSize(10);
    painter->setFont(f);
    painter->setPen(option.palette.color(QPalette::Text));

    const QRect textRect(r.left() + kNameIndent, r.top(),
                         r.width() - kNameIndent, r.height());
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
                      index.data(Qt::DisplayRole).toString());

    painter->restore();
}

} // namespace dc
