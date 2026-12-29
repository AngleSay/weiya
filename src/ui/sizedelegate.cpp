#include "sizedelegate.h"
#include "resultmodel.h"
#include "resultitem.h"
#include "filesystemutil.h"

#include <QPainter>

namespace dc {

namespace {
// 占用条在单元格内的几何
constexpr int kBarH = 4;
constexpr int kBarGap = 4;
} // namespace

SizeDelegate::SizeDelegate(QColor accent, QObject* parent)
    : QStyledItemDelegate(parent), accent_(std::move(accent))
{
}

void SizeDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                         const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const qint64 bytes = index.data(ResultModel::SizeRole).toLongLong();
    const qint64 maxBytes = index.data(ResultModel::SizeMaxRole).toLongLong();
    const QString text = fsutil::formatSize(bytes);

    const QRect r = option.rect.adjusted(8, 4, -8, -4);
    const bool hover = option.state & QStyle::State_MouseOver;

    // 文字区：上方一行，垂直居中偏上
    QFont f = painter->font();
    f.setPointSize(10);
    painter->setFont(f);
    painter->setPen(option.palette.color(QPalette::Text));
    QRect textRect(r.left(), r.top(), r.width(), r.height() - kBarH - kBarGap);
    painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, text);

    // 占用条：底部一条轨道，前景按体量占比填充；0 字节 / 无对比基准时不画前景。
    const QRect barRect(r.left(), r.bottom() - kBarH, r.width(), kBarH);
    painter->setPen(Qt::NoPen);
    painter->setBrush(QColor(128, 140, 150, 36));
    painter->drawRoundedRect(barRect, kBarH / 2.0, kBarH / 2.0);

    if (bytes > 0 && maxBytes > 0) {
        const qreal ratio = qBound(0.0, qreal(bytes) / qreal(maxBytes), 1.0);
        const int fillW = qMax(kBarH, int(barRect.width() * ratio));
        QRect fillRect(barRect.left(), barRect.top(), fillW, kBarH);
        painter->setBrush(hover ? accent_.lighter(115) : accent_);
        painter->drawRoundedRect(fillRect, kBarH / 2.0, kBarH / 2.0);
    }

    painter->restore();
}

} // namespace dc
