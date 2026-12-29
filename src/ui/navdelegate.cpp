#include "navdelegate.h"

#include <QPainter>
#include <QIcon>
#include <QFontMetrics>

namespace dc {

NavDelegate::NavDelegate(QColor textColor, QColor groupColor, QObject* parent)
    : QStyledItemDelegate(parent), textColor_(std::move(textColor)),
      groupColor_(std::move(groupColor))
{
}

void NavDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                        const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const bool isGroup = index.data(Qt::UserRole + 1).toInt() == 0;
    const QRect r = option.rect;

    const int indent   = isGroup ? kGroupIndent : kItemIndent;
    const int iconSize = isGroup ? kGroupIcon : kItemIcon;

    QColor fg = isGroup ? groupColor_ : textColor_;
    if (!isGroup && (option.state & QStyle::State_Selected))
        fg = option.palette.color(QPalette::HighlightedText);

    int x = indent;
    const QIcon icon = index.data(Qt::DecorationRole).value<QIcon>();
    if (!icon.isNull()) {
        const QRect ir(x, r.center().y() - iconSize / 2, iconSize, iconSize);
        icon.paint(painter, ir);
        x += iconSize + 8;
    }

    QFont f = painter->font();
    f.setPointSize(isGroup ? 11 : 13);
    f.setBold(isGroup);
    painter->setFont(f);
    painter->setPen(fg);

    const QRect textRect(x, r.top(), r.right() - x, r.height());
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter,
                      index.data(Qt::DisplayRole).toString());

    painter->restore();
}

QSize NavDelegate::sizeHint(const QStyleOptionViewItem& option,
                            const QModelIndex& index) const
{
    const bool isGroup = index.data(Qt::UserRole + 1).toInt() == 0;
    return QSize(option.rect.width(), isGroup ? 34 : 38);
}

} // namespace dc
