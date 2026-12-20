#pragma once
#include <QMap>
#include <QTimer>
#include <QWidget>
#include "treasure/netadapter.h"

class QLabel;

namespace dc {

// 桌面悬浮挂件：展示活动网卡上下行速率，可拖动、滚轮调透明度、独立明暗切换。
class FloatingWidget : public QWidget {
    Q_OBJECT
public:
    explicit FloatingWidget(QWidget* parent = nullptr);

    void setDark(bool dark);

protected:
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;
    void contextMenuEvent(QContextMenuEvent* e) override;

private slots:
    void refresh();

private:
    void applyStyle();

    QLabel* titleLabel_ = nullptr;
    QLabel* txLabel_ = nullptr;
    QLabel* rxLabel_ = nullptr;
    QTimer* timer_ = nullptr;
    QPoint dragPos_;
    bool dark_ = true;
    qreal opacity_ = 0.92;

    struct Snap { qint64 sent = 0; qint64 recv = 0; qint64 ms = 0; };
    QMap<QString, Snap> last_;
};

} // namespace dc
