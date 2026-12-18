import QtQuick
import QtQuick.Controls

// Scrolls `flickable` so the focused text field inside `content` stays visible
// above the on-screen keyboard.
Item {
    id: helper
    property Flickable flickable: null
    property Item content: null

    function inside(item) {
        for (var p = item; p; p = p.parent) if (p === content) return true
        return false
    }
    function reveal() {
        var window = ApplicationWindow.window
        var item = window ? window.activeFocusItem : null
        if (!flickable || !content || !item || !flickable.visible || !inside(item)) return
        // Android resizes the window for the keyboard, so the flickable's height is what remains visible.
        var top = item.mapToItem(flickable.contentItem, 0, 0).y
        var bottom = top + item.height
        var maxY = Math.max(0, flickable.contentHeight - flickable.height)
        if (top < flickable.contentY + 8) flickable.contentY = Math.max(0, top - 16)
        else if (bottom > flickable.contentY + flickable.height - 8) flickable.contentY = Math.min(maxY, bottom - flickable.height + 24)
    }

    Timer { id: later; interval: 250; onTriggered: helper.reveal() }
    Connections {
        target: helper.ApplicationWindow.window
        function onActiveFocusItemChanged() { later.restart() }
    }
    Connections {
        target: helper.flickable
        function onHeightChanged() { later.restart() }   // the keyboard opened or closed
    }
}
