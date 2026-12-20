#include "backgroundwidget.h"

#include <QPainter>
#include <QPaintEvent>
#include <QPixmap>
#include <QFileInfo>
#include <QLinearGradient>

namespace dc {

BackgroundWidget::BackgroundWidget(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_StyledBackground, false);
}

void BackgroundWidget::setTheme(const ThemeConfig& cfg)
{
    cfg_ = cfg;
    loadPixmap();
    update();
}

void BackgroundWidget::loadPixmap()
{
    if (bgPix_) {
        delete bgPix_;
        bgPix_ = nullptr;
    }

    if (cfg_.bgMode != "image" || cfg_.bgImage.isEmpty()) return;
    if (!QFileInfo::exists(cfg_.bgImage)) return;

    auto* pix = new QPixmap(cfg_.bgImage);
    if (pix->isNull()) {
        delete pix;
        return;
    }
    bgPix_ = pix;
}

void BackgroundWidget::paintEvent(QPaintEvent* ev)
{
    Q_UNUSED(ev)
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // 纯色基底：上深下浅的柔和渐变；浅色模式使用浅色调和
    QColor top(cfg_.resolvedBgColor());
    QColor bottom = top.lighter(118);
    QLinearGradient bg(0, 0, 0, height());
    bg.setColorAt(0.0, top);
    bg.setColorAt(1.0, bottom);
    p.fillRect(rect(), bg);

    // 背景图：cover 缩放并居中裁剪铺满
    if (bgPix_ && !bgPix_->isNull()) {
        const QSize ws = rect().size();
        const QSize ps = bgPix_->size();
        const qreal scale = qMax(qreal(ws.width()) / ps.width(),
                                 qreal(ws.height()) / ps.height());
        const QSize scaled(ps.width() * scale, ps.height() * scale);
        QPixmap sp = bgPix_->scaled(scaled, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        const int x = (ws.width() - sp.width()) / 2;
        const int y = (ws.height() - sp.height()) / 2;
        p.drawPixmap(x, y, sp);

        // 半透明蒙层：压暗背景图，保证标题文字在任何图上对比清晰
        QColor veil(cfg_.resolvedBgColor());
        veil.setAlpha(205);
        p.fillRect(rect(), veil);
    }
}

} // namespace dc
