// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Group of online accounts with the two steps of adding one
Group {
    id: group
    signal opened(string id)
    label: qsTr("Online accounts")
    visible: Online.available

    function problemText(code) {
        return ({ wrong_password: qsTr("The name or password doesn't match."),
                  unreachable: qsTr("The server can't be reached."),
                  not_this_service: qsTr("There is no ZimaOS server at this address."),
                  too_many: qsTr("Too many attempts. Try again in a while."),
                  bad_input: qsTr("Check what you have typed."),
                  wallet: qsTr("The password couldn't be saved."),
                  mount_failed: qsTr("The drives couldn't be connected."),
                  denied: qsTr("The server didn't allow access to the drives."),
                  zerotier_missing: qsTr("Connecting by ID needs ZeroTier, which isn't installed. Type the server's address."),
                  not_allowed: qsTr("Without the administrator password the computer can't join the server's network."),
                })[code] ?? qsTr("It didn't work. Try again.")
    }
    function accountText(account) {
        const connected = account.drives.filter(d => d.on && d.path).length
        const state = account.problem === "wrong_password" ? qsTr("sign in again")
                    : account.problem ? qsTr("not connected")
                    : qsTr("drives connected: %1").arg(connected)
        return "ZimaOS · " + account.user + " · " + state
    }
    // A Remote ID has 16 characters, an address never looks like that
    function isId(text) { return /^[0-9a-f]{16}$/i.test(text) }
    function add() { Online.closeError(); Online.search(); server.manual = false; server.open_up() }
    function signIn(address, user) { Online.closeError(); signing.address = address; signing.user = user; signing.open_up() }

    Repeater {
        model: Online.accounts.length
        delegate: CardRow {
            required property int index
            readonly property var account: Online.accounts[index] ?? ({ drives: [] })
            character: "disk"; further: true
            label: account.name ?? ""; description: group.accountText(account)
            onTapped: group.opened(account.id)
        }
    }
    CardRow {
        character: "addButton"; label: qsTr("Add an account")
        description: Online.accounts.length ? "" : qsTr("Drives from a ZimaOS server appear in Files.")
        TextButton { text: qsTr("Add…"); hintLabel: qsTr("Add an account"); onTapped: group.add() }
    }

    Form {
        id: server
        property bool manual: false
        readonly property bool typing: manual || !Online.searching && Online.found.length === 0
        headline: qsTr("Add a ZimaOS server")
        text: Online.searching ? qsTr("Searching your network…") : !typing ? qsTr("Choose the server we found in your network.") : manual ? qsTr("Type where the server is.") : qsTr("We found nothing in your network. Is the server on and in the same network?")
        confirmButton: typing ? qsTr("Continue") : ""; canConfirm: typing && typed.text.trim() !== ""
        onOpened: typed.text = ""
        onConfirmed: group.signIn(typed.text.trim(), "")
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Group {
                visible: !server.typing && Online.found.length > 0
                first: true
                Repeater {
                    model: Online.found.length
                    delegate: CardRow {
                        required property int index
                        readonly property var details: Online.found[index] ?? ({})
                        character: "disk"; further: true
                        label: details.name ?? ""; description: details.address ?? ""
                        onTapped: { server.closeUp(); group.signIn(details.address, "") }
                    }
                }
            }
            TextButton { visible: !server.typing; text: qsTr("Type an address or ID…"); onTapped: { server.manual = true; typed.takeFocus() } }
            Field { id: typed; visible: server.typing; width: parent.width; hint: qsTr("Server address or ID"); onConfirmed: server.confirm(); onCancelled: server.closeUp() }
            TextLabel { visible: server.typing; width: parent.width; wrapMode: Text.WordWrap; styleName: "male"; color: Tokens.text2; text: qsTr("An address looks like 192.168.1.20. An ID has 16 characters, you find it in ZimaOS under Settings › Network, and it also works away from home.") }
            TextButton { visible: server.typing && !Online.searching; text: qsTr("Search again"); onTapped: { server.manual = false; Online.search() } }
        }
    }
    Form {
        id: signing
        property string address
        property string user
        readonly property bool byId: group.isId(address)
        headline: qsTr("Sign in to the server")
        text: byId ? qsTr("ID %1. This computer joins your server's private network (ZeroTier) and stays in it until you remove the account; you'll need the administrator password. Sign in with your ZimaOS name and password.").arg(address)
                   : qsTr("%1 · the name and password you have in ZimaOS.").arg(address)
        cancelButton: qsTr("Cancel"); confirmButton: Online.working ? qsTr("Signing in…") : qsTr("Sign in")
        canConfirm: !Online.working && name.text.trim() !== "" && password.text !== ""
        closeItself: false
        onOpened: { name.text = user; password.text = ""; (user ? password : name).takeFocus() }
        onConfirmed: Online.add(address, name.text.trim(), password.text)
        onClosed: Qt.callLater(() => password.text = "")
        Connections { target: Online; function onAdded() { signing.closeUp() } }
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: name; width: parent.width; hint: qsTr("Name"); onConfirmed: password.takeFocus(); onCancelled: signing.closeUp() }
            Field { id: password; width: parent.width; hint: qsTr("Password"); error: Online.problem !== ""; input.echoMode: TextInput.Password; onConfirmed: signing.confirm(); onCancelled: signing.closeUp() }
            TextLabel { width: parent.width; wrapMode: Text.WordWrap; styleName: "male"; color: Online.problem ? Tokens.error : Tokens.text2; text: Online.problem ? group.problemText(Online.problem) : qsTr("The password is kept in this computer's password store.") }
        }
    }
}
