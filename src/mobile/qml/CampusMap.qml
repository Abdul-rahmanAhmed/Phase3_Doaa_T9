import QtQuick
import QtQuick.Controls

// Simple campus map: zones coloured by availability, landmarks as dots,
// and a dashed line for the route to the selected zone. Tap a zone to pick it.
Rectangle {
    id: map
    property var zones: []
    property var landmarks: []
    property string selectedZone: ""
    property string routeFrom: ""
    signal zoneClicked(string zoneId)

    implicitHeight: width * 0.8
    radius: 12
    color: "#e8f1e4"
    border.color: Style.border
    clip: true

    readonly property real pad: 48
    readonly property var bounds: {
        var minLat = 1e9, maxLat = -1e9, minLon = 1e9, maxLon = -1e9
        function include(lat, lon) {
            minLat = Math.min(minLat, lat); maxLat = Math.max(maxLat, lat)
            minLon = Math.min(minLon, lon); maxLon = Math.max(maxLon, lon)
        }
        for (var i = 0; i < zones.length; ++i) include(zones[i].lat, zones[i].lon)
        for (var j = 0; j < landmarks.length; ++j) include(landmarks[j].lat, landmarks[j].lon)
        if (minLat > maxLat) return { minLat: 0, maxLat: 1, minLon: 0, maxLon: 1 }
        if (maxLat - minLat < 1e-6) { minLat -= 0.001; maxLat += 0.001 }
        if (maxLon - minLon < 1e-6) { minLon -= 0.001; maxLon += 0.001 }
        return { minLat: minLat, maxLat: maxLat, minLon: minLon, maxLon: maxLon }
    }
    function px(lon) { return pad + (lon - bounds.minLon) / (bounds.maxLon - bounds.minLon) * (width - 2 * pad) }
    function py(lat) { return pad + (1 - (lat - bounds.minLat) / (bounds.maxLat - bounds.minLat)) * (height - 2 * pad - 24) }
    function fillFor(zone) {
        if (!zone.authorized) return "#b8c2cf"
        if (zone.status === "Full") return "#e57373"
        if (zone.status === "Nearly Full") return "#f2b14c"
        return "#5cb87a"
    }
    function find(list, key, value) {
        for (var i = 0; i < list.length; ++i) if (list[i][key] === value) return list[i]
        return null
    }

    // Route line (drawn first so zones and landmarks sit on top of it).
    Canvas {
        id: route
        anchors.fill: parent
        onPaint: {
            var ctx = getContext("2d")
            ctx.reset()
            var zone = map.find(map.zones, "id", map.selectedZone)
            var from = map.find(map.landmarks, "name", map.routeFrom)
            if (!zone || !from) return
            ctx.strokeStyle = "#1d6fa5"
            ctx.lineWidth = 4
            ctx.setLineDash([8, 6])
            ctx.beginPath()
            ctx.moveTo(map.px(from.lon), map.py(from.lat))
            ctx.lineTo(map.px(zone.lon), map.py(zone.lat))
            ctx.stroke()
        }
        Connections {
            target: map
            function onSelectedZoneChanged() { route.requestPaint() }
            function onRouteFromChanged() { route.requestPaint() }
            function onZonesChanged() { route.requestPaint() }
            function onWidthChanged() { route.requestPaint() }
            function onHeightChanged() { route.requestPaint() }
        }
    }

    Repeater {
        model: map.landmarks
        Item {
            z: 2      // landmark names stay readable above the zone boxes
            x: map.px(modelData.lon)
            y: map.py(modelData.lat)
            Rectangle {
                width: 12; height: 12; radius: 6
                x: -6; y: -6
                color: modelData.name === map.routeFrom ? Style.blue : Style.muted
                border.color: "white"
            }
            Label {
                // centred under the dot, but kept inside the map
                x: Math.max(4 - parent.x, Math.min(-width / 2, map.width - 4 - parent.x - width))
                y: 8
                z: 3
                text: modelData.name
                font.pixelSize: 10
                color: "#3e4c59"
                background: Rectangle { color: "#ccffffff"; radius: 3 }
                padding: 1
            }
        }
    }

    Repeater {
        model: map.zones
        Rectangle {
            width: 78; height: 44
            x: map.px(modelData.lon) - width / 2
            y: map.py(modelData.lat) - height / 2
            radius: 8
            color: map.fillFor(modelData)
            border.width: modelData.id === map.selectedZone ? 3 : 1
            border.color: modelData.id === map.selectedZone ? Style.navy : Qt.darker(color, 1.3)
            Column {
                anchors.centerIn: parent
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: modelData.id
                    font.pixelSize: 12; font.weight: Font.Bold; color: "#101a26"
                }
                Label {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: modelData.authorized ? qsTr("%1 free").arg(modelData.available) : qsTr("no access")
                    font.pixelSize: 10; color: "#101a26"
                }
            }
            MouseArea { anchors.fill: parent; onClicked: map.zoneClicked(modelData.id) }
        }
    }

    Row {
        anchors { left: parent.left; bottom: parent.bottom; margins: 8 }
        spacing: 10
        Repeater {
            model: [{ c: "#5cb87a", t: qsTr("Free") }, { c: "#f2b14c", t: qsTr("Nearly full") },
                    { c: "#e57373", t: qsTr("Full") }, { c: "#b8c2cf", t: qsTr("Not permitted") }]
            Row {
                spacing: 4
                Rectangle { width: 12; height: 12; radius: 3; color: modelData.c; anchors.verticalCenter: parent.verticalCenter }
                Label { text: modelData.t; font.pixelSize: 10; color: "#3e4c59" }
            }
        }
    }
}
