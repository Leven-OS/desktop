// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

// Emoji and symbol picker (Super+period), Enter inserts where the user was typing
Window {
    id: window
    readonly property int shadow: Tokens.shadowOverhang
    readonly property int column_count: 9
    readonly property int pole: 42
    property bool opened: Computer.opened === "chars"
    width: column_count * pole + 2 * Tokens.space3 + 2 * shadow
    height: Math.min(440, Screen.height - Tokens.panelDimension - 3 * Tokens.sizeSpace) + shadow + Tokens.sizeSpace
    color: "transparent"
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Chars); settle() }
    readonly property int panelHeight: Tokens.panelDimension + (Settings.panelDock ? Tokens.sizeSpace : Tokens.space)
    onPanelHeightChanged: settle()
    function settle() { Frame.size(window, -1, panelHeight) }
    function blur(yes) { Glass.blur(window, yes ? area.shown : Qt.rect(0, 0, 0, 0), Tokens.radiusL, true) }
    function insert(i) { Chars.selection(i); Computer.closeUp() }
    onOpenedChanged: {
        if (opened) {
            end.stop(); Chars.open_up(); searching.text = ""; grid.currentIndex = 0
            Frame.onActivation(window); visible = true; requestActivate(); searching.takeFocus(); blur(true)
        } else { blur(false); end.restart() }
    }
    onActiveChanged: if (!active && opened && visible) Computer.closeUp()
    Timer { id: end; interval: Tokens.durationSmall; onTriggered: { window.visible = false; Chars.closeUp(); Chars.send() } }

    Area {
        id: area
        x: window.shadow; y: window.shadow; width: window.width - 2 * window.shadow; height: window.height - window.shadow - Tokens.sizeSpace
        expanded: window.opened
        onShownChanged: if (window.opened) window.blur(true)
        Field {
            id: searching
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Tokens.space3 }
            character: "searchField"; hint: qsTr("Find an emoji or a character")
            onTextChanged: { Chars.searchField = text; grid.currentIndex = 0; grid.positionViewAtBeginning() }
            onCancelled: Computer.closeUp()
            onConfirmed: window.insert(grid.currentIndex)
            function go(o) { grid.currentIndex = Math.max(0, Math.min(grid.count - 1, grid.currentIndex + o)) }
            input.Keys.onPressed: u => {
                // Left and right move glyphs only when the field is empty or the cursor is at its edge
                const end = input.cursorPosition === input.length
                if (u.key === Qt.Key_Down) go(window.column_count)
                else if (u.key === Qt.Key_Up) go(-window.column_count)
                else if (u.key === Qt.Key_Right && end) go(1)
                else if (u.key === Qt.Key_Left && end && grid.currentIndex > 0) go(-1)
                else if ((u.key === Qt.Key_Tab || u.key === Qt.Key_Backtab) && !text) groups.further(u.key === Qt.Key_Tab ? 1 : -1)
                else return
                u.accepted = true
            }
        }
        GridView {
            id: grid
            anchors { left: parent.left; right: parent.right; top: searching.bottom; bottom: hintLabel.top; leftMargin: Tokens.space3; topMargin: Tokens.space2 }
            cellWidth: window.pole; cellHeight: window.pole
            clip: true; boundsBehavior: Flickable.StopAtBounds; model: Chars; reuseItems: true
            delegate: PushButton {
                id: cell
                required property int index
                required property string character
                required property string label
                required property bool isColorful
                width: window.pole - 2; height: window.pole - 2
                backdrop: "transparent"; hintLabel: label; activeFocusOnTab: false
                chosen: GridView.isCurrentItem; quiet: true
                onTapped: window.insert(index)
                Text { anchors.centerIn: parent; text: cell.character; textFormat: Text.PlainText; color: Tokens.text; font { pixelSize: 24; family: cell.isColorful ? "Noto Color Emoji" : Tokens.fontFamily } }
            }
        }
        TextLabel { visible: grid.count === 0; anchors.centerIn: grid; color: Tokens.text2; text: qsTr("Nothing found") }
        TextLabel { id: hintLabel; anchors { left: parent.left; right: parent.right; bottom: groups.top; leftMargin: Tokens.space4; rightMargin: Tokens.space4; bottomMargin: Tokens.space1 } height: 24; elide: Text.ElideRight; color: Tokens.text2; text: grid.currentItem ? grid.currentItem.label : "" }
        Row {
            id: groups
            anchors { left: parent.left; bottom: parent.bottom; margins: Tokens.space3 }
            readonly property var kinds: [["🕘", qsTr("Recently used")], ["🙂", qsTr("Smileys and people")], ["🌿", qsTr("Animals and nature")], ["🍎", qsTr("Food and drink")], ["🚗", qsTr("Travel and places")], ["⚽", qsTr("Activities")], ["💡", qsTr("Objects")], ["❤️", qsTr("Symbols and flags")], ["§", qsTr("Characters")]]
            function further(o) { let s = Chars.group; do s = (s + o + 9) % 9; while (s === 0 && !Chars.hasLatest); choose(s) }
            function choose(s) { searching.text = ""; Chars.group = s; grid.currentIndex = 0; grid.positionViewAtBeginning() }
            Repeater {
                model: groups.kinds.length
                delegate: PushButton {
                    id: kind
                    required property int index
                    width: window.pole - 2; height: Tokens.sizeControl
                    backdrop: "transparent"; hintLabel: groups.kinds[index][1]; quiet: true; activeFocusOnTab: false
                    enabled: index > 0 || Chars.hasLatest
                    opacity: enabled ? 1 : 0.4
                    chosen: !searching.text && Chars.group === index
                    onTapped: { groups.choose(index); searching.takeFocus() }
                    Text { anchors.centerIn: parent; text: groups.kinds[kind.index][0]; color: Tokens.text; font { pixelSize: 18; family: kind.index === 8 ? Tokens.fontFamily : "Noto Color Emoji" } }
                }
            }
            spacing: 2
        }
    }
}
