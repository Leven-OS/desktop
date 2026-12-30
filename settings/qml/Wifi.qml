// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Wi-Fi: switch, nearby networks, password and hidden network
Column {
    id: wifi
    signal specifics(string profile)
    readonly property var site: Internet.site.filter(s => s.status !== "attached")
    property bool allItems: false
    property string passwordFor
    property bool is_bad: false
    function prompt(label, is_bad) { if (site.findIndex(s => s.label === label) >= 4) allItems = true; wifi.is_bad = is_bad; passwordFor = label }
    function hiddenNetwork() { hiddenOne.open_up() }
    function isEncrypted(s) { return s.protection !== "none" && s.protection !== "owe" }
    function click(s) {
        if (s.protection === "company" && !s.profile) enterpriseForm.reveal(s.label)
        else if (s.protection === "former") unavailable.reveal(s)
        else if (s.profile || !isEncrypted(s)) Internet.attach(s.label)
        else prompt(s.label, false)
    }
    Component.onCompleted: Internet.search()
    Timer { interval: 15000; repeat: true; running: wifi.visible && Internet.wifi; onTriggered: Internet.search() }
    Connections { target: Internet; function onWrongPassword(label) { wifi.prompt(label, true) } }

    Explanation { visible: !Internet.hasWifi; headline: qsTr("This computer has no Wi-Fi."); text: qsTr("If it should have, the driver may be missing or the card may be turned off.") }
    Group {
        visible: Internet.hasWifi
        label: qsTr("Wi-Fi")
        toRight: Switcher { enabled: !Internet.wifiDenied; opacity: enabled ? 1 : 0.45; hintLabel: qsTr("Wi-Fi"); is_on: Internet.wifi; onToggled: yes => Internet.toggleWifi(yes) }
        TextLabel { visible: !Internet.wifi || wifi.site.length === 0; x: Tokens.space4; height: Tokens.sizeCardRow; verticalAlignment: Text.AlignVCenter; text: Internet.wifiDenied ? qsTr("Turned off by a switch on the computer.") : !Internet.wifi ? qsTr("Turned off") : Internet.site.length ? qsTr("No other networks nearby.") : qsTr("Looking for networks…"); color: Tokens.text2 }
        Repeater {
            model: Internet.wifi ? wifi.allItems ? wifi.site.length : Math.min(4, wifi.site.length) : 0
            delegate: Column {
                id: network
                required property int index
                readonly property var details: wifi.site[index] ?? ({})
                readonly property string label: details.label ?? ""
                readonly property bool connecting: details.status === "connecting" || Internet.waitingOn !== "" && Internet.waitingOn === details.label
                readonly property bool isAsking: wifi.passwordFor !== "" && wifi.passwordFor === details.label
                width: parent.width
                CardRow {
                    label: network.label
                    description: network.connecting ? qsTr("Connecting…") : network.details.status === "savedLook" ? qsTr("Saved") : wifi.isEncrypted(network.details) ? qsTr("Protected by a password") : qsTr("No password, others in the network may see what you do")
                    underGlyph: "wifi"; character: network.details.strength >= 60 ? "wifi" : network.details.strength >= 30 ? "wifiMedium" : "wifiWeak"
                    IconButton { visible: !!network.details.profile && !network.connecting; character: "advanced"; hintLabel: qsTr("Details of %1").arg(network.label); onTapped: wifi.specifics(network.details.profile) }
                    TextButton { visible: !network.connecting && !network.isAsking; text: qsTr("Connect"); hintLabel: qsTr("Connect to %1").arg(network.label); onTapped: wifi.click(network.details) }
                }
                Loader {
                    active: network.isAsking; visible: active; width: parent.width
                    sourceComponent: Column {
                        spacing: Tokens.space2; bottomPadding: Tokens.space4
                        Component.onCompleted: passwordField.takeFocus()
                        Row {
                            x: 54; width: network.width - x - Tokens.space4; spacing: Tokens.space2
                            PasswordField { id: passwordField; width: parent.width - connectButton.width - cancelButton.width - 2 * parent.spacing; hint: qsTr("Password, at least 8 characters"); error: wifi.is_bad; input.onTextEdited: wifi.is_bad = false; onConfirmed: if (connectButton.enabled) connectButton.tapped(); onCancelled: wifi.passwordFor = "" }
                            TextButton { id: connectButton; main: true; enabled: passwordField.text.length >= 8; text: qsTr("Connect"); onTapped: { const h = passwordField.text; wifi.passwordFor = ""; Internet.attach(network.label, h) } }
                            TextButton { id: cancelButton; backdrop: "transparent"; text: qsTr("Cancel"); onTapped: wifi.passwordFor = "" }
                        }
                        TextLabel { x: 54; width: network.width - x - Tokens.space4; wrapMode: Text.WordWrap; styleName: "male"; color: wifi.is_bad ? Tokens.error : Tokens.text2; text: wifi.is_bad ? qsTr("The password didn't match. Check upper and lower case letters.") : qsTr("You'll find it on the router or ask the owner.") }
                    }
                }
            }
        }
        CardRow { visible: Internet.wifi && !wifi.allItems && wifi.site.length > 4; further: true; character: "searchField"; label: qsTr("Show more networks"); value: qsTr("%n more", "", wifi.site.length - 4); onTapped: wifi.allItems = true }
    }


    Form {
        id: hiddenOne
        property string protection: "secret"
        headline: qsTr("Hidden network")
        confirmButton: qsTr("Connect"); canConfirm: hiddenName.text.trim() !== "" && (protection === "none" || hiddenPassword.text.length >= 8)
        onOpened: { hiddenName.text = ""; hiddenPassword.text = ""; hiddenPassword.revealed = false; hiddenName.takeFocus() }
        onConfirmed: { Internet.connectHidden(hiddenName.text.trim(), protection, hiddenPassword.text); hiddenPassword.text = "" }
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: hiddenName; width: parent.width; hint: qsTr("Exact network name"); onConfirmed: hiddenOne.protection === "none" ? hiddenOne.confirm() : hiddenPassword.takeFocus(); onCancelled: hiddenOne.closeUp() }
            Switching { options: [["secret", qsTr("With password")], ["sae", qsTr("Only WPA3")], ["none", qsTr("No password")]]; value: hiddenOne.protection; onChosenCount: h => hiddenOne.protection = h }
            PasswordField { id: hiddenPassword; visible: hiddenOne.protection !== "none"; width: parent.width; hint: qsTr("Password, at least 8 characters"); onConfirmed: hiddenOne.confirm(); onCancelled: hiddenOne.closeUp() }
        }
    }
    Form {
        id: enterpriseForm
        property string ssid
        property string eap: "peap"
        function reveal(label) { ssid = label; eap = "peap"; entIdentity.text = ""; entPassword.text = ""; entPassword.revealed = false; entAnon.text = ""; entDomain.text = ""; headline = label; open_up(); entIdentity.takeFocus() }
        text: qsTr("Sign in with your company or school account (802.1X / eduroam).")
        confirmButton: qsTr("Connect"); canConfirm: entIdentity.text.trim() !== "" && entPassword.text !== ""
        onConfirmed: { Internet.connectEnterprise(ssid, eap, entIdentity.text.trim(), entPassword.text, entAnon.text, entDomain.text); entPassword.text = "" }
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Switching { options: [["peap", "PEAP"], ["ttls", "TTLS"]]; value: enterpriseForm.eap; onChosenCount: h => enterpriseForm.eap = h }
            Field { id: entIdentity; width: parent.width; hint: qsTr("Username or school e-mail"); onConfirmed: entPassword.takeFocus(); onCancelled: enterpriseForm.closeUp() }
            PasswordField { id: entPassword; width: parent.width; hint: qsTr("Password"); onConfirmed: if (enterpriseForm.canConfirm) enterpriseForm.confirm(); onCancelled: enterpriseForm.closeUp() }
            Field { id: entAnon; width: parent.width; hint: qsTr("Anonymous identity (optional)"); onConfirmed: entDomain.takeFocus(); onCancelled: enterpriseForm.closeUp() }
            Field { id: entDomain; width: parent.width; hint: qsTr("Server domain (optional, e.g. radius.school.cz)"); onConfirmed: if (enterpriseForm.canConfirm) enterpriseForm.confirm(); onCancelled: enterpriseForm.closeUp() }
        }
    }
    Form {
        id: unavailable
        function reveal(s) { headline = s.label; text = qsTr("This network uses outdated protection (WEP) that anyone can break in a few minutes. Ask its owner to switch the router to WPA2 or WPA3."); open_up() }
        cancelButton: qsTr("Close")
    }
}
