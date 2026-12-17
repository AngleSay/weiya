#pragma once
#include <QColor>
#include <QStyledItemDelegate>

namespace dc {

// 勾选列专用委托：自绘复选框并把指示器命中热区扩大到整个勾选列单元格，
// 避免默认委托在自定义 QSS / 暗色主题下指示器热区偏小、点击对不准的问题。
class CheckDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit CheckDelegate(QColor accent, QObject* parent = nullptr);

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;

    // 指示器在单元格内的尺寸 / 纵向居中偏移
    static constexpr int kIndicatorSize = 18;
    static constexpr int kIndicatorMargin = 12;

private:
    QColor accent_;
};

} // namespace dc
