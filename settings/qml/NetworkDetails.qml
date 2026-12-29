// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Details of one network; a new address reverts by itself unless confirmed
Column {
    id: specifics
    signal forgetButton()
    readonly property var u: Profile.details
    readonly property var entered: ({ manual: manual, address: address.text, mask: mask.text, gateway: gateway.text, dns: dns.text })
    property bool manual: false
    property bool attempted: false
    readonly property var errors: attempted ? Profile.checkNow(entered) : ({})
    readonly property bool changed: manual !== !!u.manual || dns.text !== (u.dns ?? "") || manual && (address.text !== u.address || mask.text !== u.mask || gateway.text !== u.gateway)
    function load() {
        manual = !!u.manual; dns.text = u.dns ?? ""; attempted = false
        // Switching to manual starts with the current values
        address.text = u.address || u.currentAddress || ""; mask.text = u.address ? u.mask : u.currentMask || "255.255.255.0"; gateway.text = u.address ? u.gateway : u.currentGateway || ""
    }
    Component.onCompleted: { Profile.hidePassword(); load() }
    Connections { target: Profile; function onAttemptChanged() { if (Profile.attempt === "nothing") Qt.callLater(specifics.load) } }

    Notice { text: Profile.error; onClosed: Profile.closeError() }
    Notice {
        text: Profile.attempt === "isTrying" ? qsTr("Trying the new address…") : Profile.attempt === "reverting" ? qsTr("Restoring the previous settings…") : Profile.attempt === "waiting" ? qsTr("Does the internet work? Otherwise the previous settings return in %1 s.").arg(Profile.remaining) : ""
        kind: Profile.attempt === "waiting" ? "warning" : "info"; closable: false
        TextButton { visible: Profile.attempt === "waiting"; text: qsTr("Go back"); onTapped: Profile.undo() }
        TextButton { visible: Profile.attempt === "waiting"; main: true; text: qsTr("Keep it"); onTapped: Profile.keep() }
    }
    Group {
        first: true; label: qsTr("Connection")
        SwitcherRow {
            width: parent.width
            label: qsTr("Connect automatically"); description: qsTr("Whenever this network is available.")
            is_on: !!specifics.u.automatic; onChange: yes => Profile.setAutomatic(yes)
        }
        SwitcherRow {
            width: parent.width
            label: qsTr("Metered network"); description: qsTr("Saves data, for example on a phone hotspot. Apps put off large downloads.")
            is_on: !!specifics.u.metered; onChange: yes => Profile.setMetered(yes)
        }
        CardRow {
            visible: !!specifics.u.hasPassword
            label: qsTr("Password"); description: Profile.password !== "" ? Profile.password : qsTr("To tell a visitor.")
            TextButton { text: Profile.password === "" ? qsTr("Show") : qsTr("Hide"); hintLabel: Profile.password === "" ? qsTr("Show the password") : qsTr("Hide the password"); onTapped: Profile.password === "" ? Profile.showPassword() : Profile.hidePassword() }
        }
    }
    Group {
        label: qsTr("Address")
        CardRow {
            label: qsTr("Address of this computer"); description: specifics.manual ? qsTr("You set it yourself, for example for a server.") : qsTr("The router assigns it. Right for almost everyone.")
            Switching { enabled: Profile.attempt === "nothing"; options: [["auto", qsTr("Automatic")], ["manual", qsTr("Manual")]]; value: specifics.manual ? "manual" : "auto"; onChosenCount: h => specifics.manual = h === "manual" }
        }
        Column {
            width: parent.width
            enabled: Profile.attempt === "nothing"
            FieldRow { id: address; visible: specifics.manual; label: qsTr("Address"); hint: "192.168.1.20"; error: specifics.errors.address ?? "" }
            FieldRow { id: mask; visible: specifics.manual; label: qsTr("Mask"); hint: "255.255.255.0"; error: specifics.errors.mask ?? "" }
            FieldRow { id: gateway; visible: specifics.manual; label: qsTr("Gateway"); description: qsTr("Address of the router. Without it the internet won't work."); hint: "192.168.1.1"; error: specifics.errors.gateway ?? "" }
            FieldRow { id: dns; label: qsTr("DNS servers"); description: qsTr("Translate names of websites to addresses. Empty means automatic."); hint: "1.1.1.1, 9.9.9.9"; error: specifics.errors.dns ?? "" }
        }
        Item {
            visible: specifics.changed && Profile.attempt === "nothing"
            width: parent.width; height: Tokens.sizeMenuFooter
            Row {
                anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter }
                spacing: Tokens.space2
                TextButton { text: qsTr("Discard"); onTapped: specifics.load() }
                TextButton {
                    main: true; text: qsTr("Use this address")
                    onTapped: { specifics.attempted = true; if (Object.keys(specifics.errors).length === 0) Profile.use_it(specifics.entered) }
                }
            }
        }
    }
    Group {
        visible: !!specifics.u.attached
        label: qsTr("In use now")
        Repeater {
            model: specifics.u.attached ? [[qsTr("Address"), specifics.u.currentAddress], [qsTr("IPv6 address"), specifics.u.currentAddress6], [qsTr("Router"), specifics.u.currentGateway], [qsTr("DNS servers"), specifics.u.currentDns], [qsTr("Address of the network card (MAC)"), specifics.u.mac]].filter(r => r[1]) : []
            delegate: DetailRow { required property var modelData; label: modelData[0]; value: modelData[1] }
        }
        Rectangle { width: parent.width; height: 1; color: Tokens.line }
        Item {
            width: parent.width; height: Tokens.sizeMenuFooter
            Row {
                anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter }
                spacing: Tokens.space2
                TextButton { visible: !!specifics.u.attached; text: qsTr("Disconnect"); onTapped: Internet.disconnect(Profile.path) }
                TextButton { text: qsTr("Forget the network"); dangerous: true; onTapped: question.open_up() }
            }
        }
    }
    Form {
        id: question
        headline: qsTr("Forget %1?").arg(specifics.u.label ?? "")
        text: qsTr("The password and settings of this network will be deleted. To connect again, you'll have to enter them.")
        confirmButton: qsTr("Forget"); dangerous: true
        onConfirmed: specifics.forgetButton()
    }
}
