#pragma once
#include <QColor>
#include <QStyledItemDelegate>

namespace dc {

// 分组头行委托：绘制展开 / 收起三角箭头、缩进与加粗标题，
// 与普通条目行区分；名称列之外的辅助列在分组头行弱化渲染。
class GroupHeaderDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit GroupHeaderDelegate(QColor accent, QObject* parent = nullptr);

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

    // 三角箭头边长（像素）
    static constexpr int kArrowSize = 10;
    // 箭头到名称文字的间距
    static constexpr int kArrowGap = 8;
    // 名称文字相对条目行的左缩进
    static constexpr int kNameIndent = 18;

private:
    QColor accent_;
};

} // namespace dc
