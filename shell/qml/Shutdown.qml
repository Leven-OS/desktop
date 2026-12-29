// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// Power dialog: lock, sleep, log out, restart, shut down
Window {
    id: window
    property var session: null
    property bool shouldReveal: false
    color: "transparent"
    visible: false
    Component.onCompleted: Frame.enqueue(window, Frame.OverlayLayer)
    Connections { target: Computer; function onWantsShutdown() { window.session ? window.open_up() : Computer.shutDownViaKde() } }
    function open_up() { Computer.closeUp(); Frame.onActivation(window); visible = true; shouldReveal = true; appear.restart(); line.children[options.count - 1].forceActiveFocus() }
    function closeUp() { shouldReveal = false; visible = false }
    readonly property var menu: session === null ? [] : [
        { character: "lockscreen", name: qsTr("Lock"), isPossible: true, action: () => Computer.lock() },
        { character: "month", name: qsTr("Sleep"), isPossible: session.canSuspend, action: () => session.suspend() },
        { character: "signOut", name: qsTr("Log out"), isPossible: session.canLogout, action: () => session.signOut() },
        { character: "redo", name: qsTr("Restart"), isPossible: session.canReboot, action: () => session.reboot() },
        { character: "turnOff", name: qsTr("Shut down"), isPossible: session.canShutdown, action: () => session.turnOffNow() }
    ].filter(v => v.isPossible)

    Rectangle { anchors.fill: parent; color: Tokens.shadow; opacity: window.shouldReveal ? 0.6 : 0; Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } } }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: window.closeUp() }
    Appear { id: appear; item: question; shift: slide; from: Tokens.entranceOffset }
    Rectangle {
        id: question
        transform: Translate { id: slide }
        anchors.centerIn: parent
        width: line.width + 2 * Tokens.space6; height: contents.height + 2 * Tokens.space6
        radius: Tokens.radiusL; color: Tokens.raised
        Accessible.role: Accessible.Dialog
        Accessible.name: qsTr("Shut down or log out")
        Keys.onEscapePressed: window.closeUp()
        Keys.onRightPressed: offset(1)
        Keys.onLeftPressed: offset(-1)
        function offset(o) { for (let i = 0; i < options.count; ++i) if (line.children[i].activeFocus) { line.children[(i + o + options.count) % options.count].forceActiveFocus(); return } }
        MouseArea { anchors.fill: parent }
        Column {
            id: contents
            anchors.centerIn: parent; spacing: Tokens.space4
            Column {
                TextLabel { styleName: "headline"; text: qsTr("What should the computer do?") }
                TextLabel { color: Tokens.text2; text: qsTr("Apps with unsaved work will ask you first.") }
            }
            Row {
                id: line
                spacing: Tokens.space2
                Repeater {
                    id: options
                    model: window.menu
                    delegate: PushButton {
                        id: option
                        required property var modelData
                        width: 112; height: 96; backdrop: Tokens.is_active; hintLabel: modelData.name
                        onTapped: { window.closeUp(); modelData.action() }
                        Column {
                            anchors.centerIn: parent; spacing: Tokens.space2
                            Character { anchors.horizontalCenter: parent.horizontalCenter; name: option.modelData.character; extent: 28 }
                            TextLabel { anchors.horizontalCenter: parent.horizontalCenter; text: option.modelData.name }
                        }
                    }
                }
            }
        }
    }
}
