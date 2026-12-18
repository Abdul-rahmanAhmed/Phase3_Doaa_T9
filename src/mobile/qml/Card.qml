import QtQuick
import QtQuick.Layouts

// White rounded card; children are laid out vertically.
Rectangle {
    id: card
    default property alias content: column.data
    property alias spacing: column.spacing
    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 32
    radius: 12
    color: Style.card
    border.color: Style.border

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 16 }
        spacing: 10
    }
}
