#include "checkdelegate.h"
#include "resultmodel.h"

#include <QPainter>
#include <QStyleOptionButton>
#include <QPixmap>
#include <QFile>
#include <QSvgRenderer>

namespace dc {

namespace {
// 读取对勾 SVG 并按主题主色着色，渲染到指定尺寸
QPixmap renderCheck(const QColor& accent, const QSize& size)
{
    QFile f(":/icons/check.svg");
    if (!f.open(QIODevice::ReadOnly)) return {};
    QByteArray svg = f.readAll();
    f.close();
    svg.replace("#FFFFFF", accent.name().toLatin1());

    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) return {};
    QPixmap pm(size);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    renderer.render(&p);
    p.end();
    return pm;
}
} // namespace

CheckDelegate::CheckDelegate(QColor accent, QObject* parent)
    : QStyledItemDelegate(parent), accent_(std::move(accent))
{
}

QSize CheckDelegate::sizeHint(const QStyleOptionViewItem& option,
                               const QModelIndex& index) const
{
    return QStyledItemDelegate::sizeHint(option, index);
}

void CheckDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    // 分组头行：不绘制勾选指示器，留空作为聚合行。
    if (index.data(ResultModel::RowTypeRole).toInt() == 1) {
        painter->restore();
        return;
    }

    const bool checked = index.data(Qt::CheckStateRole).toInt() == Qt::Checked;

    // 指示器在单元格内居中（水平 + 垂直）
    const int side = kIndicatorSize;
    const int x = option.rect.center().x() - side / 2;
    const int y = option.rect.center().y() - side / 2;
    QRect box(x, y, side, side);

    QStyleOptionButton btn;
    btn.rect = box;
    btn.state = QStyle::State_Enabled;
    if (checked) btn.state |= QStyle::State_On;
    else         btn.state |= QStyle::State_Off;
    if (option.state & QStyle::State_MouseOver) btn.state |= QStyle::State_MouseOver;

    // 底色（未勾选态用中性半透明灰，深浅主题下都可辨）
    painter->setPen(QPen(QColor(checked ? accent_ : QColor(128, 140, 150, 150)), 1));
    painter->setBrush(QColor(checked ? accent_ : QColor(128, 140, 150, 40)));
    painter->drawRoundedRect(box, 5, 5);

    // 选中态对勾
    if (checked) {
        const QPixmap pm = renderCheck(QColor("#FFFFFF"), QSize(side, side));
        if (!pm.isNull()) painter->drawPixmap(box, pm);
    }

    painter->restore();
}

} // namespace dc
