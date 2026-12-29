#include "apptheme.h"
#include "theme.h"

#include <QApplication>
#include <QFont>
#include <QHash>
#include <QPushButton>
#include <QStringList>
#include <QFile>
#include <QPainter>
#include <QSvgRenderer>
#include <QColor>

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

namespace {

// 把 #RRGGBB 解析成 "r,g,b"，供 QSS 的 rgba() 复用主题色做半透明选区 / 悬浮底。
QString rgbTriplet(const QString& hex)
{
    const QColor c(hex);
    if (!c.isValid()) return QStringLiteral("255,255,255");
    return QStringLiteral("%1,%2,%3").arg(c.red()).arg(c.green()).arg(c.blue());
}

} // namespace

QString buildStyleSheet(const ThemeConfig& cfg)
{
    const QString primary   = cfg.primary();
    const QString dark      = cfg.dark();
    const QString primRGB   = rgbTriplet(primary);
    const bool light        = cfg.isLight();

    // 明暗两套设计令牌（Fluent / Win11 风）。
    // %4 card  %5 cardHover  %6 panel  %7 text  %8 subText  %9 weakText
    // %10 border  %11 borderStrong  %12 btnBg  %13 btnHover  %14 btnText
    // %15 tableBg  %16 alternate  %17 headerBg  %18 headerText  %19 menuBg
    // %20 scrollBar  %21 segChecked  %22 sideText  %23 titleBtnText  %24 dialogBg
    // %25 btnDisabledBg  %26 inputText  %27 selectionText
    QString card, cardHover, panel, text, subText, weakText, border, borderStrong,
        btnBg, btnHover, btnText, tableBg, alternate, headerBg, headerText, menuBg,
        scrollBar, segChecked, sideText, titleBtnText, dialogBg, btnDisabledBg,
        inputText, selectionText;

    if (light) {
        card         = "#FFFFFF";
        cardHover    = "#F0F3F7";
        panel        = "#EDF1F5";
        text         = "#1B242E";
        subText      = "#5A6B7B";
        weakText     = "#72869A";
        border       = "rgba(15,35,55,0.10)";
        borderStrong = "rgba(15,35,55,0.18)";
        btnBg        = "#EDF1F5";
        btnHover     = "#E2E8EE";
        btnText      = "#2A3742";
        tableBg      = "#FFFFFF";
        alternate    = "#F6F8FA";
        headerBg     = "#EDF1F5";
        headerText   = "#3A4A58";
        menuBg       = "#FFFFFF";
        scrollBar    = "#C3CFD9";
        segChecked   = "#DDE6EE";
        sideText     = "rgba(20,40,55,0.80)";
        titleBtnText = "rgba(20,40,55,0.85)";
        dialogBg     = "#FFFFFF";
        btnDisabledBg = "#E7ECF0";
        inputText    = "#1B242E";
        selectionText = "#1B242E";
    } else {
        card         = "#2E3946";
        cardHover    = "#384452";
        panel        = "#222C37";
        text         = "#F2F6FA";
        subText      = "#AEC0CE";
        weakText     = "#96A8B9";
        border       = "rgba(255,255,255,0.10)";
        borderStrong = "rgba(255,255,255,0.18)";
        btnBg        = "#313C48";
        btnHover     = "#3B4754";
        btnText      = "#DCE6EE";
        tableBg      = "#27313D";
        alternate    = "#2A3440";
        headerBg     = "#303B47";
        headerText   = "#CBD7E1";
        menuBg       = "#303B47";
        scrollBar    = "#41505F";
        segChecked   = "#384452";
        sideText     = "rgba(255,255,255,0.78)";
        titleBtnText = "rgba(255,255,255,0.88)";
        dialogBg     = "#2E3946";
        btnDisabledBg = "#1F2730";
        inputText    = "#F2F6FA";
        selectionText = "#FFFFFF";
    }

    return QString::fromUtf8(R"(
/* ============ 全局基底 ============ */
QWidget {
    color: %7;
    font-family: "Microsoft YaHei UI", "Microsoft YaHei", "Segoe UI Variable", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}
QLabel { background: transparent; }
QWidget#bodyRoot, QStackedWidget#stackRoot, QWidget#pageRoot, QScrollArea#pageScroll { background: transparent; border: none; }

/* ============ 卡片 ============ */
QFrame#card {
    background-color: %4;
    border-radius: 14px;
    border: 1px solid %10;
}

QFrame#featureCard {
    background-color: %4;
    border: 1px solid %10;
    border-radius: 14px;
}
QFrame#featureCard:hover {
    background-color: %5;
    border-color: %11;
}
QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: %7;
}
QLabel#secondary { color: %8; }
QLabel#heroTitle { font-size: 19px; font-weight: 700; color: %7; }
QLabel#heroSummary { font-size: 13px; font-weight: 600; color: %8; }
QLabel#heroMeta { font-size: 12px; font-weight: 500; color: %9; }

/* ============ 三笔账概览卡 ============ */
QFrame#statCard {
    background-color: %6;
    border: 1px solid %10;
    border-radius: 12px;
}
QLabel#statTitle { font-size: 12px; font-weight: 600; }
QLabel#statCount { font-size: 17px; font-weight: 700; color: %7; }
QLabel#statSize { font-size: 11px; color: %9; }

/* ============ 次按钮 ============ */
QPushButton {
    background-color: %12;
    border: 1px solid %10;
    border-radius: 8px;
    padding: 8px 16px;
    color: %14;
    font-weight: 500;
}
QPushButton:hover  { background-color: %13; border-color: %11; color: %7; }
QPushButton:pressed { background-color: %12; }
QPushButton:disabled {
    color: %9;
    background-color: %25;
    border-color: %10;
}

/* ============ 主按钮 ============ */
QPushButton#primary {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %2);
    border: 1px solid rgba(255, 255, 255, 0.22);
    border-radius: 8px;
    padding: 9px 22px;
    color: #FFFFFF;
    font-weight: 600;
    font-size: 13px;
}
QPushButton#primary:hover  {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 %1, stop:1 %1);
    border: 1px solid rgba(255, 255, 255, 0.38);
}
QPushButton#primary:pressed { background-color: %2; }
QPushButton#primary:disabled {
    background-color: %25;
    border-color: %10;
    color: %9;
}

/* 危险操作按钮 */
QPushButton#danger {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #F2555A, stop:1 #E5484D);
    border: 1px solid rgba(255, 255, 255, 0.22);
    border-radius: 8px;
    padding: 9px 18px;
    color: #FFFFFF;
    font-weight: 600;
}
QPushButton#danger:hover  { background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #FF6B70, stop:1 #E5484D); }
QPushButton#danger:pressed { background-color: #B52F34; }
QPushButton#danger:disabled {
    background-color: %25;
    border-color: %10;
    color: %9;
}

/* 操作结果浮条 toast */
QLabel#toast {
    background-color: rgba(20, 30, 40, 0.94);
    border: 1px solid %10;
    border-radius: 10px;
    color: #F2F6FA;
    font-size: 13px;
    font-weight: 500;
}
QLabel#toast[ok="false"] {
    background-color: rgba(80, 28, 30, 0.94);
    border-color: rgba(229, 72, 77, 0.5);
    color: #FFD9DB;
}

/* ============ 输入框 / 下拉 ============ */
QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox {
    background-color: %6;
    border: 1px solid %10;
    border-radius: 8px;
    padding: 8px 12px;
    min-height: 22px;
    color: %26;
    selection-background-color: rgba(%3, 0.28);
}
QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border-color: %1; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background-color: %17;
    border: 1px solid %10;
    border-radius: 8px;
    padding: 4px;
    color: %26;
    selection-background-color: rgba(%3, 0.28);
}
QComboBox QAbstractItemView::item { padding: 6px 10px; border-radius: 6px; }

/* 复选框 */
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border-radius: 5px;
    border: 1px solid %11;
    background-color: %6;
}
QCheckBox::indicator:hover { border-color: %1; }
QCheckBox::indicator:checked {
    background-color: %1;
    border-color: %1;
    image: url(:/icons/check.svg);
}
QCheckBox::indicator:disabled {
    background-color: %25;
    border-color: %10;
}

QTableView, QTreeView, QListView,
QTableWidget, QTreeWidget, QListWidget {
    show-decoration-selected: 1;
}

/* ============ 表格 ============ */
QTableView {
    background-color: %15;
    border: none;
    border-radius: 12px;
    gridline-color: %10;
    selection-background-color: rgba(%3, 0.22);
    selection-color: %27;
    alternate-background-color: %16;
    color: %26;
}
QTableView::item { padding: 9px 12px; }
QHeaderView::section {
    background-color: %17;
    color: %18;
    border: none;
    border-bottom: 1px solid %10;
    padding: 9px 12px;
    font-weight: 600;
}

/* ============ 树 / 列表 / 文本编辑器 ============ */
QTreeView, QTreeWidget, QListView, QListWidget, QTextEdit, QPlainTextEdit, QTextBrowser {
    background-color: %15;
    border: none;
    border-radius: 12px;
    color: %26;
    selection-background-color: rgba(%3, 0.22);
    selection-color: %27;
}
QTreeView::item, QTreeWidget::item, QListView::item, QListWidget::item {
    padding: 7px 10px;
    border-radius: 6px;
    outline: none;
}
QTreeView::item:selected, QTreeWidget::item:selected,
QListView::item:selected, QListWidget::item:selected {
    background: rgba(%3, 0.22);
    color: %27;
}

/* ============ 进度条 ============ */
QProgressBar {
    background-color: %6;
    border: none;
    border-radius: 8px;
    height: 10px;
    text-align: center;
    color: %7;
}
QProgressBar::chunk {
    background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %1, stop:1 %1);
    border-radius: 8px;
}

/* ============ 滚动条 ============ */
QScrollBar:horizontal { height: 8px; background: transparent; margin: 0; }
QScrollBar:vertical   { width: 8px;  background: transparent; margin: 0; }
QScrollBar::handle:horizontal {
    background: %20; border-radius: 4px; min-width: 32px;
}
QScrollBar::handle:vertical {
    background: %20; border-radius: 4px; min-height: 32px;
}
QScrollBar::handle:horizontal:hover, QScrollBar::handle:vertical:hover { background: %1; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* ============ 页面标题 ============ */
QLabel#pageTitle {
    font-size: 22px;
    font-weight: 700;
    color: %7;
}

/* ============ 左侧导航栏 ============ */
QWidget#sidePanel { background-color: transparent; }
QLabel#sideBrand {
    color: %27;
    font-size: 20px;
    font-weight: 700;
    alignment: center;
    padding: 18px 20px 2px 20px;
}
QWidget#sideSpacer { background: transparent; }
QLabel#sideFooter {
    color: %22;
    font-size: 11px;
    padding: 10px 20px;
    border-top: 1px solid %10;
}
QListWidget#sideBar {
    background-color: transparent;
    border: none;
    padding: 10px 8px;
    outline: none;
}
QListWidget#sideBar::item {
    color: %22;
    padding: 10px 14px;
    border-radius: 8px;
    margin: 2px 6px;
    font-size: 13px;
    border: none;
}
QListWidget#sideBar::item:hover {
    background-color: %10;
    color: %27;
}
QListWidget#sideBar::item:selected {
    background-color: rgba(%3, 0.20);
    color: %27;
    font-weight: 600;
}

/* ============ 无边框标题栏 ============ */
QFrame#titleBar {
    background-color: transparent;
    border: none;
    min-height: 40px;
    max-height: 40px;
}
QLabel#titleBrand {
    color: %7;
    font-size: 15px;
    font-weight: 700;
}
QPushButton#titleBtn, QPushButton#titleClose {
    background-color: transparent;
    border: none;
    border-radius: 8px;
    color: %23;
    font-size: 14px;
    font-weight: 500;
    padding: 0;
    outline: none;
}
QPushButton#titleBtn:hover { background-color: %10; color: %27; }
QPushButton#titleBtn:pressed { background-color: %11; }
QPushButton#titleClose:hover { background-color: #E8404A; color: #FFFFFF; }
QPushButton#titleClose:pressed { background-color: #C9333D; }
QPushButton#titleBtn:focus, QPushButton#titleClose:focus { outline: none; border: none; }

QMenuBar { background: transparent; border: none; }
QMenuBar::item { background: transparent; color: %7; }

/* ============ 菜单 / 气泡提示 ============ */
QMenu {
    background-color: %19;
    border: 1px solid %10;
    border-radius: 10px;
    padding: 6px;
}
QMenu::item {
    padding: 8px 16px;
    border-radius: 6px;
    color: %26;
}
QMenu::item:selected { background-color: rgba(%3, 0.24); color: %27; }
QMenu::separator { height: 1px; background: %10; margin: 6px 8px; }
QToolTip {
    background-color: %19;
    color: %26;
    border: 1px solid %10;
    border-radius: 6px;
    padding: 6px 10px;
}

/* ============ 设置页标签栏 ============ */
QTabWidget#settingsTabs { background: transparent; border: none; }
QTabWidget#settingsTabs::pane {
    background: transparent;
    border: none;
    top: -1px;
}
QTabWidget#settingsTabs QTabBar::tab {
    background: transparent;
    color: %8;
    padding: 9px 22px;
    margin: 6px 3px;
    border: none;
    border-radius: 8px;
    font-size: 13px;
}
QTabWidget#settingsTabs QTabBar::tab:hover {
    background-color: %12;
    color: %7;
}
QTabWidget#settingsTabs QTabBar::tab:selected {
    background-color: rgba(%3, 0.18);
    color: %27;
    font-weight: 600;
}
QTabBar::scroller { width: 0; }

/* 分段控制器 */
QFrame#segmented {
    background-color: %6;
    border-radius: 8px;
    padding: 3px;
}
QFrame#segmented QPushButton {
    background: transparent;
    border: none;
    border-radius: 6px;
    padding: 6px 22px;
    color: %8;
    font-weight: 500;
}
QFrame#segmented QPushButton:checked {
    background-color: %21;
    color: %7;
    font-weight: 600;
}
QFrame#segmented QPushButton:checked:hover { background-color: %21; }

/* ============ 空态引导与状态栏 ============ */
QWidget#emptyState { background: transparent; }
QLabel#emptyTitle {
    font-size: 15px;
    font-weight: 600;
    color: %7;
}
QFrame#statusCard {
    background-color: %4;
    border: 1px solid %10;
    border-radius: 12px;
}

/* ============ 消息框 ============ */
QMessageBox, QDialog {
    background-color: %24;
}
QMessageBox QLabel, QDialog QLabel {
    background-color: transparent;
    color: %7;
    font-size: 13px;
}
QMessageBox QDialogButtonBox, QDialog QDialogButtonBox {
    background-color: transparent;
}
QMessageBox QPushButton, QDialog QPushButton {
    min-width: 76px;
    padding: 7px 18px;
}

/* 分割条 */
QSplitter::handle { background: transparent; }
QSplitter::handle:horizontal { width: 6px; }
QSplitter::handle:vertical   { height: 6px; }
)")
        .arg(primary, dark, primRGB, card, cardHover, panel, text, subText, weakText,
             border, borderStrong, btnBg, btnHover, btnText, tableBg, alternate,
             headerBg, headerText, menuBg, scrollBar, segChecked, sideText,
             titleBtnText, dialogBg, btnDisabledBg, inputText, selectionText);
}

void applyTheme(QApplication& app, const ThemeConfig& cfg)
{
    QFont font;
    font.setFamily("Microsoft YaHei UI");
    font.setPointSize(13);
    app.setFont(font);
    app.setStyleSheet(buildStyleSheet(cfg));
}

QMessageBox* makeMessageBox(const char* type, QWidget* parent,
                            const QString& title, const QString& text,
                            QMessageBox::StandardButtons buttons,
                            QMessageBox::StandardButton def)
{
    auto* box = new QMessageBox(parent);
    box->setAttribute(Qt::WA_DeleteOnClose, false);
    box->setWindowTitle(title);
    box->setText(text);

    QMessageBox::Icon icon = QMessageBox::Information;
    if (qstrcmp(type, "question") == 0) icon = QMessageBox::Question;
    else if (qstrcmp(type, "warning") == 0) icon = QMessageBox::Warning;
    else if (qstrcmp(type, "critical") == 0) icon = QMessageBox::Critical;
    box->setIcon(icon);

    box->setStandardButtons(buttons);
    box->setDefaultButton(def);

    // 覆盖标准按钮为中文，避免系统语言导致的 Yes / No / OK
    struct Label { QMessageBox::StandardButton btn; QString text; };
    const Label labels[] = {
        {QMessageBox::Ok, QStringLiteral("确定")},
        {QMessageBox::Yes, QStringLiteral("是")},
        {QMessageBox::No, QStringLiteral("否")},
        {QMessageBox::Cancel, QStringLiteral("取消")},
        {QMessageBox::Save, QStringLiteral("保存")},
        {QMessageBox::Discard, QStringLiteral("丢弃")},
    };
    for (const auto& l : labels) {
        if (buttons & l.btn) {
            if (auto* b = box->button(l.btn)) b->setText(l.text);
        }
    }
    return box;
}

} // namespace dc
