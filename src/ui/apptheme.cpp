#include "apptheme.h"
#include "theme.h"

#include <QApplication>
#include <QFont>
#include <QStringList>
#include <QDir>

namespace dc {

namespace {

// 转义 QSS url 中的路径分隔符与空格
QString qssUrl(const QString& path)
{
    QString p = QDir::toNativeSeparators(path);
    p.replace('\\', '/');
    return QString("url(%1)").arg(p);
}

} // namespace

QString buildStyleSheet(const ThemeConfig& cfg)
{
    const QString primary = cfg.primary();
    const QString dark    = cfg.dark();
    const QString bg      = cfg.bgColor;

    QString backgroundRule;
    if (cfg.bgMode == "image" && !cfg.bgImage.isEmpty()) {
        backgroundRule = QString(
            "background-color: %1;\n"
            "background-image: %2;\n"
            "background-repeat: no-repeat;\n"
            "background-position: center;\n"
            "background-attachment: scroll;")
            .arg(bg, qssUrl(cfg.bgImage));
    } else {
        backgroundRule = QString("background-color: %1;").arg(bg);
    }

    return QString::fromUtf8(R"(
QWidget {
    %background%
    color: #1C2E3F;
    font-family: "Microsoft YaHei", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}

QFrame#card {
    background-color: #FFFFFF;
    border-radius: 14px;
    border: 1px solid #E6EFF6;
}

/* 内置菜单栏不使用：透明无边框，避免出现原生灰横条与主背景割裂 */
QMenuBar {
    background: transparent;
    border: none;
}
QMenuBar::item {
    background: transparent;
    color: #1C2E3F;
}

QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1C2E3F;
}
QLabel#secondary { color: #6B7D90; }

/* 主按钮：主题色渐变实心 */
QPushButton#primary {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %1);
    border: none;
    border-radius: 10px;
    padding: 9px 22px;
    color: #FFFFFF;
    font-weight: 600;
    font-size: 13px;
}
QPushButton#primary:hover  { background-color: %1; }
QPushButton#primary:pressed { background-color: %2; }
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

/* 次按钮：白底浅边 */
QPushButton {
    background-color: #FFFFFF;
    border: 1px solid #D6E6F2;
    border-radius: 10px;
    padding: 8px 16px;
    color: #2B4A63;
    font-weight: 500;
}
QPushButton:hover  { background-color: #EAF4FC; border-color: %1; color: %1; }
QPushButton:pressed { background-color: #DCEEF9; }
QPushButton:disabled {
    color: #A9BCCB;
    background-color: #F2F7FB;
    border-color: #E1ECF3;
}

/* 复选框 */
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border-radius: 5px;
    border: 1px solid #C2D4E4;
    background-color: #FFFFFF;
}
QCheckBox::indicator:hover { border-color: %1; }
QCheckBox::indicator:checked {
    background-color: %1;
    border-color: %1;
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
QComboBox:hover { border-color: %1; }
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
    border-radius: 8px;
    height: 10px;
    text-align: center;
}
QProgressBar::chunk {
    background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %1, stop:1 %1);
    border-radius: 8px;
}

/* 滚动条：细轨道 + 主题色滑块，隐藏两端箭头 */
QScrollBar:horizontal { height: 10px; background: transparent; margin: 0; }
QScrollBar:vertical   { width: 10px;  background: transparent; margin: 0; }
QScrollBar::handle:horizontal {
    background: #C4D8E8; border-radius: 5px; min-width: 32px;
}
QScrollBar::handle:vertical {
    background: #C4D8E8; border-radius: 5px; min-height: 32px;
}
QScrollBar::handle:horizontal:hover, QScrollBar::handle:vertical:hover { background: %1; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* 页面大标题 */
QLabel#pageTitle {
    font-size: 22px;
    font-weight: 700;
    color: #16283A;
}

/* 左侧导航栏（主题色渐变整栏） */
QWidget#sidePanel {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %2, stop:1 %1);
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
    color: %1;
    font-weight: 600;
}
)").arg(primary, dark)
        .replace("%background%", backgroundRule);
}

void applyTheme(QApplication& app, const ThemeConfig& cfg)
{
    QFont font;
    font.setFamily("Microsoft YaHei");
    font.setPointSize(13);
    app.setFont(font);
    app.setStyleSheet(buildStyleSheet(cfg));
}

} // namespace dc
