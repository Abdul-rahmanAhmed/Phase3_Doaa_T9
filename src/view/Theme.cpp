#include "Theme.h"

namespace Theme {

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
QLineEdit, QComboBox, QDateTimeEdit, QSpinBox, QDoubleSpinBox, QTextEdit, QPlainTextEdit {
    background: #ffffff; border: 1px solid #c3ccd8; border-radius: 4px; padding: 4px 6px; }
QLineEdit:focus, QComboBox:focus, QDateTimeEdit:focus, QSpinBox:focus, QTextEdit:focus { border: 1px solid #1d4f86; }
QTableWidget { background: #ffffff; alternate-background-color: #f7f9fc; gridline-color: #e3e8ef;
               selection-background-color: #cfe1f7; selection-color: #12355b; border: 1px solid #d5dbe5; }
QHeaderView::section { background: #eef2f7; color: #3e4c59; padding: 5px; border: none;
                       border-right: 1px solid #d5dbe5; border-bottom: 1px solid #d5dbe5; font-weight: 600; }
QLabel#pageTitle { font-size: 15pt; font-weight: 700; color: #12355b; }
QLabel#hint { color: #616e7c; }
QLabel#card { background: #ffffff; border: 1px solid #d5dbe5; border-radius: 8px; padding: 10px; }
QFrame#header { background: #12355b; }
QFrame#header QLabel { color: #ffffff; }
QFrame#brandPanel { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #12355b, stop:1 #1d6fa5); border-radius: 10px; }
QFrame#brandPanel QLabel { color: #ffffff; }
)");
}

} // namespace Theme
