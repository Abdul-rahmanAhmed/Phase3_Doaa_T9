#include "Theme.h"

#include <QApplication>
#include <QStyleFactory>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
#include <QStyleHints>
#endif

namespace Theme {

QPalette palette() {
    const QColor window(0xf4, 0xf6, 0xfa);
    const QColor text(0x1f, 0x29, 0x33);
    const QColor muted(0x9a, 0xa5, 0xb1);
    QPalette p;
    for (const auto group : {QPalette::Active, QPalette::Inactive, QPalette::Disabled}) {
        p.setColor(group, QPalette::Window, window);
        p.setColor(group, QPalette::WindowText, text);
        p.setColor(group, QPalette::Base, Qt::white);
        p.setColor(group, QPalette::AlternateBase, QColor(0xf7, 0xf9, 0xfc));
        p.setColor(group, QPalette::Text, text);
        p.setColor(group, QPalette::Button, QColor(0xe6, 0xea, 0xf1));
        p.setColor(group, QPalette::ButtonText, QColor(0x12, 0x35, 0x5b));
        p.setColor(group, QPalette::BrightText, Qt::white);
        p.setColor(group, QPalette::ToolTipBase, Qt::white);
        p.setColor(group, QPalette::ToolTipText, text);
        p.setColor(group, QPalette::PlaceholderText, QColor(0x8a, 0x96, 0xa3));
        p.setColor(group, QPalette::Highlight, QColor(0x1d, 0x4f, 0x86));
        p.setColor(group, QPalette::HighlightedText, Qt::white);
        p.setColor(group, QPalette::Link, QColor(0x1d, 0x6f, 0xa5));
        p.setColor(group, QPalette::LinkVisited, QColor(0x12, 0x35, 0x5b));
        p.setColor(group, QPalette::Light, Qt::white);
        p.setColor(group, QPalette::Midlight, QColor(0xee, 0xf1, 0xf5));
        p.setColor(group, QPalette::Mid, QColor(0xb8, 0xc2, 0xcf));
        p.setColor(group, QPalette::Dark, QColor(0x8a, 0x96, 0xa3));
        p.setColor(group, QPalette::Shadow, QColor(0x4a, 0x55, 0x63));
    }
    for (const auto role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
        p.setColor(QPalette::Disabled, role, muted);
    p.setColor(QPalette::Disabled, QPalette::Highlight, QColor(0xb8, 0xc2, 0xcf));
    return p;
}

void apply(QApplication& application) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    // Also keeps native parts (title bars, file dialogs) light in Windows dark mode.
    application.styleHints()->setColorScheme(Qt::ColorScheme::Light);
#endif
    application.setStyle(QStyleFactory::create("Fusion"));
    application.setPalette(palette());
    application.setStyleSheet(styleSheet());
}

QString styleSheet() {
    return QStringLiteral(R"(
QWidget { font-size: 10pt; color: #1f2933; }
QMainWindow, QDialog { background: #f4f6fa; }
QTabWidget::pane { border: 1px solid #d5dbe5; border-radius: 6px; background: #ffffff; top: -1px; }
QTabBar::tab { background: #e6eaf1; border: 1px solid #d5dbe5; padding: 7px 14px; margin-right: 2px;
               border-top-left-radius: 6px; border-top-right-radius: 6px; color: #3e4c59; }
QTabBar::tab:selected { background: #ffffff; color: #12355b; font-weight: 600; }
QGroupBox { background: #ffffff; border: 1px solid #d5dbe5; border-radius: 8px; margin-top: 14px; padding: 10px; }
QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 0 4px; color: #12355b; font-weight: 600; }
QPushButton { background: #12355b; color: #ffffff; border: none; border-radius: 5px; padding: 6px 14px; }
QPushButton:hover { background: #1d4f86; }
QPushButton:disabled { background: #b8c2cf; color: #eef1f5; }
QPushButton[secondary="true"] { background: #e6eaf1; color: #12355b; border: 1px solid #c3ccd8; }
QPushButton[secondary="true"]:hover { background: #d9e0ea; }
QPushButton[danger="true"] { background: #b42318; }
QPushButton[danger="true"]:hover { background: #d03b2f; }
QLineEdit, QTextEdit, QPlainTextEdit {
    background: #ffffff; border: 1px solid #c3ccd8; border-radius: 4px; padding: 4px 6px; }
QLineEdit:focus, QTextEdit:focus, QPlainTextEdit:focus { border: 1px solid #1d4f86; }
QLineEdit:disabled, QTextEdit:disabled, QPlainTextEdit:disabled { background: #eef1f5; color: #9aa5b1; }
QLabel:disabled, QCheckBox:disabled, QRadioButton:disabled, QComboBox:disabled, QSpinBox:disabled,
QDoubleSpinBox:disabled, QDateTimeEdit:disabled { color: #9aa5b1; }
/* Drop-downs, date and number boxes keep the Fusion look (with the light
   palette): styling their border in a style sheet broke their arrow buttons. */
QComboBox, QDateTimeEdit, QSpinBox, QDoubleSpinBox { min-height: 22px; }
QTableWidget { background: #ffffff; alternate-background-color: #f7f9fc; gridline-color: #e3e8ef;
               selection-background-color: #cfe1f7; selection-color: #12355b; border: 1px solid #d5dbe5; }
QHeaderView::section { background: #eef2f7; color: #3e4c59; padding: 5px; border: none;
                       border-right: 1px solid #d5dbe5; border-bottom: 1px solid #d5dbe5; font-weight: 600; }
QScrollArea#pageScroll, QScrollArea#pageScroll > QWidget > QWidget { background: transparent; }
QLabel#pageTitle { font-size: 15pt; font-weight: 700; color: #12355b; }
QLabel#hint { color: #616e7c; }
QLabel#card, QFrame#card { background: #ffffff; border: 1px solid #d5dbe5; border-radius: 8px; padding: 10px; }
QFrame#header { background: #12355b; }
QFrame#header QLabel { color: #ffffff; }
QFrame#brandPanel { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #12355b, stop:1 #1d6fa5); border-radius: 10px; }
QFrame#brandPanel QLabel { color: #ffffff; }
)");
}

} // namespace Theme
