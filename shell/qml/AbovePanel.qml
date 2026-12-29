// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

Window {
    id: window
    property Item element: null
    property string label
    property var windows: []
    property bool byClick: false
    property int below: 0
    // Grab the mouse only down to the panel top, lower would cover the icons
    readonly property int toPanel: height - below + Tokens.sizeSpace
    readonly property int tabWidth: 212
    readonly property int toLine: Math.max(1, Math.floor((width - 32) / (tabWidth + Tokens.space1)))
    signal selection(var index)
    signal closeWindow(var index)
    transientParent: null
    color: "transparent"
    visible: false
    width: Screen.width; height: card.height + Tokens.shadowOverhang + below
    Component.onCompleted: Frame.enqueue(window, Frame.AbovePanel)

    function wait(p, name, supplier) { above.name = name; above.supplier = supplier; above.goal = p; leaving.stop(); if (visible) reveal(); else delay.restart() }
    function immediateLimit(p, name, supplier) { above.name = name; above.supplier = supplier; above.goal = p; byClick = true; reveal() }
    function leave(p) { if (above.goal === p) { delay.stop(); leaving.restart() } }
    function closeUp() { delay.stop(); leaving.stop(); visible = false; windows = []; byClick = false; element = null }
    function forget(p) { if (above.goal === p) { closeUp(); above.goal = null } }
    function restore() { if (!above.goal) return closeUp(); if (visible) { windows = above.supplier(); if (!windows.length && byClick) closeUp() } }
    function reveal() { if (!above.goal) return closeUp(); element = above.goal; label = above.name; windows = above.supplier(); if (!visible) appear.restart(); visible = true; Qt.callLater(align) }
    function align() { Frame.clicking(window, windows.length ? Qt.rect(area.x, area.y, area.width, area.height) : Qt.rect(0, 0, 1, 1)); Glass.blur(window, visible ? Qt.rect(area.x, area.y, card.width, card.height) : Qt.rect(0, 0, 0, 0), Tokens.radiusL, false) }
    QtObject { id: above; property Item goal: null; property string name; property var supplier: () => [] }
    Timer { id: delay; interval: 450; onTriggered: window.reveal() }
    Timer { id: leaving; interval: 260; onTriggered: if (!overCard.hovered) window.closeUp() }
    Connections { target: Computer; function onOpenedEdited() { if (Computer.opened !== "") window.closeUp() } }

    Item {
        // The card must be inside, or the hover area closes the thumbnails; covers the panel gap
        id: area
        x: card.place; y: Tokens.shadowOverhang; width: card.width; height: window.toPanel - y
        HoverHandler { id: overCard; blocking: false; onHoveredChanged: if (hovered) leaving.stop(); else leaving.restart() }
        Appear { id: appear; item: card; shift: slide; from: Tokens.entranceOffset }
        Area {
            id: card
            transform: Translate { id: slide }
            readonly property real center: window.element ? window.element.mapToItem(null, window.element.width / 2, 0).x : 0
            readonly property int place: Math.round(Math.max(Tokens.sizeSpace, Math.min(window.width - width - Tokens.sizeSpace, center - width / 2)))
            width: window.windows.length ? series.width + 2 * Tokens.space1 : hintLabel.width + 2 * Tokens.space3
            height: window.windows.length ? series.height + 2 * Tokens.space1 : 32
            onPlaceChanged: Qt.callLater(window.align)
            onWidthChanged: Qt.callLater(window.align)
            onHeightChanged: Qt.callLater(window.align)
            TextLabel { id: hintLabel; visible: !window.windows.length; anchors.centerIn: parent; text: window.label }
            Grid {
                id: series
                visible: window.windows.length > 0
                x: Tokens.space1; y: Tokens.space1; spacing: Tokens.space1
                columns: window.toLine
                Repeater {
                    // A count, not an array: an array rebuilds thumbnails on title change and loses clicks
                    model: window.windows.length
                    delegate: WindowCard {
                        id: entry
                        required property int index
                        readonly property var details: window.windows[index] ?? ({ label: "", icon: "", uuid: "", is_active: false, dismissed: true })
                        width: window.tabWidth
                        backdrop: details.is_active ? Tokens.is_active : "transparent"
                        label: details.label; icon: details.icon; uuid: details.uuid; dismissed: details.dismissed
                        closable: true; live: window.visible
                        onTapped: { window.selection(details.index); window.closeUp() }
                        onMiddle: window.closeWindow(details.index)
                        onClosing: window.closeWindow(details.index)
                    }
                }
            }
        }
    }
}
