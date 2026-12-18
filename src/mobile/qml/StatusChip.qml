import QtQuick
import QtQuick.Controls

// Small coloured status label, e.g. "Active", "Unpaid".
Rectangle {
    property string status: ""
    implicitWidth: label.implicitWidth + 16
    implicitHeight: label.implicitHeight + 6
    radius: height / 2
    color: Qt.rgba(Style.statusColor(status).r, Style.statusColor(status).g, Style.statusColor(status).b, 0.12)
    Label {
        id: label
        anchors.centerIn: parent
        text: parent.status
        color: Style.statusColor(parent.status)
        font.pixelSize: 12
        font.weight: Font.Bold
    }
}
