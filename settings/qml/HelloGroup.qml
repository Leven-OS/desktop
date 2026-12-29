// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// PIN instead of the password; absent where the PIN service isn't installed
Column {
    id: hello
    property real breadth
    visible: Hello.installed && Hello.loaded
    width: parent ? parent.width : 0

    Notice { text: Hello.error; onClosed: Hello.closeError() }
    Group {
        label: qsTr("PIN")
        CardRow {
            label: qsTr("Sign-in PIN")
            description: !Hello.chip ? qsTr("This computer has no security chip (TPM 2.0), so a PIN can't be used.")
                : Hello.ready ? qsTr("Set. Your password keeps working.")
                : qsTr("A short code instead of the password, guarded by the computer's security chip. This is experimental.")
            TextButton { visible: Hello.chip; enabled: !Hello.working; text: Hello.ready ? qsTr("Change…") : qsTr("Set up…"); hintLabel: Hello.ready ? qsTr("Change the PIN") : qsTr("Set up a PIN"); onTapped: form.open_up() }
            IconButton { visible: Hello.ready; enabled: !Hello.working; character: "trash"; hintLabel: qsTr("Remove the PIN"); onTapped: removal.open_up() }
        }
        SwitcherRow {
            visible: Hello.ready && Hello.greeter
            width: hello.breadth; enabled: !Hello.working
            label: qsTr("Sign in with a PIN"); description: qsTr("Saved passwords stay locked until you type the password.")
            is_on: Hello.signIn; onChange: yes => Hello.setUse("signin", yes)
        }
        SwitcherRow {
            visible: Hello.ready
            width: hello.breadth; enabled: !Hello.working
            label: qsTr("Unlock the screen with a PIN"); description: qsTr("For everyone on this computer who has one.")
            is_on: Hello.unlock; onChange: yes => Hello.setUse("unlock", yes)
        }
        SwitcherRow {
            visible: Hello.ready
            width: hello.breadth; enabled: !Hello.working
            label: qsTr("Allow changes with a PIN"); description: qsTr("When the system asks for an administrator's permission.")
            is_on: Hello.admin; onChange: yes => Hello.setUse("admin", yes)
        }
    }

    Form {
        id: form
        readonly property bool fits: fresh.text.length >= Hello.shortest && fresh.text === again.text
        function send() { if (!canConfirm) return; Hello.save(old.text, fresh.text); closeUp() }
        headline: Hello.hasPin ? qsTr("New PIN") : qsTr("Set up a PIN")
        text: qsTr("At least %1 characters. After a few wrong tries the PIN stops for a while; the password still works.").arg(Hello.shortest)
        confirmButton: qsTr("Save"); closeItself: false
        canConfirm: fits && (!Hello.hasPin || old.text !== "")
        onOpened: { old.text = ""; fresh.text = ""; again.text = ""; (Hello.hasPin ? old : fresh).takeFocus() }
        onClosed: Qt.callLater(() => { old.text = ""; fresh.text = ""; again.text = "" })
        onConfirmed: send()
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            PasswordField { id: old; visible: Hello.hasPin; width: parent.width; hint: qsTr("Current PIN"); onConfirmed: fresh.takeFocus(); onCancelled: form.closeUp() }
            PasswordField { id: fresh; width: parent.width; hint: qsTr("New PIN"); onConfirmed: again.takeFocus(); onCancelled: form.closeUp() }
            PasswordField { id: again; width: parent.width; hint: qsTr("New PIN again"); error: text.length >= fresh.text.length && text !== "" && text !== fresh.text; onConfirmed: form.confirm(); onCancelled: form.closeUp() }
        }
    }
    Form {
        id: removal
        headline: qsTr("Remove the PIN?"); text: qsTr("You will use your password again. The system will ask for it now.")
        confirmButton: qsTr("Remove"); dangerous: true
        onConfirmed: Hello.removePin()
    }
}
