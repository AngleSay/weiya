#include "apptheme.h"
#include "theme.h"

#include <QApplication>
#include <QFont>
#include <QStringList>
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>

namespace dc {

QPixmap tintedSvgIcon(const QString& resPath, const QColor& color, const QSize& size)
{
    QFile f(resPath);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QByteArray svg = f.readAll();
    f.close();
    svg.replace("#FFFFFF", color.name().toLatin1());
    QSvgRenderer renderer(svg);
    if (!renderer.isValid()) return {};
    QPixmap pm(size);
    pm.fill(Qt::transparent);
    QPainter painter(&pm);
    renderer.render(&painter);
    painter.end();
    return pm;
}

QString buildStyleSheet(const ThemeConfig& cfg)
{
    const QString primary = cfg.primary();
    const QString dark    = cfg.dark();

    // 基底纯色与背景图统一由底层 BackgroundWidget 自绘；全局控件不填不透明底色，
    // 保证页面间隙能透出背景图，卡片/侧栏/表格等容器在下方规则中各自给色。

    return QString::fromUtf8(R"(
/* ============ 全局基底 ============ */
QWidget {
    color: #1C2E3F;
    font-family: "Microsoft YaHei", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}
QLabel { background: transparent; }
QWidget#bodyRoot, QStackedWidget#stackRoot, QWidget#pageRoot, QScrollArea#pageScroll { background: transparent; border: none; }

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
    alignment: center;
    padding: 18px 20px 2px 20px;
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
    min-height: 40px;
    max-height: 40px;
}
QLabel#titleBrand {
    color: #16283A;
    font-size: 15px;
    font-weight: 700;
}
QPushButton#titleBtn, QPushButton#titleClose {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    color: rgba(255, 255, 255, 0.88);
    font-size: 14px;
    font-weight: 500;
    padding: 0;
    outline: none;
}
QPushButton#titleBtn:hover { background-color: rgba(255, 255, 255, 0.16); color: #FFFFFF; }
QPushButton#titleBtn:pressed { background-color: rgba(255, 255, 255, 0.26); }
QPushButton#titleClose:hover { background-color: #E8404A; color: #FFFFFF; }
QPushButton#titleClose:pressed { background-color: #C9333D; }
QPushButton#titleBtn:focus, QPushButton#titleClose:focus { outline: none; border: none; }

/* 内置菜单栏不使用：透明无边框 */
QMenuBar { background: transparent; border: none; }
QMenuBar::item { background: transparent; color: #1C2E3F; }

/* ============ 设置页标签栏：胶囊式页签（左对齐、悬浮浅底、选中白底主题色字） ============ */
QTabWidget#settingsTabs { background: transparent; border: none; }
QTabWidget#settingsTabs::pane {
    background: transparent;
    border: none;
    top: -1px;
}
QTabWidget#settingsTabs QTabBar::tab {
    background: transparent;
    color: #6B7D90;
    padding: 9px 22px;
    margin: 6px 3px;
    border: none;
    border-radius: 10px;
    font-size: 13px;
}
QTabWidget#settingsTabs QTabBar::tab:hover {
    background-color: #EAF4FC;
    color: #1C2E3F;
}
QTabWidget#settingsTabs QTabBar::tab:selected {
    background-color: #FFFFFF;
    color: %1;
    font-weight: 600;
}
QTabBar::scroller { width: 0; }

/* 分段控制器（背景模式切换） */
QFrame#segmented {
    background-color: #EEF3F9;
    border-radius: 10px;
    padding: 3px;
}
QFrame#segmented QPushButton {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 6px 22px;
    color: #6B7D90;
    font-weight: 500;
}
QFrame#segmented QPushButton:checked {
    background-color: #FFFFFF;
    color: #1C2E3F;
    font-weight: 600;
}
QFrame#segmented QPushButton:checked:hover { background-color: #FFFFFF; }

/* ============ 设置页标签栏 ============ */
QTabWidget#settingsTabs::pane { border: none; background: transparent; }
QTabWidget#settingsTabs QTabBar::tab {
    background: rgba(255, 255, 255, 0.55);
    color: #2B4A63;
    padding: 8px 18px;
    border: none;
    border-radius: 10px;
    margin-right: 6px;
    font-weight: 500;
}
QTabWidget#settingsTabs QTabBar::tab:hover { background: rgba(255, 255, 255, 0.82); }
QTabWidget#settingsTabs QTabBar::tab:selected {
    background: #FFFFFF;
    color: %1;
    font-weight: 600;
}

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
)").arg(primary, dark);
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
