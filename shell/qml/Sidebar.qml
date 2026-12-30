// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Full-height side panel: calendar with notifications, player, Stash
Window {
    id: window
    property var sound: null
    property var media: null
    property var management: null
    readonly property int margin: Tokens.sizeSpace
    readonly property int shadow: Tokens.shadowOverhang
    readonly property int panelHeight: Settings.panelAutohide && Settings.panelDock ? 0 : Tokens.panelDimension + (Settings.panelDock ? Tokens.sizeSpace : Tokens.space)
    readonly property bool opened: Computer.opened === "sidebar"
    width: shadow + Tokens.sizeDrawerWidth + margin; height: Math.max(320, Screen.height - panelHeight)
    color: "transparent"
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Quick); settle() }
    onPanelHeightChanged: settle()
    onHeightChanged: Qt.callLater(blur)
    function settle() { Frame.size(window, -1, panelHeight) }
    onOpenedChanged: {
        if (opened) {
            end.stop(); Frame.onActivation(window); visible = true; calendar.open_up(); Stashed.restore(); Clipboards.restore()
            // Do not take the keyboard during a file drag, it would break the drag
            if (!Computer.isDragging) { requestActivate(); area.forceActiveFocus(); stash.take() }
        } else end.restart()
        readCount()
        Qt.callLater(blur)
    }
    function readCount() { if (management && Computer.sidebarPart === 0) management.history.lastRead = new Date() }
    Connections { target: Computer; function onSidebarPartChanged() { if (window.opened) window.readCount() } function onClipboardChanged() { if (window.opened && Computer.sidebarPart === 2) stash.take() } }
    function blur() { Glass.blur(window, opened ? area.shown : Qt.rect(0, 0, 0, 0), Tokens.radiusL, true) }
    onActiveChanged: if (!active && opened && visible) closing.restart(); else closing.stop()
    // Fetching a file for the Shelf takes the focus, it must stay open for the drop
    readonly property bool fetching: Computer.sidebarPart === 2 && !Computer.clipboard
    readonly property bool holding: fetching && Settings.shelfStays
    readonly property bool dragged: Computer.isDragging || over.containsDrag || stash.draggedOver || stash.taking
    // The window briefly loses focus after a drop, that is not a click elsewhere
    // A drag started in another window gets longer to arrive
    Timer { id: closing; interval: window.fetching ? 1000 : 120; onTriggered: if (!window.active && window.opened && !window.holding && !window.dragged) Computer.closeUp() }
    Timer { id: end; interval: Tokens.durationSmall; onTriggered: window.visible = false }

    Area {
        id: area
        x: window.shadow; y: window.margin; width: Tokens.sizeDrawerWidth; height: window.height - 2 * window.margin
        expanded: window.opened; message: true
        // Slides out of the screen edge; with reduced motion it only fades
        travel: Settings.reduceMotion ? 0 : width; fades: Settings.reduceMotion
        onShownChanged: if (window.opened) window.blur()
        Keys.onEscapePressed: Computer.closeUp()
        // The top bar of the open Shelf takes a drop too
        DropArea { id: over; width: parent.width; height: parent.height; enabled: Computer.sidebarPart === 2; onDropped: d => stash.keep(d) }
        Rectangle {
            id: tabs
            width: parent.width; height: 64; color: Tokens.bar
            topLeftRadius: Tokens.radiusL; topRightRadius: Tokens.radiusL
            Row {
                anchors { fill: parent; margins: Tokens.space3 }
                spacing: Tokens.space1
                Repeater {
                    model: [["calendar", qsTr("Calendar")], ["music", qsTr("Player")], ["stash", qsTr("Shelf")]]
                    delegate: PushButton {
                        id: bookmark_
                        required property var modelData
                        required property int index
                        width: (parent.width - 2 * Tokens.space1) / 3; height: parent.height
                        chosen: Computer.sidebarPart === index; quiet: true
                        hintLabel: modelData[1]
                        Accessible.role: Accessible.PageTab
                        Accessible.selected: chosen
                        onTapped: Computer.sidebarPart = index
                        DropArea { anchors.fill: parent; enabled: bookmark_.index === 2; onEntered: Computer.sidebarPart = 2; onDropped: d => stash.keep(d) }
                        Row {
                            anchors.centerIn: parent; spacing: Tokens.space2
                            Character { anchors.verticalCenter: parent.verticalCenter; name: bookmark_.modelData[0]; extent: 18; tint: bookmark_.chosen ? Tokens.text : Tokens.text2 }
                            TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: bookmark_.chosen ? "emphasis" : "text"; text: bookmark_.modelData[1] }
                        }
                    }
                }
            }
        }
        Item {
            anchors { left: parent.left; right: parent.right; top: tabs.bottom; bottom: parent.bottom }
            Calendar { id: calendar; anchors.fill: parent; visible: Computer.sidebarPart === 0; management: window.management }
            Player { anchors.fill: parent; visible: Computer.sidebarPart === 1; media: window.media; sound: window.sound }
            Stash { id: stash; anchors.fill: parent; visible: Computer.sidebarPart === 2; onKept: closing.stop() }
        }
    }
}
