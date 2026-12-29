#pragma once
#include <QColor>
#include <QStyledItemDelegate>

namespace dc {

// 占用大小列委托：文字大小 + 下方一条按当前可见集最大值归一化的占用条，
// 让大体量条目一眼可辨。
class SizeDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit SizeDelegate(QColor accent, QObject* parent = nullptr);

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

private:
    QColor accent_;
};

} // namespace dc
