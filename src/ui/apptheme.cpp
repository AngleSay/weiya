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
/* ============ 全局基底 ============ */
QWidget {
    %background%
    color: #1C2E3F;
    font-family: "Microsoft YaHei", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}
QLabel { background: transparent; }

/* ============ 卡片：白底 + 柔和投影（阴影由 GraphicsEffect 挂载） ============ */
QFrame#card {
    background-color: #FFFFFF;
    border-radius: 16px;
    border: 1px solid #E2ECF4;
}

QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1C2E3F;
}
QLabel#secondary { color: #6B7D90; }

/* ============ 主按钮：竖向渐变 + 顶部高光 + 按压下沉 ============ */
QPushButton#primary {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %2);
    border: 1px solid rgba(255, 255, 255, 0.28);
    border-radius: 12px;
    padding: 10px 22px;
    color: #FFFFFF;
    font-weight: 600;
    font-size: 13px;
}
QPushButton#primary:hover  {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %1);
    border: 1px solid rgba(255, 255, 255, 0.45);
}
QPushButton#primary:pressed { background-color: %2; }
QPushButton#primary:disabled {
    background-color: #C9DCEA;
    border-color: #C9DCEA;
    color: #FFFFFF;
}

/* 危险操作按钮：红色渐变实心 */
QPushButton#danger {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #F2555A, stop:1 #E5484D);
    border: 1px solid rgba(255, 255, 255, 0.25);
    border-radius: 12px;
    padding: 9px 18px;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#danger:hover  { background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #FF6B70, stop:1 #E5484D); }
QPushButton#danger:pressed { background-color: #B52F34; }
QPushButton#danger:disabled {
    background-color: #F2B6B8;
    color: #FFFFFF;
}

/* 次按钮：白底浅边，悬浮浮起 */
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

/* ============ 输入框 / 下拉：白底内凹，聚焦主色边 ============ */
QLineEdit, QComboBox {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #FFFFFF, stop:1 #F7FAFD);
    border: 1px solid #D6E6F2;
    border-radius: 10px;
    padding: 8px 12px;
    min-height: 22px;
    selection-background-color: rgba(18, 150, 219, 0.18);
}
QLineEdit:focus, QComboBox:focus { border-color: %1; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background-color: #FFFFFF;
    border: 1px solid #D6E6F2;
    border-radius: 10px;
    padding: 4px;
    selection-background-color: rgba(18, 150, 219, 0.12);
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

/* ============ 表格 ============ */
QTableView {
    background-color: #FFFFFF;
    border: none;
    border-radius: 14px;
    gridline-color: #EDF3F8;
    selection-background-color: rgba(18, 150, 219, 0.12);
    selection-color: #1C2E3F;
    alternate-background-color: #F7FAFD;
}
QTableView::item { padding: 8px 12px; }
QHeaderView::section {
    background-color: #F4F8FC;
    color: #6B7D90;
    border: none;
    border-bottom: 1px solid #E6EFF6;
    padding: 9px 12px;
    font-weight: 600;
}

/* ============ 进度条 ============ */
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

/* ============ 滚动条：细轨道 + 主题色滑块 ============ */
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

/* ============ 页面标题 ============ */
QLabel#pageTitle {
    font-size: 22px;
    font-weight: 700;
    color: #16283A;
}

/* ============ 左侧导航栏（主题色渐变整栏） ============ */
QWidget#sidePanel {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %2, stop:1 %1);
}
QLabel#sideBrand {
    color: #FFFFFF;
    font-size: 20px;
    font-weight: 700;
    padding: 24px 20px 2px 20px;
}
QLabel#sideCaption {
    color: rgba(255, 255, 255, 0.68);
    font-size: 11px;
    padding: 0 20px 14px 20px;
    border-bottom: 1px solid rgba(255, 255, 255, 0.16);
}
QLabel#sideFooter {
    color: rgba(255, 255, 255, 0.55);
    font-size: 11px;
    padding: 10px 20px;
    border-top: 1px solid rgba(255, 255, 255, 0.14);
}
QListWidget#sideBar {
    background-color: transparent;
    border: none;
    padding: 10px 8px;
    outline: none;
}
QListWidget#sideBar::item {
    color: rgba(255, 255, 255, 0.82);
    padding: 10px 14px;
    border-radius: 10px;
    margin: 3px 6px;
    font-size: 13px;
    border: none;
}
QListWidget#sideBar::item:hover {
    background-color: rgba(255, 255, 255, 0.10);
    color: #FFFFFF;
}
QListWidget#sideBar::item:selected {
    background-color: rgba(255, 255, 255, 0.18);
    color: #FFFFFF;
    font-weight: 600;
}

/* ============ 无边框标题栏（品牌移至侧栏，仅保留窗口控制） ============ */
QFrame#titleBar {
    background-color: transparent;
    border: none;
    border-bottom: 1px solid #E2ECF4;
    min-height: 40px;
    max-height: 40px;
}
QLabel#titleBrand {
    color: #16283A;
    font-size: 15px;
    font-weight: 700;
}
QPushButton#titleBtn {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    color: #4A6176;
    font-size: 13px;
    padding: 0;
}
QPushButton#titleBtn:hover { background-color: #E7EFF7; color: #1C2E3F; }
QPushButton#titleClose:hover { background-color: #F2555A; color: #FFFFFF; }

/* 内置菜单栏不使用：透明无边框 */
QMenuBar { background: transparent; border: none; }
QMenuBar::item { background: transparent; color: #1C2E3F; }

/* ============ 空态引导与状态栏 ============ */
QWidget#emptyState { background: transparent; }
QLabel#emptyTitle {
    font-size: 15px;
    font-weight: 600;
    color: #1C2E3F;
}
QFrame#statusCard {
    background-color: #FFFFFF;
    border: 1px solid #E2ECF4;
    border-radius: 12px;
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
