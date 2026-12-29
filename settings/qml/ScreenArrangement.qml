// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Screens as they stand on the desk: drag to move, click to choose
Item {
    id: arrangement
    // Screens.list and the index of the chosen one
    required property var screens
    required property int current
    signal picked(int index)
    // Places dragged to but not yet applied, one per screen, or null
    property var draft: null
    readonly property var rects: {
        const places = screens.map((s, i) => ({ x: draft ? draft[i].x : s.x, y: draft ? draft[i].y : s.y, width: s.areaWidth || 1920, height: s.areaHeight || 1080, isOn: s.isOn }))
        // A turned-off screen has no place, it waits to the right of the others
        let end = Math.max(0, ...places.filter(p => p.isOn).map(p => p.x + p.width))
        for (const p of places) if (!p.isOn) { p.x = end + 240; p.y = 0; end = p.x + p.width }
        return places
    }
    readonly property rect area: {
        if (rects.length === 0) return Qt.rect(0, 0, 1, 1)
        const x = Math.min(...rects.map(r => r.x)), y = Math.min(...rects.map(r => r.y))
        return Qt.rect(x, y, Math.max(...rects.map(r => r.x + r.width)) - x, Math.max(...rects.map(r => r.y + r.height)) - y)
    }
    // Room around stays free so a screen can be dragged to another side
    readonly property real ratio: Math.min(0.6 * width / area.width, 0.62 * height / area.height)
    readonly property bool changed: draft !== null && screens.some((s, i) => s.isOn && (draft[i].x !== s.x || draft[i].y !== s.y))
    onScreensChanged: draft = null

    function drop(index, x, y) {
        const on = rects.map((r, i) => i).filter(i => rects[i].isOn)
        const moved = on.map(i => i === index ? { x: Math.round(x), y: Math.round(y), width: rects[i].width, height: rects[i].height } : rects[i])
        const settled = Screens.settled(moved, on.indexOf(index))
        draft = screens.map((s, i) => on.includes(i) ? { id: s.id, x: settled[on.indexOf(i)].x, y: settled[on.indexOf(i)].y } : { id: s.id, x: s.x, y: s.y })
    }
    // Arrow keys move a screen past the others to that side
    function push(index, side) {
        const others = rects.filter((r, i) => i !== index && r.isOn), own = rects[index]
        if (others.length === 0) return
        const left = Math.min(...others.map(r => r.x)), right = Math.max(...others.map(r => r.x + r.width))
        const top = Math.min(...others.map(r => r.y)), bottom = Math.max(...others.map(r => r.y + r.height))
        drop(index, side === "left" ? left - own.width : side === "right" ? right : others[0].x, side === "up" ? top - own.height : side === "down" ? bottom : others[0].y)
    }
    function apply() { if (changed) Screens.arrange(draft) }

    Repeater {
        model: arrangement.screens.length
        delegate: Rectangle {
            id: monitor
            required property int index
            readonly property var details: arrangement.screens[index]
            readonly property var place: arrangement.rects[index]
            readonly property bool chosen: arrangement.current === index
            property real dragX: 0
            property real dragY: 0
            x: Math.round((arrangement.width - arrangement.area.width * arrangement.ratio) / 2 + (place.x - arrangement.area.x) * arrangement.ratio + dragX)
            y: Math.round((arrangement.height - arrangement.area.height * arrangement.ratio) / 2 + (place.y - arrangement.area.y) * arrangement.ratio + dragY)
            width: Math.round(place.width * arrangement.ratio) - 2; height: Math.round(place.height * arrangement.ratio) - 2
            z: mouse.pressed ? 1 : 0
            radius: Tokens.radiusM
            color: chosen ? Tokens.chosenCount : Tokens.button
            border { width: activeFocus ? Tokens.focusWidth : Tokens.frame; color: activeFocus ? Tokens.accent : Tokens.margin }
            opacity: details.isOn ? 1 : 0.45
            activeFocusOnTab: true
            Accessible.role: Accessible.Button
            Accessible.name: qsTr("Display %1: %2").arg(details.number).arg(details.label)
            Accessible.onPressAction: arrangement.picked(index)
            Keys.onSpacePressed: arrangement.picked(index)
            Keys.onReturnPressed: arrangement.picked(index)
            Keys.onLeftPressed: arrangement.push(index, "left")
            Keys.onRightPressed: arrangement.push(index, "right")
            Keys.onUpPressed: arrangement.push(index, "up")
            Keys.onDownPressed: arrangement.push(index, "down")
            Column {
                anchors.centerIn: parent; width: parent.width - 2 * Tokens.space2
                TextLabel { width: parent.width; horizontalAlignment: Text.AlignHCenter; styleName: "headline"; text: monitor.details.number }
                TextLabel {
                    visible: text !== "" && monitor.height > 72
                    width: parent.width; horizontalAlignment: Text.AlignHCenter; styleName: "male"; elide: Text.ElideRight
                    text: !monitor.details.isOn ? qsTr("Off") : monitor.details.main ? qsTr("Main") : ""
                }
            }
            MouseArea {
                id: mouse
                property point grabbed
                anchors.fill: parent
                preventStealing: true
                cursorShape: monitor.details.isOn ? Qt.SizeAllCursor : Qt.ArrowCursor
                onPressed: m => { grabbed = Qt.point(m.x, m.y); monitor.forceActiveFocus(Qt.MouseFocusReason); arrangement.picked(monitor.index) }
                onPositionChanged: m => {
                    if (!monitor.details.isOn) return
                    monitor.dragX += m.x - grabbed.x; monitor.dragY += m.y - grabbed.y
                }
                onReleased: {
                    if (Math.abs(monitor.dragX) + Math.abs(monitor.dragY) > 4)
                        arrangement.drop(monitor.index, monitor.place.x + monitor.dragX / arrangement.ratio, monitor.place.y + monitor.dragY / arrangement.ratio)
                    monitor.dragX = 0; monitor.dragY = 0
                }
                onCanceled: { monitor.dragX = 0; monitor.dragY = 0 }
            }
        }
    }
}
