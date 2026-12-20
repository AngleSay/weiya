#pragma once
#include <QLabel>

class QTimer;

namespace dc {

// 动态 3D 七彩流光标题：
// 彩虹渐变随时间平移形成流光；多层偏移阴影 + 顶部高光营造立体感。
class RainbowTitleLabel : public QLabel {
    Q_OBJECT
public:
    explicit RainbowTitleLabel(QWidget* parent = nullptr);
    explicit RainbowTitleLabel(const QString& text, QWidget* parent = nullptr);

protected:
    void paintEvent(QPaintEvent* ev) override;
    void showEvent(QShowEvent* e) override;
    void hideEvent(QHideEvent* e) override;
    void changeEvent(QEvent* e) override;

private slots:
    void advance();

private:
    bool isMinimized() const;
    QTimer* timer_ = nullptr;
    int phase_ = 0;   // 0..255 流光相位
};

} // namespace dc
