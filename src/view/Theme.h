#pragma once
// ---------------------------------------------------------------------------
// Theme (EXTRA - View): the application's colour scheme and style sheet.
//
// The app always uses its own complete light colour scheme. Without it, Qt
// takes part of its colours from the operating system: in Windows dark mode
// that produced white-on-white / dark-on-dark text in menus, radio buttons,
// check boxes, scroll bars, drop-downs and the simulator window.
// ---------------------------------------------------------------------------
#include <QPalette>
#include <QString>

class QApplication;

namespace Theme {
QPalette palette();      // complete light palette (every colour role set)
QString styleSheet();
// Applies style, palette and style sheet; call once after creating QApplication.
void apply(QApplication& application);
}
