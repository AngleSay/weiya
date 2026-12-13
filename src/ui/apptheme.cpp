#include "apptheme.h"

#include <QApplication>
#include <QFont>

namespace dc {

namespace {

// 腾讯电脑管家风格：浅色导航 + 明亮蓝白内容区 + 腾讯蓝主按钮 + 圆角白卡片。
const char* kTencentStyle = R"(
QWidget {
    background-color: #F3F7FB;
    color: #1A2B3C;
    font-family: "Microsoft YaHei", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}

/* 圆角白色卡片 */
QFrame#card {
    background-color: #FFFFFF;
    border-radius: 12px;
    border: 1px solid #EAF1F7;
}

QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1A2B3C;
}
QLabel#secondary { color: #7A8CA0; }

/* 主按钮：腾讯蓝实心 */
QPushButton#primary {
    background-color: #1296DB;
    border: none;
    border-radius: 8px;
    padding: 8px 18px;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#primary:hover  { background-color: #0E84C4; }
QPushButton#primary:pressed { background-color: #0C73A8; }
QPushButton#primary:disabled {
    background-color: #BFDCEF;
    color: #FFFFFF;
}

/* 危险操作按钮：红色实心 */
QPushButton#danger {
    background-color: #E5484D;
    border: none;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#danger:hover  { background-color: #D13A3F; }
QPushButton#danger:pressed { background-color: #B52F34; }
QPushButton#danger:disabled {
    background-color: #F2B6B8;
    color: #FFFFFF;
}

/* 次按钮：白底蓝边 */
QPushButton {
    background-color: #FFFFFF;
    border: 1px solid #C9DCEC;
    border-radius: 8px;
    padding: 8px 16px;
    color: #2B4A63;
}
QPushButton:hover  { background-color: #EAF4FC; border-color: #1296DB; }
QPushButton:pressed { background-color: #DCEEF9; }
QPushButton:disabled {
    color: #A9BCCB;
    background-color: #F2F7FB;
    border-color: #E1ECF3;
}

/* 复选框：圆角方形，勾选蓝底白勾 */
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border-radius: 5px;
    border: 1px solid #C2D4E4;
    background-color: #FFFFFF;
}
QCheckBox::indicator:hover { border-color: #1296DB; }
QCheckBox::indicator:checked {
    background-color: #1296DB;
    border-color: #1296DB;
    image: url(:/icons/check.svg);
}

/* 表格 */
QTableView {
    background-color: #FFFFFF;
    border: none;
    border-radius: 12px;
    gridline-color: #EAF1F7;
    selection-background-color: rgba(18, 150, 219, 0.12);
    selection-color: #1A2B3C;
}
QTableView::item { padding: 6px 8px; }
QHeaderView::section {
    background-color: #FFFFFF;
    color: #7A8CA0;
    border: none;
    border-bottom: 1px solid #EAF1F7;
    padding: 9px;
    font-weight: 600;
}

/* 下拉框 */
QComboBox {
    background-color: #FFFFFF;
    border: 1px solid #C9DCEC;
    border-radius: 8px;
    padding: 6px 10px;
    min-height: 20px;
}
QComboBox:hover { border-color: #1296DB; }
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #C9DCEC;
    border-radius: 8px;
    selection-background-color: rgba(18, 150, 219, 0.12);
}

/* 进度条 */
QProgressBar {
    background-color: #E4EDF4;
    border: none;
    border-radius: 6px;
    height: 8px;
    text-align: center;
}
QProgressBar::chunk { background-color: #1296DB; border-radius: 6px; }

/* 页面大标题 */
QLabel#pageTitle {
    font-size: 20px;
    font-weight: 700;
    color: #16283A;
}

/* 左侧导航栏（浅色） */
QListWidget#sideBar {
    background-color: #FFFFFF;
    border: none;
    border-right: 1px solid #EAF1F7;
    padding: 12px 8px;
    outline: none;
}
QListWidget#sideBar::item {
    color: #33475B;
    padding: 12px 16px;
    border-radius: 10px;
    margin: 3px 4px;
    font-size: 14px;
    border-left: 3px solid transparent;
}
QListWidget#sideBar::item:hover {
    background-color: #F0F6FC;
    color: #1A2B3C;
}
QListWidget#sideBar::item:selected {
    background-color: #E5F2FC;
    color: #1296DB;
    font-weight: 600;
    border-left: 3px solid #1296DB;
}
)";

} // namespace

void applyTencentStyle(QApplication& app)
{
    QFont font;
    font.setFamily("Microsoft YaHei");
    font.setPointSize(13);
    app.setFont(font);
    app.setStyleSheet(QString::fromUtf8(kTencentStyle));
}

} // namespace dc
