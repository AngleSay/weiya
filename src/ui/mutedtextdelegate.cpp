#include "mutedtextdelegate.h"

#include <QPainter>

namespace dc {

MutedTextDelegate::MutedTextDelegate(QColor color, QObject* parent)
    : QStyledItemDelegate(parent), color_(std::move(color))
{
}

void MutedTextDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                              const QModelIndex& index) const
{
    // 覆盖调色板文字色（含选中态），其余绘制流程交给默认实现
    QStyleOptionViewItem opt(option);
    opt.palette.setColor(QPalette::Text, color_);
    opt.palette.setColor(QPalette::HighlightedText, color_);
    QStyledItemDelegate::paint(painter, opt, index);
}

} // namespace dc
