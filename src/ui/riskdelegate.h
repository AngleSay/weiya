#pragma once
#include <QColor>
#include <QStyledItemDelegate>

namespace dc {

// 风险列委托：用绿/黄/灰小徽章 + 文字展示风险档位，颜色跟随 RiskLevel。
class RiskDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit RiskDelegate(QObject* parent = nullptr);

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
};

} // namespace dc
