import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Reserve a parking space and manage reservations (FR-26..30).
TabPage {
    id: tab
    property var zones: []          // authorized zones with reservations enabled
    property var spaces: []
    property var reservations: []
    property string wantedZone: ""
    readonly property real pcNow: app && app.meta ? app.meta.now : Date.now() / 1000

    function refresh() {
        api.get("/api/zones", {}, function(ok, response) {
            if (!ok) return
            tab.zones = response.zones.filter(function(z) { return z.authorized && z.reservationEnabled })
            if (tab.wantedZone.length > 0) tab.selectZone(tab.wantedZone)
            else if (zone.currentIndex < 0 && tab.zones.length > 0) zone.currentIndex = 0
            tab.loadSpaces()
        })
        api.get("/api/reservations", {}, function(ok, response) {
            if (ok) tab.reservations = response.reservations
        })
    }
    function selectZone(zoneId) {
        wantedZone = zoneId
        for (var i = 0; i < zones.length; ++i)
            if (zones[i].id === zoneId) { zone.currentIndex = i; wantedZone = ""; loadSpaces(); return }
    }
    function startEpoch() { return start.epoch() }
    function endEpoch() { return start.epoch() + duration.value * 3600 }
    function loadSpaces() {
        if (zone.currentIndex < 0 || zone.currentIndex >= zones.length) { spaces = []; return }
        api.get("/api/spaces", { zone: zones[zone.currentIndex].id, start: startEpoch(), end: endEpoch() },
                function(ok, response) { tab.spaces = ok ? response.spaces : [] })
    }

    // Pre-select the next hour, using the PC's clock once it is known.
    property bool timeSet: false
    Component.onCompleted: start.setFromNow(0)
    onPcNowChanged: if (!timeSet) { timeSet = true; start.setFromNow(0) }

    SectionTitle { text: qsTr("Reserve a parking space") }
    Card {
        Label { text: qsTr("Zone"); color: Style.muted; font.pixelSize: 13 }
        ComboBox {
            id: zone
            Layout.fillWidth: true
            model: tab.zones.map(function(z) { return z.name + "  (" + z.available + " " + qsTr("free") + ")" })
            onActivated: tab.loadSpaces()
        }
        Hint {
            visible: tab.zones.length === 0
            text: qsTr("No zone you may use has reservations enabled.")
        }
        DateTimeField {
            id: start
            label: qsTr("Arrival (start)")
            now: tab.pcNow
            maxDays: 2
            onDayOffsetChanged: tab.loadSpaces()
            onHourChanged: tab.loadSpaces()
            onMinuteChanged: tab.loadSpaces()
        }
        Label { text: qsTr("How long"); color: Style.muted; font.pixelSize: 13 }
        SpinBox {
            id: duration
            Layout.fillWidth: true
            from: 1
            to: app && app.meta ? app.meta.maxHours : 12
            value: 2
            textFromValue: function(v) { return v === 1 ? qsTr("1 hour") : qsTr("%1 hours").arg(v) }
            valueFromText: function(t) { return parseInt(t) }
            onValueModified: tab.loadSpaces()
        }
        Label { text: qsTr("Space"); color: Style.muted; font.pixelSize: 13 }
        ComboBox {
            id: space
            Layout.fillWidth: true
            model: [qsTr("Auto-assign a free space")].concat(tab.spaces.map(function(s) { return qsTr("Space %1").arg(s.number) }))
        }
        Banner { id: banner }
        Button {
            Layout.fillWidth: true
            highlighted: true
            text: qsTr("Reserve")
            enabled: tab.zones.length > 0
            onClicked: {
                banner.clear()
                var spaceId = space.currentIndex > 0 ? tab.spaces[space.currentIndex - 1].id : ""
                api.post("/api/reservations", { zoneId: tab.zones[zone.currentIndex].id, spaceId: spaceId,
                                                start: tab.startEpoch(), end: tab.endEpoch() },
                         function(ok, response) {
                             banner.show(ok, response.message)
                             if (ok) { tab.home.loadMe(); tab.refresh() }
                         })
            }
        }
        Hint {
            text: qsTr("Requires an active approved permit and no overdue fines. Arrive within %1 minutes of the start "
                       + "time or the space is released automatically. Reservations start within %2 h and last up to %3 h.")
                  .arg(app && app.meta ? app.meta.graceMinutes : 20).arg(app && app.meta ? app.meta.maxLeadHours : 24)
                  .arg(app && app.meta ? app.meta.maxHours : 12)
        }
    }

    SectionTitle { text: qsTr("My reservations") }
    Hint { visible: tab.reservations.length === 0; text: qsTr("You have no reservations yet.") }
    Repeater {
        model: tab.reservations
        Card {
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Label {
                    text: qsTr("%1 \u00b7 space %2").arg(modelData.zone).arg(modelData.space)
                    font.weight: Font.Bold; color: Style.text; wrapMode: Text.Wrap; Layout.fillWidth: true
                }
                StatusChip { status: modelData.status }
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                color: Style.muted
                text: qsTr("%1  to  %2\nConfirmation code: %3").arg(modelData.startText).arg(modelData.endText).arg(modelData.id)
            }
            Button {
                visible: modelData.status === "Reserved"
                flat: true
                text: qsTr("Cancel reservation")
                onClicked: api.post("/api/reservations/cancel", { id: modelData.id }, function(ok, response) {
                    tab.app.toast(response.message || (ok ? qsTr("Reservation cancelled.") : ""))
                    tab.refresh()
                })
            }
        }
    }
}
