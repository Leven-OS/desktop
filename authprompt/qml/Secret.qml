// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

// Admin password prompt; closes only by Cancel or Esc, clicking outside does nothing
Window {
    id: window
    required property var request
    readonly property var who: request.people[request.chosenOne] ?? ({ name: "", picture: "", ja: true })
    property bool detailed: false
    color: "transparent"
    title: qsTr("Permission needed")
    Component.onCompleted: secret.takeFocus()
    function send() { if (confirmButton.enabled) window.request.respond(secret.text) }
    Connections {
        target: window.request
        function onMismatch() { secret.text = ""; secret.takeFocus() }
        function onChosenChanged() { secret.text = ""; secret.takeFocus() }
    }
    Loader { id: caps; source: "qrc:/Design/components/CapsLock.qml" }
    Shortcut { sequence: "Escape"; onActivated: window.request.cancel() }

    QuestionSheet {
        anchors.fill: parent
        opacity: 0
        NumberAnimation on opacity { to: 1; duration: Tokens.durationMedium }
        breadth: 480
        headline: !window.who.ja ? qsTr("An administrator has to allow this") : window.request.pin ? qsTr("Confirm it with your PIN") : qsTr("Confirm it with your password")
        text: window.request.message
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space3
            Row {
                visible: window.request.program !== ""
                spacing: Tokens.space2
                Icon { sourceRef: window.request.icon || "application-x-executable"; extent: 24 }
                TextLabel { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Asked by %1").arg(window.request.program) }
            }
            // Several admins: the user picks whose password they know
            Column {
                width: parent.width; spacing: 2
                Repeater {
                    model: window.request.people.length
                    delegate: PushButton {
                        id: person
                        required property int index
                        readonly property var details: window.request.people[index] ?? ({ name: "" })
                        readonly property bool sam: window.request.people.length === 1
                        width: parent.width; height: 52
                        enabled: !sam && !window.request.verifying; activeFocusOnTab: !sam
                        chosen: !sam && window.request.chosenOne === index
                        hintLabel: details.name
                        Accessible.role: Accessible.RadioButton
                        Accessible.checked: window.request.chosenOne === index
                        onTapped: window.request.chosenOne = index
                        Avatar { id: tvar; x: person.sam ? 0 : Tokens.space2; anchors.verticalCenter: parent.verticalCenter; extent: 36; picture: person.details.picture ?? ""; name: person.details.name }
                        TextLabel { anchors { left: tvar.right; leftMargin: Tokens.space3; right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter } styleName: "emphasis"; text: person.details.name; elide: Text.ElideRight }
                    }
                }
            }
            Row {
                width: parent.width; spacing: Tokens.space2
                PasswordField {
                    id: secret
                    width: parent.width - (keyboard.width > 0 ? keyboard.width + parent.spacing : 0)
                    hint: window.request.pin ? (window.who.ja ? qsTr("Your PIN") : qsTr("PIN of %1").arg(window.who.name)) : window.who.ja ? qsTr("Your password") : qsTr("Password of %1").arg(window.who.name)
                    input.readOnly: window.request.verifying
                    error: window.request.is_bad > 0 && text === ""
                    onConfirmed: window.send()
                    onCancelled: window.request.cancel()
                }
                Loader { id: keyboard; source: "qrc:/Design/components/KeyboardLayout.qml"; width: item && item.visible ? item.width : 0; visible: width > 0 }
            }
            TextLabel {
                readonly property bool isLarge: !!caps.item && caps.item.locked
                visible: text !== ""; width: parent.width; wrapMode: Text.WordWrap
                color: secret.error ? Tokens.error : Tokens.warning
                Accessible.role: Accessible.AlertMessage
                Accessible.name: text
                text: [secret.error ? (window.request.pin ? qsTr("The PIN didn't match. Try again.") : qsTr("The password didn't match. Check the keyboard language and try again.")) : "", isLarge ? qsTr("Caps Lock is on.") : ""].filter(Boolean).join(" ")
            }
            TextLabel { styleName: "male"; color: Tokens.text2; width: parent.width; wrapMode: Text.WordWrap; text: qsTr("Type it only if you just started something yourself. If this came out of nowhere, choose Cancel.") }
            Column {
                visible: window.detailed
                width: parent.width; spacing: 2
                Repeater {
                    model: window.request.specifics
                    delegate: TextLabel { required property var modelData; styleName: "male"; width: parent.width; wrapMode: Text.WrapAnywhere; text: modelData[0] + ": " + modelData[1]; textFormat: Text.PlainText }
                }
            }
            Item { width: 1; height: 1 }
        }
        buttonList: [
            TextButton { visible: window.request.specifics.length > 0; backdrop: "transparent"; text: window.detailed ? qsTr("Hide details") : qsTr("Details"); onTapped: window.detailed = !window.detailed },
            TextButton { visible: window.request.pin; enabled: !window.request.verifying; backdrop: "transparent"; text: qsTr("Use password"); onTapped: { secret.text = ""; window.request.respond(""); secret.takeFocus() } },
            TextButton { text: qsTr("Cancel"); onTapped: window.request.cancel() },
            TextButton { id: confirmButton; main: true; enabled: secret.text !== "" && !window.request.verifying; text: window.request.verifying ? qsTr("Checking…") : qsTr("Allow"); onTapped: window.send() }
        ]
    }
}
