import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Real-time availability (FR-21..23), campus map and directions (FR-24).
TabPage {
    id: tab
    property var zones: []
    property var landmarks: []
    property string selected: ""
    property string route: ""
    readonly property var allowed: zones.filter(function(z) { return z.authorized })
    readonly property var selectedZone: {
        for (var i = 0; i < zones.length; ++i) if (zones[i].id === selected) return zones[i]
        return null
    }

    function refresh() {
        api.get("/api/zones", {}, function(ok, response) {
            if (!ok) { banner.show(false, response.message); return }
            banner.clear()
            tab.zones = response.zones
            tab.landmarks = response.landmarks
            if (from.currentIndex < 0 && response.landmarks.length > 0) from.currentIndex = 0
        })
    }

    Banner { id: banner }

    SectionTitle { text: qsTr("Zones you may use") }
    Hint {
        text: tab.zones.length === 0 ? qsTr("Loading...")
              : tab.allowed.length === 0 ? qsTr("No parking zone is currently open to your category.")
              : qsTr("Counts come from the parking sensors. Pull down to refresh.")
    }

    Repeater {
        model: tab.allowed
        Card {
            spacing: 6
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: modelData.name
                    font.pixelSize: 16; font.weight: Font.Bold; color: Style.text
                    wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                StatusChip { status: modelData.status }
            }
            ProgressBar {
                Layout.fillWidth: true
                from: 0; to: Math.max(1, modelData.capacity)
                value: modelData.capacity - modelData.available
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Style.muted
                text: qsTr("%1 of %2 free \u00b7 %3 occupied \u00b7 %4 reserved").arg(modelData.available).arg(modelData.capacity)
                      .arg(modelData.occupied).arg(modelData.reserved)
                      + (modelData.delayed ? "\n" + qsTr("(!) Sensor feed offline - last known counts") : "")
            }
            RowLayout {
                Layout.fillWidth: true
                Button {
                    flat: true
                    text: qsTr("Directions")
                    onClicked: { tab.selected = modelData.id; tab.getDirections() }
                }
                Button {
                    flat: true
                    visible: modelData.reservationEnabled
                    text: qsTr("Reserve here")
                    onClicked: { tab.home.showTab(2); tab.home.reserveIn(modelData.id) }
                }
            }
        }
    }

    Banner {
        ok: false
        message: tab.allowed.length > 0 && tab.allowed.every(function(z) { return z.available === 0 })
                 ? qsTr("All zones you may use are full right now - try off-peak hours or the overflow lot.") : ""
    }

    SectionTitle { text: qsTr("Map & directions") }
    CampusMap {
        Layout.fillWidth: true
        zones: tab.zones
        landmarks: tab.landmarks
        selectedZone: tab.selected
        routeFrom: tab.route.length > 0 ? from.currentText : ""
        onZoneClicked: function(zoneId) { tab.selected = zoneId; tab.route = "" }
    }
    Card {
        id: directionsCard
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            color: Style.text
            textFormat: Text.StyledText
            text: tab.selectedZone
                  ? qsTr("<b>%1</b><br>%2 of %3 spaces free - %4<br>%5").arg(tab.selectedZone.name)
                    .arg(tab.selectedZone.available).arg(tab.selectedZone.capacity).arg(tab.selectedZone.status)
                    .arg(tab.selectedZone.authorized ? qsTr("You may park here.")
                                                     : "<font color='#c02323'>" + qsTr("Not permitted for your category.") + "</font>")
                  : qsTr("Tap a zone on the map.")
        }
        Label { text: qsTr("Start from"); color: Style.muted; font.pixelSize: 13 }
        ComboBox {
            id: from
            Layout.fillWidth: true
            model: tab.landmarks.map(function(l) { return l.name })
            onActivated: tab.route = ""
        }
        Button {
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Get directions")
            enabled: tab.selected.length > 0
            onClicked: tab.getDirections()
        }
        Banner { id: routeBanner }
        Label {
            Layout.fillWidth: true
            visible: tab.route.length > 0
            text: tab.route
            wrapMode: Text.Wrap
            color: Style.text
        }
        Hint { text: qsTr("Directions are only given to zones you are authorized to use.") }
    }

    function getDirections() {
        routeBanner.clear()
        route = ""
        api.post("/api/navigate", { zoneId: selected, from: from.currentText }, function(ok, response) {
            if (!ok) { routeBanner.show(false, response.message); return }
            tab.route = response.route
            // Bring the route text into view (the tap may have come from a zone card higher up).
            Qt.callLater(function() {
                tab.contentY = Math.max(0, Math.min(directionsCard.y, tab.contentHeight - tab.height))
            })
        })
    }
}
