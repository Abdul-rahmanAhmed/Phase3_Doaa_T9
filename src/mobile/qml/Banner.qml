import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Coloured result message (green = success, red = problem).
Rectangle {
    id: banner
    property bool ok: true
    property string message: ""
    Layout.fillWidth: true
    visible: message.length > 0
    implicitHeight: label.implicitHeight + 24
    radius: 10
    color: ok ? "#e3f4e8" : "#fdecea"
    border.color: ok ? "#8fd1a4" : "#f0a8a8"

    function show(success, text) { ok = success; message = text }
    function clear() { message = "" }

    Label {
        id: label
        anchors { fill: parent; margins: 12 }
        text: banner.message
        wrapMode: Text.Wrap
        color: banner.ok ? "#145c2a" : "#8a1c1c"
        font.weight: Font.DemiBold
    }
}
