// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Brief volume, brightness etc. key feedback at bottom center; takes no input
Window {
    id: window
    property string character
    property string text
    property int value: -1
    property int most: 100
    readonly property bool bar: value >= 0
    flags: Qt.WindowTransparentForInput | Qt.WindowDoesNotAcceptFocus
    color: "transparent"
    visible: false
    width: card.width + 2 * Tokens.shadowOverhang; height: card.height + 2 * Tokens.shadowOverhang
    Component.onCompleted: Frame.enqueue(window, Frame.Response)
    function reveal(z, t, h, n) {
        character = z; text = t; value = h; most = Math.max(1, n)
        gone.stop(); fadeOut.restart()
        if (!visible) { Frame.onActivation(window); visible = true }
        card.expanded = true
    }
    Timer { id: fadeOut; interval: window.bar ? 1500 : 2200; onTriggered: { card.expanded = false; gone.restart() } }
    Timer { id: gone; interval: Tokens.durationSmall + 50; onTriggered: window.visible = false }
    function blur() { Glass.blur(window, visible && card.expanded ? card.shown : Qt.rect(0, 0, 0, 0), Tokens.radiusL, false) }
    onVisibleChanged: blur()
    Area {
        id: card
        x: Tokens.shadowOverhang; y: Tokens.shadowOverhang
        expanded: false
        height: 44; width: series.width + 2 * Tokens.space4
        onShownChanged: window.blur()
        onExpandedChanged: window.blur()
        Row {
            id: series
            x: Tokens.space4; height: parent.height; spacing: Tokens.space3
            Character { anchors.verticalCenter: parent.verticalCenter; name: window.character || "info"; extent: 18 }
            TextLabel { visible: text !== ""; anchors.verticalCenter: parent.verticalCenter; text: window.text; width: Math.min(implicitWidth, 320); elide: Text.ElideRight }
            Indicator { visible: window.bar; anchors.verticalCenter: parent.verticalCenter; width: 160; ratio: window.value / window.most }
            // Fixed width so the popup does not shift
            TextLabel { visible: window.bar; anchors.verticalCenter: parent.verticalCenter; width: 28; horizontalAlignment: Text.AlignRight; text: window.value }
        }
    }
}
