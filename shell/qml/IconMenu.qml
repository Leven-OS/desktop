// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// Menu above the panel for a tray icon program or our own; submenus replace the first level
Window {
    id: window
    property string address
    property var level: []
    property int kde: 0
    property int abovePanel: 0
    color: "transparent"
    visible: false
    Component.onCompleted: Frame.enqueue(window, Frame.OverlayLayer)
    Connections { target: RunningJobs; function onMenu(address, entries, x) { window.address = address; window.kde = x; window.level = [entries]; Computer.closeUp(); Frame.onActivation(window); window.visible = true; appear.restart(); column.forceActiveFocus() } }
    function reveal(entries, x) { address = ""; kde = x; level = [entries]; Computer.closeUp(); Frame.onActivation(window); visible = true; appear.restart(); column.forceActiveFocus() }
    function closeUp() { visible = false; level = [] }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: window.closeUp() }
    Rectangle {
        id: card
        transform: Translate { id: slide }
        Appear { id: appear; item: card; shift: slide; from: Tokens.entranceOffset }
        width: 260; height: Math.min(column.height + 12, window.height - window.abovePanel - 16)
        x: Math.max(8, Math.min(window.width - width - 8, window.kde - width / 2)); y: window.height - window.abovePanel - height - 4
        radius: Tokens.radiusM; color: Tokens.overlay; border { width: 1; color: Tokens.margin }
        Flickable {
            anchors { fill: parent; margins: 6 }
            contentHeight: column.height; clip: true; boundsBehavior: Flickable.StopAtBounds
            Column {
                id: column
                width: parent.width; focus: true
                function further(forward) { const p = (window.activeFocusItem || column).nextItemInFocusChain(forward); if (p) p.forceActiveFocus(Qt.TabFocusReason) }
                Keys.onDownPressed: further(true)
                Keys.onUpPressed: further(false)
                Keys.onEscapePressed: window.level.length > 1 ? window.level = window.level.slice(0, -1) : window.closeUp()
                PushButton {
                    visible: window.level.length > 1
                    width: parent.width; height: Tokens.sizeControl; corner: Tokens.radiusS; hintLabel: qsTr("Back")
                    onTapped: window.level = window.level.slice(0, -1)
                    Character { x: 8; anchors.verticalCenter: parent.verticalCenter; name: "toLeft"; extent: 16 }
                    TextLabel { x: 32; anchors.verticalCenter: parent.verticalCenter; text: qsTr("Back"); color: Tokens.text2 }
                }
                Repeater {
                    model: window.level.length ? window.level[window.level.length - 1] : []
                    delegate: Item {
                        id: entry
                        required property var modelData
                        width: column.width; height: modelData.pathLine ? 9 : Tokens.sizeControl
                        Rectangle { visible: entry.modelData.pathLine === true; y: 4; width: parent.width; height: 1; color: Tokens.line }
                        PushButton {
                            visible: !entry.modelData.pathLine
                            anchors.fill: parent; corner: Tokens.radiusS
                            enabled: entry.modelData.is_off !== true; opacity: enabled ? 1 : 0.45
                            hintLabel: entry.modelData.text || ""
                            onTapped: {
                                if (entry.modelData.action) { const co = entry.modelData.action; window.closeUp(); co(); return }
                                if (entry.modelData.kids.length) { window.level = window.level.concat([entry.modelData.kids]); return }
                                const id = entry.modelData.id, a = window.address
                                RunningJobs.selection(a, id, window); window.closeUp()
                            }
                            TextLabel { x: 12; width: parent.width - 44; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideRight; text: entry.modelData.text || "" }
                            Character { readonly property bool further: entry.modelData.kids !== undefined && entry.modelData.kids.length > 0; visible: entry.modelData.isChecked === true || further; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } name: further ? "toRight" : "checkmark"; extent: 16; tint: Tokens.accent }
                        }
                    }
                }
            }
        }
    }
}
