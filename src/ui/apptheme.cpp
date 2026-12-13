#include "apptheme.h"

#include <QApplication>
#include <QFont>

namespace dc {

namespace {

const char* kAppleStyle = R"(
QWidget {
    background-color: #F5F5F7;
    color: #1D1D1F;
    font-family: "SF Pro Text", "PingFang SC", "Microsoft YaHei", "Segoe UI", sans-serif;
    font-size: 13px;
}

/* 圆角白色卡片 */
QFrame#card {
    background-color: #FFFFFF;
    border-radius: 12px;
}

QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1D1D1F;
}
QLabel#secondary { color: #86868B; }

/* 按钮 */
QPushButton {
    background-color: #FFFFFF;
    border: 1px solid #D2D2D7;
    border-radius: 8px;
    padding: 7px 16px;
    color: #1D1D1F;
}
QPushButton:hover  { background-color: #ECECEE; }
QPushButton:pressed { background-color: #E0E0E5; }
QPushButton:disabled {
    color: #AEAEB2;
    background-color: #F2F2F5;
    border-color: #E5E5EA;
}
QPushButton#primary {
    background-color: #007AFF;
    border: none;
    color: #FFFFFF;
}
QPushButton#primary:hover  { background-color: #1A86FF; }
QPushButton#primary:pressed { background-color: #0066D6; }

/* 复选框：圆角方形，勾选蓝底白勾 */
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border-radius: 5px;
    border: 1px solid #C7C7CC;
    background-color: #FFFFFF;
}
QCheckBox::indicator:hover { border-color: #007AFF; }
QCheckBox::indicator:checked {
    background-color: #007AFF;
    border-color: #007AFF;
    image: url(:/icons/check.svg);
}

/* 表格 */
QTableView {
    background-color: #FFFFFF;
    border: none;
    border-radius: 12px;
    gridline-color: #ECECEE;
    selection-background-color: rgba(0, 122, 255, 0.12);
    selection-color: #1D1D1F;
}
QTableView::item { padding: 6px 8px; }
QHeaderView::section {
    background-color: #FFFFFF;
    color: #86868B;
    border: none;
    border-bottom: 1px solid #ECECEE;
    padding: 8px;
    font-weight: 600;
}

/* 下拉框 */
QComboBox {
    background-color: #FFFFFF;
    border: 1px solid #D2D2D7;
    border-radius: 8px;
    padding: 6px 10px;
    min-height: 20px;
}
QComboBox:hover { border-color: #007AFF; }
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #D2D2D7;
    border-radius: 8px;
    selection-background-color: rgba(0, 122, 255, 0.12);
}

/* 进度条 */
QProgressBar {
    background-color: #E8E8ED;
    border: none;
    border-radius: 6px;
    height: 8px;
    text-align: center;
}
QProgressBar::chunk { background-color: #007AFF; border-radius: 6px; }

/* 页面大标题 */
QLabel#pageTitle {
    font-size: 20px;
    font-weight: 700;
    color: #1D1D1F;
}

/* 左侧导航栏（深色） */
QListWidget#sideBar {
    background-color: #1E2A38;
    border: none;
    padding: 10px 8px;
    outline: none;
}
QListWidget#sideBar::item {
    color: #C9D3DE;
    padding: 12px 16px;
    border-radius: 10px;
    margin: 3px 4px;
    font-size: 14px;
}
QListWidget#sideBar::item:hover {
    background-color: rgba(255, 255, 255, 0.08);
    color: #FFFFFF;
}
QListWidget#sideBar::item:selected {
    background-color: #2D6CDF;
    color: #FFFFFF;
    font-weight: 600;
}
)";

} // namespace

void applyAppleStyle(QApplication& app)
{
    QFont font;
    font.setFamily("SF Pro Text");
    font.setPointSize(13);
    app.setFont(font);
    app.setStyleSheet(QString::fromUtf8(kAppleStyle));
}

} // namespace dc
