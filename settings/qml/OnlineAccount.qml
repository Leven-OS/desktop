// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// One online account: its drives and removing it
Column {
    id: detail
    required property var account
    // The list row also owns the sign-in window and the sentences
    required property var accounts
    signal removed()
    readonly property var drives: account.drives ?? []

    Notice { text: Online.problem ? detail.accounts.problemText(Online.problem) : ""; onClosed: Online.closeError() }
    Group {
        visible: !!detail.account.problem
        first: true
        CardRow {
            id: warning
            readonly property bool password: detail.account.problem === "wrong_password"
            character: "warnings"
            label: password ? qsTr("The password on the server has changed") : detail.accounts.problemText(detail.account.problem)
            description: password ? qsTr("The drives stay disconnected until you sign in again.") : ""
            TextButton { main: true; enabled: !Online.working; text: warning.password ? qsTr("Sign in again") : qsTr("Try again"); onTapped: warning.password ? detail.accounts.signIn(detail.account.network || detail.account.address, detail.account.user) : Online.reconnect(detail.account.id) }
        }
    }
    Group {
        visible: detail.drives.length > 0
        label: qsTr("Drives"); first: !detail.account.problem
        Repeater {
            model: detail.drives.length
            delegate: SwitcherRow {
                required property int index
                readonly property var drive: detail.drives[index] ?? ({})
                enabled: !Online.working
                character: "disk"; label: drive.name ?? ""
                description: drive.on && drive.path && !detail.account.problem ? qsTr("Connected") : qsTr("Disconnected")
                is_on: !!drive.on; onChange: yes => Online.setDrive(detail.account.id, drive.name, yes)
            }
        }
    }
    Group {
        label: qsTr("Server")
        CardRow { label: qsTr("Signed in as %1").arg(detail.account.user ?? ""); description: detail.account.network ? qsTr("By ID %1, through the server's private network (ZeroTier). This computer stays in it until you remove the account.").arg(detail.account.network) : detail.account.address ?? "" }
        CardRow { label: qsTr("Remove the account"); description: qsTr("Disconnects the drives and forgets the password. Nothing is deleted on the server."); TextButton { enabled: !Online.working; text: qsTr("Remove…"); hintLabel: qsTr("Remove the account"); onTapped: ask.open_up() } }
    }
    Form {
        id: ask
        headline: qsTr("Remove %1?").arg(detail.account.name ?? "")
        text: qsTr("The drives will be disconnected and the password forgotten. Nothing is deleted on the server.")
        confirmButton: qsTr("Remove"); dangerous: true
        onConfirmed: { const id = detail.account.id; detail.removed(); Online.remove(id) }
    }
}
