#include "riskdelegate.h"
#include "resultitem.h"

#include <QPainter>

namespace dc {

RiskDelegate::RiskDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

void RiskDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const RiskLevel level = static_cast<RiskLevel>(
        index.data(Qt::UserRole + 1).toInt());
    const QString text = index.data(Qt::DisplayRole).toString();
    const QColor color = riskColor(level);

    QRect r = option.rect.adjusted(8, 6, -8, -6);
    const qreal radius = 5.0;

    // 圆角徽章底色（低饱和）+ 左侧竖条强调色
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(color.red(), color.green(), color.blue(), 38));
    painter->drawRoundedRect(r, radius, radius);
    painter->fillRect(QRect(r.left(), r.top() + 5, 3, r.height() - 10), color);

    painter->setPen(color);
    QFont f = painter->font();
    f.setPointSize(10);
    painter->setFont(f);
    QRect textRect = r.adjusted(12, 0, -6, 0);
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);

    painter->restore();
}

} // namespace dc
