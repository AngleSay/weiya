#pragma once
#include <QList>
#include <QWidget>

class QCheckBox;

namespace dc {
struct Tweak;

// 系统优化面板：性能 / 隐私 / 外观分组开关，切换即写 HKCU 注册表，标注可回滚。
class OptimizationWidget : public QWidget {
    Q_OBJECT
public:
    explicit OptimizationWidget(QWidget* parent = nullptr);

private:
    struct Row { const Tweak* tweak; QCheckBox* box; };
    QList<Row> rows_;
};

} // namespace dc
