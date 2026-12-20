#include "floatingwidget.h"

#include <QAction>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QMenu>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QVBoxLayout>
#include <QLabel>
#include <QSettings>
#include <QResizeEvent>

namespace dc {

FloatingWidget::FloatingWidget(QWidget* parent) : QWidget(parent)
{
    setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool);
    setAttribute(Qt::WA_TranslucentBackground, true);

    QSettings s("WeiYa", "WeiYa");
    const int w = s.value("floating/width", 180).toInt();
    const int h = s.value("floating/height", 96).toInt();
    setMinimumSize(180, 96);
    setMaximumSize(360, 220);
    resize(qBound(180, w, 360), qBound(96, h, 220));
    setWindowOpacity(opacity_);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(12, 10, 12, 10);
    lay->setSpacing(6);

    titleLabel_ = new QLabel(QStringLiteral("网卡挂件"), this);
    txLabel_ = new QLabel(this);
    rxLabel_ = new QLabel(this);
    lay->addWidget(titleLabel_);
    lay->addWidget(txLabel_);
    lay->addWidget(rxLabel_);

    applyStyle();

    timer_ = new QTimer(this);
    timer_->setInterval(2000);
    connect(timer_, &QTimer::timeout, this, &FloatingWidget::refresh);
    timer_->start();
    refresh();
}

bool FloatingWidget::inResizeGrip(const QPoint& e) const
{
    const QPoint local = mapFromGlobal(e);
    return local.x() >= width() - kGrip && local.y() >= height() - kGrip;
}

void FloatingWidget::setDark(bool dark)
{
    dark_ = dark;
    applyStyle();
}

void FloatingWidget::applyStyle()
{
    const QString bg = dark_ ? QStringLiteral("rgba(23,31,41,0.92)")
                             : QStringLiteral("rgba(242,246,250,0.95)");
    const QString fg = dark_ ? QStringLiteral("#F2F6FA") : QStringLiteral("#1B242E");
    const QString sub = dark_ ? QStringLiteral("#A6B6C4") : QStringLiteral("#5A6B7B");
    setStyleSheet(QStringLiteral(
        "QWidget { background: %1; border-radius: 14px; }"
        "QLabel { color: %2; }"
        "QLabel#title { font-weight: 600; color: %2; }"
        ).arg(bg, fg));
    titleLabel_->setObjectName(QStringLiteral("title"));
    txLabel_->setStyleSheet(QStringLiteral("color: #5AA0FF;"));
    rxLabel_->setStyleSheet(QStringLiteral("color: #40C882;"));
    Q_UNUSED(sub);
}

void FloatingWidget::refresh()
{
    QString err;
    const auto adapters = treasure::enumerateAdapters(&err);
    const treasure::AdapterInfo* cur = nullptr;
    for (const auto& a : adapters) {
        if (a.up) { cur = &a; break; }
    }
    if (!cur) {
        titleLabel_->setText(QStringLiteral("无活动网卡"));
        txLabel_->setText(QStringLiteral("↑ 0 B/s"));
        rxLabel_->setText(QStringLiteral("↓ 0 B/s"));
        return;
    }

    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    Snap& s = last_[cur->guid];
    qint64 tx = 0, rx = 0;
    if (s.ms > 0) {
        const double secs = qMax(1.0, (now - s.ms) / 1000.0);
        tx = qMax<qint64>(0, (cur->bytesSent - s.sent) / static_cast<qint64>(secs));
        rx = qMax<qint64>(0, (cur->bytesRecv - s.recv) / static_cast<qint64>(secs));
    }
    s.sent = cur->bytesSent;
    s.recv = cur->bytesRecv;
    s.ms = now;

    titleLabel_->setText(cur->name);
    txLabel_->setText(QStringLiteral("↑ %1").arg(treasure::formatRate(tx)));
    rxLabel_->setText(QStringLiteral("↓ %1").arg(treasure::formatRate(rx)));
}

void FloatingWidget::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        if (inResizeGrip(e->globalPosition().toPoint())) {
            resizing_ = true;
            resizeOrigin_ = e->globalPosition().toPoint();
            originSize_ = size();
            e->accept();
            return;
        }
        dragPos_ = e->globalPosition().toPoint() - frameGeometry().topLeft();
        e->accept();
    }
}

void FloatingWidget::mouseMoveEvent(QMouseEvent* e)
{
    if (resizing_) {
        const QPoint delta = e->globalPosition().toPoint() - resizeOrigin_;
        const int nw = qBound(180, originSize_.width() + delta.x(), 360);
        const int nh = qBound(96, originSize_.height() + delta.y(), 220);
        resize(nw, nh);
        e->accept();
        return;
    }
    if (e->buttons() & Qt::LeftButton) {
        move(e->globalPosition().toPoint() - dragPos_);
        e->accept();
        return;
    }
    // 悬停在手柄上提示缩放光标
    setCursor(inResizeGrip(e->globalPosition().toPoint()) ? Qt::SizeFDiagCursor : Qt::ArrowCursor);
}

void FloatingWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (resizing_) {
        resizing_ = false;
        QSettings s("WeiYa", "WeiYa");
        s.setValue("floating/width", width());
        s.setValue("floating/height", height());
    }
    e->accept();
}

void FloatingWidget::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (!resizing_) {
        QSettings s("WeiYa", "WeiYa");
        s.setValue("floating/width", width());
        s.setValue("floating/height", height());
    }
}

void FloatingWidget::wheelEvent(QWheelEvent* e)
{
    const int delta = e->angleDelta().y();
    opacity_ = qBound(0.4, opacity_ + (delta > 0 ? 0.05 : -0.05), 1.0);
    setWindowOpacity(opacity_);
    e->accept();
}

void FloatingWidget::contextMenuEvent(QContextMenuEvent* e)
{
    QMenu menu(this);
    auto* actTheme = menu.addAction(dark_ ? QStringLiteral("切换浅色") : QStringLiteral("切换深色"));
    connect(actTheme, &QAction::triggered, this, [this] { setDark(!dark_); });
    auto* actClose = menu.addAction(QStringLiteral("关闭挂件"));
    connect(actClose, &QAction::triggered, this, &FloatingWidget::close);
    menu.exec(e->globalPos());
}

} // namespace dc
