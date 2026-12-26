// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    Component.onCompleted: Bluetooth.search(true)
    Component.onDestruction: Bluetooth.search(false)

    Explanation {
        visible: Bluetooth.loaded && !Bluetooth.hasAdapter
        headline: Bluetooth.is_running ? qsTr("This computer has no Bluetooth.") : qsTr("Bluetooth isn't available.")
        text: Bluetooth.is_running ? qsTr("If you need it, a small USB adapter helps. It shows up here as soon as you plug it in.") : qsTr("The system service BlueZ isn't running. It's needed to connect headphones, mice and phones.")
    }
    Column {
        visible: Bluetooth.hasAdapter
        width: parent.width
        Group {
            first: true
            Notice { text: Bluetooth.error; onClosed: Bluetooth.closeError() }
            SwitcherRow {
                width: page.contentBreadth
                label: qsTr("Bluetooth"); description: Bluetooth.is_on ? qsTr("Others see this computer as %1.").arg(Bluetooth.name) : qsTr("Turned off")
                is_on: Bluetooth.is_on; onChange: yes => Bluetooth.toggle(yes)
            }
        }
        Group {
            visible: Bluetooth.mine.length > 0
            label: qsTr("Your devices")
            Repeater {
                model: Bluetooth.mine.length
                delegate: CardRow {
                    id: mine
                    required property int index
                    readonly property var details: Bluetooth.mine[index] ?? ({})
                    character: details.character ?? "bluetooth"; label: details.label ?? ""
                    description: details.working ? qsTr("Connecting…") : !details.is_attached ? qsTr("Not connected") : details.battery >= 0 ? qsTr("Connected, battery %1 %").arg(details.battery) : qsTr("Connected")
                    descriptionColor: details.is_attached && details.battery >= 0 && details.battery <= 15 ? Tokens.warning : Tokens.text2
                    TextButton { enabled: !mine.details.working; text: mine.details.is_attached ? qsTr("Disconnect") : qsTr("Connect"); hintLabel: text + " " + mine.label; onTapped: Bluetooth.attach(mine.details.path, !mine.details.is_attached) }
                    IconButton { character: "trash"; hintLabel: qsTr("Forget %1").arg(mine.label); onTapped: forgetButton.reveal(mine.details) }
                }
            }
        }
        Group {
            visible: Bluetooth.is_on
            label: qsTr("Add a device")
            Repeater {
                model: Bluetooth.foundItem.length
                delegate: CardRow {
                    id: newer
                    required property int index
                    readonly property var details: Bluetooth.foundItem[index] ?? ({})
                    clickable: true; prominent: false; height: Tokens.sizeTargetTouch
                    character: details.character ?? "bluetooth"; label: details.label ?? ""
                    onTapped: Bluetooth.pair(details.path)
                    TextLabel { visible: !!newer.details.working; styleName: "male"; text: qsTr("Pairing…") }
                }
            }
            TextLabel {
                visible: Bluetooth.is_on
                x: Tokens.space4; width: page.contentBreadth - 2 * x; height: 56; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap; color: Tokens.text2
                text: Bluetooth.foundItem.length ? qsTr("Can't see your device? Hold its Bluetooth button until the light blinks.") : qsTr("Searching. Put the device in pairing mode, usually by holding its Bluetooth button until the light blinks.")
            }
        }
    }
    Form {
        id: forgetButton
        property var co: ({})
        function reveal(u) { co = u; open_up() }
        headline: qsTr("Forget %1?").arg(co.label ?? ""); text: qsTr("To use it again, you'll have to pair it again.")
        confirmButton: qsTr("Forget"); dangerous: true; onConfirmed: Bluetooth.forget(co.path)
    }
    Form {
        id: pairing
        readonly property var p: Bluetooth.pairing
        property bool is_handled: false
        readonly property string question: p.question
        onQuestionChanged: if (question) { is_handled = false; pin.text = ""; open_up(); if (question === "enter") pin.takeFocus() } else { is_handled = true; closeUp() }
        onClosed: if (!is_handled) { is_handled = true; p.ne() }
        headline: qsTr("Pairing with %1").arg(p.devices ? Bluetooth.label(p.devices) : "")
        text: question === "confirmButton" ? qsTr("Does the device show the same code?") : question === "shouldReveal" ? qsTr("Type this code on the device and press Enter.") : question === "enter" ? qsTr("Type the code the device shows. Older headphones usually have 0000.") : qsTr("Allow this device to connect?")
        confirmButton: question === "confirmButton" ? qsTr("Yes, it's the same") : question === "shouldReveal" ? "" : question === "enter" ? qsTr("Pair") : qsTr("Allow")
        cancelButton: question === "confirmButton" ? qsTr("No") : qsTr("Cancel")
        canConfirm: question !== "enter" || pin.text.trim() !== ""
        closeItself: false
        onConfirmed: { is_handled = true; p.yes(pin.text.trim()) }
        TextLabel { visible: pairing.p.code !== ""; anchors.horizontalCenter: parent.horizontalCenter; text: pairing.p.code.replace(/^(\d{3})(\d{3})$/, "$1 $2"); font.pixelSize: Tokens.fontDisplay; font.weight: Tokens.weightDisplay; font.features: ({ "tnum": 1 }) }
        Field { id: pin; visible: pairing.question === "enter"; x: Tokens.space5; width: parent.width - 2 * x; hint: qsTr("Code"); onConfirmed: pairing.confirm(); onCancelled: pairing.closeUp() }
    }
}
