// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// After a window snaps, the other windows are offered for the free part of the screen
Window {
    id: window
    property var offer: null
    readonly property var zone: offer ? offer.zones[0] : null
    color: "transparent"
    visible: false
    Component.onCompleted: Frame.enqueue(window, Frame.OverlayLayer)
    Connections {
        target: Computer
        function onWindowSnapped(description) {
            if (!description || !Settings.snapAssist) { window.closeUp(); return }
            const c = JSON.parse(description), s = Application.screens.find(o => o.name === c.screen)
            window.offer = null
            if (s) window.screen = s
            window.offer = c
            window.visible = true
            window.requestActivate()
            area.expanded = true
            grid.currentIndex = 0
            grid.forceActiveFocus()
        }
    }
    function blur() { Glass.blur(window, visible && offer ? area.shown : Qt.rect(0, 0, 0, 0), Tokens.radiusL, false) }
    function closeUp() { offer = null; area.expanded = false; visible = false; blur() }
    function choose(i) {
        const id = offer.windows[i].id, z = JSON.stringify(zone)
        closeUp()
        Windows.fill(id, z)
    }
    onActiveChanged: if (!active && visible) closeUp()

    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: window.closeUp() }
    Area {
        id: area
        expanded: false
        readonly property int cardWidth: 212
        readonly property int cardHeight: 164
        readonly property int count: window.offer ? window.offer.windows.length : 0
        readonly property int room: window.zone ? window.zone.width - 2 * Tokens.space5 : 0
        // As many in a row as fit, small zones shrink the cards
        readonly property int columns: Math.max(1, Math.min(count, Math.floor(room / (cardWidth + Tokens.space2))))
        readonly property int cell: Math.min(cardWidth, room)
        x: window.zone ? window.zone.x + (window.zone.width - width) / 2 : 0
        y: window.zone ? window.zone.y + (window.zone.height - height) / 2 : 0
        width: columns * (cell + Tokens.space2) - Tokens.space2 + 2 * Tokens.space3
        height: window.zone ? Math.min(window.zone.height, Math.ceil(count / columns) * (cardHeight + Tokens.space2) - Tokens.space2 + 2 * Tokens.space3) : 0
        onShownChanged: window.blur()
        Accessible.role: Accessible.Dialog
        Accessible.name: qsTr("Choose a window for the free space")
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons }
        GridView {
            id: grid
            anchors { fill: parent; margins: Tokens.space3; rightMargin: Tokens.space1; bottomMargin: Tokens.space1 }
            clip: true; boundsBehavior: Flickable.StopAtBounds
            cellWidth: area.cell + Tokens.space2; cellHeight: area.cardHeight + Tokens.space2
            model: area.count
            keyNavigationEnabled: true
            // A system shortcut must reach the snapped window again, so step aside at once
            Keys.onPressed: u => { if (u.key === Qt.Key_Meta || u.key === Qt.Key_Super_L || u.key === Qt.Key_Super_R || u.key === Qt.Key_Alt) window.closeUp() }
            Keys.onEscapePressed: window.closeUp()
            Keys.onReturnPressed: window.choose(currentIndex)
            Keys.onEnterPressed: window.choose(currentIndex)
            Keys.onSpacePressed: window.choose(currentIndex)
            delegate: WindowCard {
                required property int index
                readonly property var details: window.offer && window.offer.windows[index] || ({ id: "", label: "", app: "", hidden: true })
                width: area.cell; height: area.cardHeight
                activeFocusOnTab: false
                backdrop: GridView.isCurrentItem && Controls.byKeyboard ? Tokens.is_active : Tokens.card
                label: details.label; icon: Computer.appIcon(details.app); uuid: details.id; dismissed: details.hidden
                live: window.visible
                onTapped: window.choose(index)
            }
        }
    }
}
