// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Layout bar shown at the top while dragging a window; a KWin script places the window
Window {
    id: window
    property int status: 0     // 0 hidden, 1 peeking, 2 expanded
    property int tiling: -1
    property int cast: -1
    readonly property int cell: 92
    readonly property int cellHeight: 54
    color: "transparent"
    flags: Qt.WindowTransparentForInput
    visible: false
    width: card.width + 2 * Tokens.shadowOverhang; height: card.height + Tokens.space2 + Tokens.shadowOverhang
    Component.onCompleted: { Frame.enqueue(window, Frame.ToolRow); sendDimensions() }
    readonly property bool is_on: Settings.tilingBar
    onIs_onChanged: sendDimensions()

    // Same grid as on screen for KWin hit testing, measured from center and top edge
    function sendDimensions() {
        const parts = []
        data_.list.forEach((r, i) => r.forEach((c, j) => parts.push([i, j,
            card.margin + i * (cell + Tokens.space3) + c[0] * cell - card.width / 2, Tokens.space2 + card.margin + c[1] * cellHeight, c[2] * cell, c[3] * cellHeight])))
        Windows.setBar(is_on ? JSON.stringify({ breadth: card.width, tallness: card.height + Tokens.space2, parts: parts }) : "null")
    }
    TilingData { id: data_ }
    Connections {
        target: Computer
        function onWindowDrag(description) {
            const p = JSON.parse(description), s = Application.screens.find(o => o.name === p.screen)
            if (s && !window.visible) window.screen = s
            if (p.status > 0) { end.stop(); window.visible = true } else if (window.visible) end.restart()
            window.status = p.status; window.tiling = p.tiling; window.cast = p.cast
            window.blur()
        }
    }
    Timer { id: end; interval: Tokens.durationMedium; onTriggered: window.visible = false }
    function blur() { Glass.blur(window, status > 0 ? Qt.rect(card.x, Math.max(0, card.y), card.width, card.height + Math.min(0, card.y)) : Qt.rect(0, 0, 0, 0), Tokens.radiusL, false) }

    Area {
        id: card
        readonly property int margin: Tokens.space3
        x: Tokens.shadowOverhang
        y: window.status === 2 ? Tokens.space2 : window.status === 1 ? Tokens.space3 - height : -height - 2
        width: 6 * window.cell + 5 * Tokens.space3 + 2 * margin; height: window.cellHeight + 2 * margin
        onYChanged: window.blur()
        Behavior on y { NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.entranceCurve } }
        Row {
            x: card.margin; y: card.margin; spacing: Tokens.space3
            opacity: window.status === 2 ? 1 : 0
            Behavior on opacity { NumberAnimation { duration: Tokens.durationSmall } }
            Repeater {
                model: data_.list
                delegate: Item {
                    id: grid
                    required property int index
                    required property var modelData
                    width: window.cell; height: window.cellHeight
                    Repeater {
                        model: grid.modelData
                        delegate: Rectangle {
                            required property int index
                            required property var modelData
                            readonly property bool here: window.tiling === grid.index && window.cast === index
                            x: Math.round(modelData[0] * grid.width) + 1; y: Math.round(modelData[1] * grid.height) + 1
                            width: Math.round((modelData[0] + modelData[2]) * grid.width) - x - 1; height: Math.round((modelData[1] + modelData[3]) * grid.height) - y - 1
                            radius: Tokens.radiusXs
                            color: here ? Tokens.fill : Tokens.is_active
                            border { width: 1; color: here ? Tokens.accent : Tokens.edge }
                        }
                    }
                }
            }
        }
    }
}
