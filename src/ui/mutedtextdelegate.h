#pragma once
#include <QColor>
#include <QStyledItemDelegate>

namespace dc {

// 弱化文本委托：以浅灰蓝色绘制单元格文字（选中时保持弱化），
// 用于路径 / 说明等辅助列，让名称列在视觉上更突出。
class MutedTextDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit MutedTextDelegate(QColor color, QObject* parent = nullptr);

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

private:
    QColor color_;
};

} // namespace dc
