#include "splashscreen.h"

#include <QPainter>
#include <QPainterPath>
#include <QVBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QGraphicsOpacityEffect>
#include <QTimer>
#include <QElapsedTimer>
#include <QScreen>
#include <QGuiApplication>
#include <QtMath>

namespace dc {

namespace {
constexpr int kSplashW = 520;
constexpr int kSplashH = 340;
} // namespace

SplashScreen::SplashScreen(QWidget* parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose, true);
    setFixedSize(kSplashW, kSplashH);

    // 背景图 cover 缩放后缓存，paintEvent 直接用
    bg_ = QImage(QStringLiteral(":/images/splash.jpg"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(48, 56, 48, 40);
    root->setSpacing(14);
    root->addStretch();

    title_ = new QLabel(QStringLiteral("薇雅 WeiYa"), this);
    title_->setAlignment(Qt::AlignCenter);
    QFont tf = title_->font();
    tf.setPointSize(30);
    tf.setBold(true);
    title_->setFont(tf);
    title_->setStyleSheet("color: #FFFFFF; letter-spacing: 4px;");
    root->addWidget(title_);

    auto* sub = new QLabel(QStringLiteral("轻巧 · 安全 · 智能的系统清理助手"), this);
    sub->setAlignment(Qt::AlignCenter);
    sub->setStyleSheet("color: rgba(255,255,255,210); font-size: 13px;");
    root->addWidget(sub);

    root->addStretch();

    bar_ = new QProgressBar(this);
    bar_->setRange(0, 100);
    bar_->setTextVisible(false);
    bar_->setFixedHeight(6);
    bar_->setStyleSheet(
        "QProgressBar { background: rgba(255,255,255,40); border: none; border-radius: 3px; }"
        "QProgressBar::chunk { background: #7BE0C6; border-radius: 3px; }");
    root->addWidget(bar_);

    message_ = new QLabel(QStringLiteral("正在加载…"), this);
    message_->setAlignment(Qt::AlignCenter);
    message_->setStyleSheet("color: rgba(255,255,255,200); font-size: 12px;");
    root->addWidget(message_);

    // 初始透明，淡入
    auto* eff = new QGraphicsOpacityEffect(this);
    eff->setOpacity(0.0);
    setGraphicsEffect(eff);
    fadeIn_ = new QPropertyAnimation(eff, "opacity", this);
    fadeIn_->setDuration(300);
    fadeIn_->setStartValue(0.0);
    fadeIn_->setEndValue(1.0);
    fadeIn_->start();

    fadeOut_ = new QPropertyAnimation(eff, "opacity", this);
    fadeOut_->setDuration(350);
    fadeOut_->setStartValue(1.0);
    fadeOut_->setEndValue(0.0);
    connect(fadeOut_, &QPropertyAnimation::finished, this, [this] {
        emit finished();
        close();   // 配合 WA_DeleteOnClose 由事件循环安全回收
    });

    // 最短展示时长控制：避免启动过快导致闪屏一闪而过
    clock_ = new QElapsedTimer;
    clock_->start();
    holdTimer_ = new QTimer(this);
    holdTimer_->setSingleShot(true);
    connect(holdTimer_, &QTimer::timeout, this, [this] { doFadeOut(); });

    // 屏幕居中
    if (QScreen* scr = QGuiApplication::primaryScreen()) {
        const QRect g = scr->availableGeometry();
        move(g.center() - QPoint(kSplashW / 2, kSplashH / 2));
    }
}

void SplashScreen::setProgress(int value, const QString& message)
{
    progress_ = qBound(0, value, 100);
    bar_->setValue(progress_);
    if (!message.isEmpty()) {
        messageText_ = message;
        message_->setText(message);
    }
}

void SplashScreen::fadeOut()
{
    // 未满最短展示时长则等待，到点再淡出
    constexpr qint64 kMinShowMs = 2200;
    const qint64 elapsed = clock_->elapsed();
    if (elapsed < kMinShowMs) {
        holdTimer_->start(kMinShowMs - elapsed);
    } else {
        doFadeOut();
    }
}

void SplashScreen::doFadeOut()
{
    if (fadeOut_->state() == QPropertyAnimation::Running) return;
    fadeOut_->start();
}

void SplashScreen::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::SmoothPixmapTransform);

    // 圆角裁剪
    QPainterPath path;
    path.addRoundedRect(rect(), 18, 18);
    p.setClipPath(path);

    // 背景 cover 铺满
    if (!bg_.isNull()) {
        const QSize src = bg_.size();
        const QSize dst = size();
        const qreal scale = qMax(dst.width() / qreal(src.width()),
                                 dst.height() / qreal(src.height()));
        const QSize scaled = src * scale;
        const QPoint off((dst.width() - scaled.width()) / 2,
                          (dst.height() - scaled.height()) / 2);
        p.drawImage(QRect(off, scaled), bg_);
    }

    // 半透明压暗层，保证白色文字可读
    p.fillRect(rect(), QColor(18, 22, 30, 150));

    p.end();
}

} // namespace dc
