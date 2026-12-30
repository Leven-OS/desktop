// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import QtCore
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    readonly property var ja: Accounts.ja
    readonly property bool isWorking: Accounts.loaded && Accounts.is_running && ja.path !== undefined

    property string onlineId
    readonly property var onlineAccount: Online.accounts.find(a => a.id === onlineId)
    function openOnline(id) { onlineId = id; cast = "online" }
    // Removed elsewhere
    onOnlineAccountChanged: if (cast === "online" && !onlineAccount) cast = ""
    parts: ({ online: onlineAccount ? onlineAccount.name : "" })

    Loader {
        width: parent.width; visible: active; active: page.cast === "online" && !!page.onlineAccount
        sourceComponent: OnlineAccount { account: page.onlineAccount ?? ({}); accounts: online; onRemoved: page.cast = "" }
    }
    Explanation {
        visible: page.cast === "" && Accounts.loaded && !page.isWorking
        headline: qsTr("Accounts can't be managed here.")
        text: qsTr("The system service AccountsService isn't available. Your account works, but its name, picture and password have to be changed elsewhere.")
    }
    Column {
        visible: page.isWorking && page.cast === ""
        width: parent.width
        Rectangle {
            width: parent.width; height: 112; radius: Tokens.radiusM; color: Tokens.card
            Avatar { id: mine; x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; extent: 80; picture: page.ja.picture ?? ""; name: page.ja.name ?? "" }
            Column {
                anchors { left: mine.right; leftMargin: Tokens.space4; right: action.left; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } spacing: 2
                TextLabel { text: page.ja.name ?? ""; styleName: "headline"; width: parent.width; elide: Text.ElideRight }
                TextLabel { styleName: "male"; text: (page.ja.administrator ? qsTr("Administrator") : qsTr("Standard account")) + ", " + (page.ja.login ?? "") }
            }
            Row {
                id: action
                anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter } spacing: Tokens.space2
                TextButton { enabled: !Accounts.working; text: qsTr("Change picture…"); onTapped: file.open() }
                IconButton { backdrop: Tokens.button; visible: !!page.ja.picture; enabled: !Accounts.working; character: "trash"; hintLabel: qsTr("Remove the picture"); onTapped: Accounts.removePicture(page.ja.path) }
            }
        }
        Notice { text: Accounts.error; onClosed: Accounts.closeError() }
        Notice { kind: "success"; text: Accounts.message; onClosed: Accounts.closeError() }

        Group {
            label: qsTr("Your account")
            CardRow { label: qsTr("Name"); description: page.ja.name ?? ""; TextButton { enabled: !Accounts.working; text: qsTr("Change…"); hintLabel: qsTr("Change the name"); onTapped: name.open_up() } }
            CardRow { label: qsTr("Password"); description: qsTr("For signing in, unlocking the screen and allowing changes."); TextButton { enabled: !Accounts.working; text: qsTr("Change…"); hintLabel: qsTr("Change the password"); onTapped: secret.reveal(page.ja) } }
            SwitcherRow {
                width: page.contentBreadth; enabled: Accounts.canBeAutomatic && !Accounts.working; opacity: Accounts.canBeAutomatic ? 1 : 0.45
                label: qsTr("Sign in without a password"); description: Accounts.canBeAutomatic ? qsTr("The computer starts straight to your desktop. Anyone who turns it on gets to your files.") : qsTr("This sign-in screen can't be set to skip the password.")
                is_on: !!page.ja.automatic; onChange: yes => { if (yes) withoutPassword.open_up(); else Accounts.setAutomatic(page.ja.path, false) }
            }
            CardRow {
                visible: Fingerprint.hasReader
                label: qsTr("Fingerprint sign-in")
                description: Fingerprint.enrolling ? Fingerprint.status : Fingerprint.enrolled.length ? qsTr("Saved fingerprints: %1").arg(Fingerprint.enrolled.length) : qsTr("Sign in and unlock with your finger.")
                TextButton { visible: !Fingerprint.enrolling; text: qsTr("Add fingerprint…"); onTapped: Fingerprint.enroll() }
                TextButton { visible: Fingerprint.enrolling; text: qsTr("Cancel"); onTapped: Fingerprint.cancelEnroll() }
                IconButton { visible: !Fingerprint.enrolling && Fingerprint.enrolled.length > 0; character: "trash"; hintLabel: qsTr("Remove saved fingerprints"); onTapped: Fingerprint.clearAll() }
            }
            Notice { text: Fingerprint.error; onClosed: Fingerprint.closeError() }
        }
        HelloGroup { breadth: page.contentBreadth }
        OnlineAccounts { id: online; onOpened: id => page.openOnline(id) }
        Group {
            label: qsTr("Other people")
            Repeater {
                model: Accounts.others.length
                delegate: Item {
                    id: person
                    required property int index
                    readonly property var details: Accounts.others[index] ?? ({})
                    width: page.contentBreadth; height: 64
                    Avatar { id: tvar; x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; extent: 36; picture: person.details.picture ?? ""; name: person.details.name ?? "" }
                    Column {
                        anchors { left: tvar.right; leftMargin: Tokens.space3; right: options.left; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } spacing: 2
                        TextLabel { styleName: "emphasis"; text: person.details.name ?? ""; width: parent.width; elide: Text.ElideRight }
                        TextLabel { styleName: "male"; text: person.details.login ?? "" }
                    }
                    Row {
                        id: options
                        anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter } spacing: Tokens.space2
                        Switching {
                            enabled: !Accounts.working
                            options: [["regular", qsTr("Standard")], ["administrator", qsTr("Administrator")]]; value: person.details.administrator ? "administrator" : "regular"
                            onChosenCount: h => { if (h === "administrator") promote.reveal(person.details); else Accounts.setAdministrator(person.details.path, false) }
                        }
                        IconButton { enabled: !Accounts.working; character: "key"; hintLabel: qsTr("Set a password for %1").arg(person.details.name ?? ""); onTapped: secret.reveal(person.details) }
                        IconButton { enabled: !Accounts.working; character: "trash"; hintLabel: qsTr("Remove %1").arg(person.details.name ?? ""); onTapped: removeButton.reveal(person.details) }
                    }
                }
            }
            CardRow { label: qsTr("Add a person"); description: qsTr("Everyone has their own files, look and passwords."); TextButton { enabled: !Accounts.working; text: qsTr("Add…"); hintLabel: qsTr("Add a person"); onTapped: fresh.open_up() } }
        }
    }

    FileDialog { id: file; title: qsTr("Choose a picture"); currentFolder: StandardPaths.writableLocation(StandardPaths.PicturesLocation); nameFilters: [qsTr("Pictures") + " (*.jpg *.jpeg *.png *.webp)"]; onAccepted: crop.reveal(selectedFile) }
    PictureCrop { id: crop; onDone: cutout => Accounts.setPicture(page.ja.path, file, cutout) }
    Form {
        id: name
        headline: qsTr("Your name"); confirmButton: qsTr("Save"); canConfirm: nameField.text.trim() !== ""
        text: qsTr("It's shown on the sign-in screen. The name of your folder stays the same.")
        onOpened: { nameField.text = page.ja.name; nameField.takeFocus(); nameField.input.selectAll() }
        onConfirmed: Accounts.setLabel(page.ja.path, nameField.text)
        Field { id: nameField; x: Tokens.space5; width: parent.width - 2 * x; hint: qsTr("Name and surname"); onConfirmed: name.confirm(); onCancelled: name.closeUp() }
    }
    Form {
        id: secret
        property var receiver: ({})
        function reveal(person) { receiver = person; open_up() }
        headline: receiver.path === page.ja.path ? qsTr("New password") : qsTr("New password for %1").arg(receiver.name ?? "")
        text: qsTr("The system will ask for permission before the change.")
        confirmButton: qsTr("Change password"); canConfirm: newField.applies
        onOpened: { newField.clear(); newField.takeFocus() }
        onClosed: Qt.callLater(newField.clear)
        onConfirmed: { Accounts.setPassword(receiver.path, newField.secret); newField.clear() }
        NewPassword { id: newField; x: Tokens.space5; width: parent.width - 2 * x; onConfirmed: secret.confirm(); onCancelled: secret.closeUp() }
    }
    Form {
        id: withoutPassword
        headline: qsTr("Sign in without a password?"); text: qsTr("Anyone who turns the computer on will get to your files, mail and saved passwords. Don't do it on a laptop you carry around.")
        confirmButton: qsTr("Turn on"); onConfirmed: Accounts.setAutomatic(page.ja.path, true)
    }
    Form {
        id: promote
        property var whom: ({})
        function reveal(person) { whom = person; open_up() }
        headline: qsTr("Make %1 an administrator?").arg(whom.name ?? ""); text: qsTr("An administrator can install programs, change the system and get to everyone's files.")
        confirmButton: qsTr("Make administrator"); onConfirmed: Accounts.setAdministrator(whom.path, true)
    }
    Form {
        id: removeButton
        property var whom: ({})
        property bool eraseAfter: false
        function reveal(person) { whom = person; eraseAfter = false; open_up() }
        headline: qsTr("Remove %1?").arg(whom.name ?? "")
        text: eraseAfter ? qsTr("The account and all its files will be deleted for good. This can't be undone.") : qsTr("The person won't be able to sign in any more. Their folder with files stays on the disk.")
        confirmButton: eraseAfter ? qsTr("Remove and delete files") : qsTr("Remove"); dangerous: true
        onConfirmed: Accounts.remove(whom.path, eraseAfter)
        Switching { x: Tokens.space5; options: [["ne", qsTr("Keep files")], ["yes", qsTr("Delete files")]]; value: removeButton.eraseAfter ? "yes" : "ne"; onChosenCount: h => removeButton.eraseAfter = h === "yes" }
    }
    Form {
        id: fresh
        property bool administrator: false
        property bool attempted: false
        property bool custom: false
        readonly property string problem: Accounts.inspectLogin(newLogin.text)
        headline: qsTr("New person"); confirmButton: qsTr("Add"); closeItself: false
        canConfirm: newName.text.trim() !== "" && newLogin.text !== "" && newPassword.applies
        onOpened: { newName.text = ""; newLogin.text = ""; newPassword.clear(); administrator = false; attempted = false; custom = false; newName.takeFocus() }
        onConfirmed: { attempted = true; if (problem) return; Accounts.add(newName.text, newLogin.text, administrator, newPassword.secret); newPassword.clear(); closeUp() }
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: newName; width: parent.width; hint: qsTr("Name and surname"); input.onTextEdited: if (!fresh.custom) newLogin.text = Accounts.suggest(text); onConfirmed: newLogin.takeFocus(); onCancelled: fresh.closeUp() }
            Field { id: newLogin; width: parent.width; hint: qsTr("Name for signing in"); error: text !== "" && fresh.problem !== ""; input.onTextEdited: fresh.custom = true; onConfirmed: newPassword.takeFocus(); onCancelled: fresh.closeUp() }
            TextLabel { width: parent.width; wrapMode: Text.WordWrap; styleName: "male"; color: newLogin.error ? Tokens.error : Tokens.text2; text: newLogin.error ? fresh.problem : qsTr("The folder with files will have this name too. It can't be changed later.") }
            NewPassword { id: newPassword; width: parent.width; onConfirmed: fresh.confirm(); onCancelled: fresh.closeUp() }
            Switching { options: [["regular", qsTr("Standard account")], ["administrator", qsTr("Administrator")]]; value: fresh.administrator ? "administrator" : "regular"; onChosenCount: h => fresh.administrator = h === "administrator" }
        }
    }
}
