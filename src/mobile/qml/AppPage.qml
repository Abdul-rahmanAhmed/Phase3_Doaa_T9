import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts

// A full screen with a navy title bar (with a back arrow when there is a
// screen to go back to) and scrolling content laid out vertically.
Page {
    id: page
    default property alias content: column.data
    property alias toolButtons: tools.data
    readonly property var app: ApplicationWindow.window
    readonly property bool canGoBack: StackView.view !== null && StackView.index > 0

    // Navigation helpers usable from anywhere inside a page (inside a child
    // item, "StackView.view" would refer to that child, not to the page).
    function navPush(url, properties) { return page.StackView.view.push(url, properties || {}) }
    function navReplace(url, properties) { return page.StackView.view.replace(url, properties || {}) }
    function navPop() { return page.StackView.view.pop() }

    background: Rectangle { color: Style.background }

    header: ToolBar {
        Material.background: Style.navy
        Material.foreground: "white"
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: page.canGoBack ? 0 : 16
            ToolButton {
                visible: page.canGoBack
                text: "\u2039"
                font.pixelSize: 30
                onClicked: page.StackView.view.pop()
            }
            Label {
                text: page.title
                font.pixelSize: 19
                font.weight: Font.Bold
                elide: Label.ElideRight
                Layout.fillWidth: true
            }
            Row { id: tools }
        }
    }

    Flickable {
        id: flick
        anchors.fill: parent
        contentHeight: column.implicitHeight + 32
        clip: true
        ScrollIndicator.vertical: ScrollIndicator {}
        ColumnLayout {
            id: column
            x: 16
            y: 16
            width: page.width - 32
            spacing: 12
        }
    }
    KeepFocusVisible { flickable: flick; content: column }
}
