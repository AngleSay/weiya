#include "apptheme.h"

#include <QApplication>
#include <QFont>

namespace dc {

namespace {

// 腾讯电脑管家风格：深蓝品牌侧栏 + 明亮蓝白内容区 + 渐变蓝主按钮 + 圆角白卡片。
const char* kTencentStyle = R"(
QWidget {
    background-color: #EEF3F9;
    color: #1C2E3F;
    font-family: "Microsoft YaHei", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}

/* 圆角白色卡片 */
QFrame#card {
    background-color: #FFFFFF;
    border-radius: 14px;
    border: 1px solid #E6EFF6;
}

QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1C2E3F;
}
QLabel#secondary { color: #6B7D90; }

/* 主按钮：腾讯蓝渐变实心 */
QPushButton#primary {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #21A4E4, stop:1 #1296DB);
    border: none;
    border-radius: 10px;
    padding: 9px 22px;
    color: #FFFFFF;
    font-weight: 600;
    font-size: 13px;
}
QPushButton#primary:hover  { background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #33B0EC, stop:1 #169FD6); }
QPushButton#primary:pressed { background-color: #0E80B8; }
QPushButton#primary:disabled {
    background-color: #BFDCEF;
    color: #FFFFFF;
}

/* 危险操作按钮：红色渐变实心 */
QPushButton#danger {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #F2555A, stop:1 #E5484D);
    border: none;
    border-radius: 10px;
    padding: 9px 18px;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#danger:hover  { background-color: #D93A3F; }
QPushButton#danger:pressed { background-color: #B52F34; }
QPushButton#danger:disabled {
    background-color: #F2B6B8;
    color: #FFFFFF;
}

/* 次按钮：白底浅蓝边 */
QPushButton {
    background-color: #FFFFFF;
    border: 1px solid #D6E6F2;
    border-radius: 10px;
    padding: 8px 16px;
    color: #2B4A63;
    font-weight: 500;
}
QPushButton:hover  { background-color: #EAF4FC; border-color: #1296DB; color: #1268A8; }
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
    border-radius: 14px;
    gridline-color: #EDF3F8;
    selection-background-color: rgba(18, 150, 219, 0.12);
    selection-color: #1C2E3F;
    alternate-background-color: #F7FAFD;
}
QTableView::item { padding: 9px 10px; }
QHeaderView::section {
    background-color: #F4F8FC;
    color: #6B7D90;
    border: none;
    border-bottom: 1px solid #E6EFF6;
    padding: 10px;
    font-weight: 600;
}

/* 下拉框 */
QComboBox {
    background-color: #FFFFFF;
    border: 1px solid #D6E6F2;
    border-radius: 10px;
    padding: 7px 12px;
    min-height: 20px;
}
QComboBox:hover { border-color: #1296DB; }
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #D6E6F2;
    border-radius: 10px;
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
QProgressBar::chunk {
    background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #21A4E4, stop:1 #1296DB);
    border-radius: 6px;
}

/* 页面大标题 */
QLabel#pageTitle {
    font-size: 22px;
    font-weight: 700;
    color: #16283A;
}

/* 左侧导航栏（深蓝品牌渐变整栏） */
QWidget#sidePanel {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #1557A8, stop:1 #1296DB);
}
QLabel#sideBrand {
    color: #FFFFFF;
    font-size: 19px;
    font-weight: 700;
    padding: 22px 18px 16px 18px;
    border-bottom: 1px solid rgba(255, 255, 255, 0.18);
}
QListWidget#sideBar {
    background-color: transparent;
    border: none;
    padding: 12px 10px;
    outline: none;
}
QListWidget#sideBar::item {
    color: #DCEBFA;
    padding: 12px 16px;
    border-radius: 10px;
    margin: 5px 4px;
    font-size: 14px;
    border: none;
}
QListWidget#sideBar::item:hover {
    background-color: rgba(255, 255, 255, 0.12);
    color: #FFFFFF;
}
QListWidget#sideBar::item:selected {
    background-color: #FFFFFF;
    color: #1268A8;
    font-weight: 600;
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
