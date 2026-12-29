#pragma once
#include <QColor>
#include <QStyledItemDelegate>

namespace dc {

// 侧栏导航委托：分组头顶格排布，下级条目向右缩进形成两级层级；
// 按角色分别绘制图标与文字，选中态沿用视图背景，仅自绘前景。
class NavDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    NavDelegate(QColor textColor, QColor groupColor, QObject* parent = nullptr);

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;
    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override;

    // 分组头 / 条目左缩进（像素）
    static constexpr int kGroupIndent = 14;
    static constexpr int kItemIndent  = 30;
    static constexpr int kGroupIcon   = 15;
    static constexpr int kItemIcon    = 17;

private:
    QColor textColor_;
    QColor groupColor_;
};

} // namespace dc
