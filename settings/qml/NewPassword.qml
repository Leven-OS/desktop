// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

Column {
    id: newer
    readonly property string secret: first.text
    readonly property bool applies: first.text !== "" && first.text === secondField.text
    signal confirmed()
    signal cancelled()
    function clear() { first.text = ""; secondField.text = ""; first.revealed = false; secondField.revealed = false }
    function takeFocus() { first.takeFocus() }
    spacing: Tokens.space2
    PasswordField { id: first; width: parent.width; hint: qsTr("New password"); onConfirmed: secondField.takeFocus(); onCancelled: newer.cancelled() }
    PasswordField { id: secondField; width: parent.width; hint: qsTr("New password once more"); error: text !== "" && !first.text.startsWith(text); onConfirmed: newer.confirmed(); onCancelled: newer.cancelled() }
    TextLabel {
        width: parent.width; wrapMode: Text.WordWrap; styleName: "male"
        color: secondField.error ? Tokens.error : Tokens.text2
        text: secondField.error ? qsTr("The passwords differ.") : first.text !== "" && first.text.length < 8 ? qsTr("Short passwords are easy to guess. Three or four unrelated words work well.") : qsTr("There's no way to find a forgotten password out, only to set a new one.")
    }
}
