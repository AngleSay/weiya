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
/* ============ 全局基底（暗色青蓝主题） ============ */
QWidget {
    color: #EDF2F7;
    font-family: "Microsoft YaHei", "PingFang SC", "Segoe UI", sans-serif;
    font-size: 13px;
}
QLabel { background: transparent; }
QWidget#bodyRoot, QStackedWidget#stackRoot, QWidget#pageRoot, QScrollArea#pageScroll { background: transparent; border: none; }

/* ============ 卡片：深板岩面 + 细亮边（阴影由 GraphicsEffect 挂载） ============ */
QFrame#card {
    background-color: #1B2530;
    border-radius: 16px;
    border: 1px solid rgba(255, 255, 255, 0.09);
}

QLabel#cardTitle {
    font-size: 15px;
    font-weight: 600;
    color: #EDF2F7;
}
QLabel#secondary { color: #A9BAC9; }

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
    background-color: #3A4A59;
    border-color: #3A4A59;
    color: rgba(255, 255, 255, 0.7);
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
    background-color: #3A4A59;
    color: rgba(255, 255, 255, 0.7);
}

/* 次按钮：深板岩面，悬浮浮起 */
QPushButton {
    background-color: #242F3B;
    border: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 10px;
    padding: 8px 16px;
    color: #DCE6EE;
    font-weight: 500;
}
QPushButton:hover  { background-color: #2D3A47; border-color: %1; color: #FFFFFF; }
QPushButton:pressed { background-color: #222D39; }
QPushButton:disabled {
    color: #7E90A2;
    background-color: #1D2731;
    border-color: rgba(255, 255, 255, 0.08);
}

/* ============ 输入框 / 下拉：深板面内凹，聚焦主色边 ============ */
QLineEdit, QComboBox {
    background-color: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #18222D, stop:1 #151E27);
    border: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 10px;
    padding: 8px 12px;
    min-height: 22px;
    color: #EDF2F7;
    selection-background-color: rgba(43, 139, 132, 0.28);
}
QLineEdit:focus, QComboBox:focus { border-color: %1; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background-color: #1E2833;
    border: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 10px;
    padding: 4px;
    color: #EDF2F7;
    selection-background-color: rgba(43, 139, 132, 0.28);
}

/* 复选框 */
QCheckBox { spacing: 8px; background: transparent; }
QCheckBox::indicator {
    width: 18px;
    height: 18px;
    border-radius: 5px;
    border: 1px solid rgba(255, 255, 255, 0.22);
    background-color: #18222D;
}
QCheckBox::indicator:hover { border-color: %1; }
QCheckBox::indicator:checked {
    background-color: %1;
    border-color: %1;
    image: url(:/icons/check.svg);
}
QCheckBox::indicator:disabled {
    background-color: #1D2731;
    border-color: rgba(255, 255, 255, 0.08);
}

/* 表格内由委托绘制的勾选框：保证指示器有明确底色与可点热区，
   避免全局面板底色透出来导致勾选状态看不清 / 点击反馈不明显。 */
QTableView, QTreeView, QListView,
QTableWidget, QTreeWidget, QListWidget {
    show-decoration-selected: 1;
}

/* ============ 表格 ============ */
QTableView {
    background-color: #1A232E;
    border: none;
    border-radius: 14px;
    gridline-color: rgba(255, 255, 255, 0.06);
    selection-background-color: rgba(43, 139, 132, 0.26);
    selection-color: #FFFFFF;
    alternate-background-color: #202B37;
    color: #EDF2F7;
}
QTableView::item { padding: 8px 12px; }
QHeaderView::section {
    background-color: #222D39;
    color: #C3D1DD;
    border: none;
    border-bottom: 1px solid rgba(255, 255, 255, 0.08);
    padding: 9px 12px;
    font-weight: 600;
}

/* ============ 树 / 列表 / 文本编辑器（暗色基底） ============ */
QTreeView, QTreeWidget, QListView, QListWidget, QTextEdit, QPlainTextEdit, QTextBrowser {
    background-color: #1A232E;
    border: none;
    border-radius: 12px;
    color: #EDF2F7;
    selection-background-color: rgba(43, 139, 132, 0.26);
    selection-color: #FFFFFF;
}
QTreeView::item, QTreeWidget::item, QListView::item, QListWidget::item {
    padding: 6px 8px;
    border-radius: 8px;
    outline: none;
}
QTreeView::item:selected, QTreeWidget::item:selected,
QListView::item:selected, QListWidget::item:selected {
    background: rgba(43, 139, 132, 0.26);
    color: #FFFFFF;
}
QSpinBox, QDoubleSpinBox {
    background-color: #18222D;
    border: 1px solid rgba(255, 255, 255, 0.12);
    border-radius: 10px;
    padding: 6px 10px;
    color: #EDF2F7;
}

/* ============ 进度条 ============ */
QProgressBar {
    background-color: #26313D;
    border: none;
    border-radius: 8px;
    height: 10px;
    text-align: center;
    color: #EDF2F7;
}
QProgressBar::chunk {
    background-color: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 %1, stop:1 %1);
    border-radius: 8px;
}

/* ============ 滚动条：细轨道 + 主题色滑块 ============ */
QScrollBar:horizontal { height: 10px; background: transparent; margin: 0; }
QScrollBar:vertical   { width: 10px;  background: transparent; margin: 0; }
QScrollBar::handle:horizontal {
    background: #3A4A59; border-radius: 5px; min-width: 32px;
}
QScrollBar::handle:vertical {
    background: #3A4A59; border-radius: 5px; min-height: 32px;
}
QScrollBar::handle:horizontal:hover, QScrollBar::handle:vertical:hover { background: %1; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: transparent; }

/* ============ 页面标题 ============ */
QLabel#pageTitle {
    font-size: 22px;
    font-weight: 700;
    color: #EAEFF5;
}

/* ============ 左侧导航栏（透明，透出底层背景色 / 背景图） ============ */
QWidget#sidePanel {
    background-color: transparent;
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
    color: #EDF2F7;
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
QMenuBar::item { background: transparent; color: #EDF2F7; }

/* ============ 设置页标签栏：胶囊式页签（左对齐、悬浮浅底、选中白底主题色字） ============ */
QTabWidget#settingsTabs { background: transparent; border: none; }
QTabWidget#settingsTabs::pane {
    background: transparent;
    border: none;
    top: -1px;
}
QTabWidget#settingsTabs QTabBar::tab {
    background: transparent;
    color: #A9BAC9;
    padding: 9px 22px;
    margin: 6px 3px;
    border: none;
    border-radius: 10px;
    font-size: 13px;
}
QTabWidget#settingsTabs QTabBar::tab:hover {
    background-color: #242F3B;
    color: #EDF2F7;
}
QTabWidget#settingsTabs QTabBar::tab:selected {
    background-color: #2D3A47;
    color: %1;
    font-weight: 600;
}
QTabBar::scroller { width: 0; }

/* 分段控制器（背景模式切换） */
QFrame#segmented {
    background-color: #1B2530;
    border-radius: 10px;
    padding: 3px;
}
QFrame#segmented QPushButton {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 6px 22px;
    color: #A9BAC9;
    font-weight: 500;
}
QFrame#segmented QPushButton:checked {
    background-color: #2D3A47;
    color: #EDF2F7;
    font-weight: 600;
}
QFrame#segmented QPushButton:checked:hover { background-color: #2D3A47; }

/* ============ 空态引导与状态栏 ============ */
QWidget#emptyState { background: transparent; }
QLabel#emptyTitle {
    font-size: 15px;
    font-weight: 600;
    color: #EDF2F7;
}
QFrame#statusCard {
    background-color: #1B2530;
    border: 1px solid rgba(255, 255, 255, 0.09);
    border-radius: 12px;
}

/* ============ 消息框（确认 / 提示 / 警告，跟随暗色主题） ============ */
QMessageBox {
    background-color: #1B2530;
}
QMessageBox QLabel {
    background-color: transparent;
    color: #EDF2F7;
    font-size: 13px;
}
QMessageBox QDialogButtonBox {
    background-color: transparent;
}
QMessageBox QPushButton {
    min-width: 76px;
    padding: 7px 18px;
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

namespace {
} // namespace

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
