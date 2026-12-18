import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Scrolling content of one bottom tab. Pull down past the top to refresh.
Flickable {
    id: tab
    default property alias content: column.data
    property var home: null
    readonly property var app: ApplicationWindow.window
    signal pulled()

    contentHeight: column.implicitHeight + 32
    clip: true
    boundsBehavior: Flickable.DragOverBounds
    ScrollIndicator.vertical: ScrollIndicator {}
    onDragEnded: if (contentY < -70) pulled()

    Label {
        anchors.horizontalCenter: parent.horizontalCenter
        y: -height - 12
        text: tab.contentY < -70 ? qsTr("Release to refresh") : qsTr("Pull to refresh")
        color: Style.muted
        visible: tab.contentY < -10
    }

    KeepFocusVisible { flickable: tab; content: column }

    ColumnLayout {
        id: column
        x: 16
        y: 16
        width: tab.width - 32
        spacing: 12
    }
}
