// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

Column {
    id: proxy
    property string kind: Proxy.kind
    property bool attempted: false
    readonly property var entered: ({ address: address.text, port: port.text, exceptions: exceptions.text, script: script.text })
    readonly property var errors: attempted ? Proxy.checkNow(kind, entered) : ({})
    readonly property bool changed: kind !== Proxy.kind || kind === "manual" && (address.text !== Proxy.details.address || port.text !== Proxy.details.port || exceptions.text !== Proxy.details.exceptions) || kind === "script" && script.text !== Proxy.details.script
    function load() { kind = Proxy.kind; address.text = Proxy.details.address; port.text = Proxy.details.port; exceptions.text = Proxy.details.exceptions; script.text = Proxy.details.script; attempted = false }
    Component.onCompleted: load()
    Group {
        label: qsTr("Proxy")
        Notice { text: Proxy.error; onClosed: Proxy.closeError() }
        CardRow {
            label: qsTr("Proxy server"); description: qsTr("Some companies and schools need it. At home leave it off.")
            Switching {
                options: [["none", qsTr("Off")], ["manual", qsTr("Manual")], ["script", qsTr("From a script")]]; value: proxy.kind
                onChosenCount: h => { proxy.kind = h; proxy.attempted = false; if (h === "none") Proxy.save(h, proxy.entered) }
            }
        }
        FieldRow { id: address; visible: proxy.kind === "manual"; label: qsTr("Server"); hint: "proxy.example.com"; error: proxy.errors.address ?? "" }
        FieldRow { id: port; visible: proxy.kind === "manual"; label: qsTr("Port"); hint: "8080"; error: proxy.errors.port ?? "" }
        FieldRow { id: exceptions; visible: proxy.kind === "manual"; label: qsTr("Don't use for"); description: qsTr("Addresses separated by commas."); hint: "localhost, 192.168.1.0/24"; error: proxy.errors.exceptions ?? "" }
        FieldRow { id: script; visible: proxy.kind === "script"; label: qsTr("Address of the script"); hint: "http://example.com/proxy.pac"; error: proxy.errors.script ?? "" }
        Item {
            visible: proxy.changed && proxy.kind !== "none"
            width: parent.width; height: Tokens.sizeMenuFooter
            Row {
                anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter }
                spacing: Tokens.space2
                TextButton { text: qsTr("Discard"); onTapped: proxy.load() }
                TextButton { main: true; text: qsTr("Use the proxy"); onTapped: { proxy.attempted = true; if (Object.keys(proxy.errors).length === 0) { Proxy.save(proxy.kind, proxy.entered); proxy.load() } } }
            }
        }
        Notice { visible: Proxy.kind !== "none"; kind: "info"; closable: false; text: Proxy.kind === "none" ? "" : Proxy.kind === "script" ? qsTr("Web browsers use the script right away. Programs that don't know scripts connect directly.") : qsTr("Web browsers use the proxy right away, other programs after you sign out and in again.") }
    }
}
