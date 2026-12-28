// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    property string specifics
    function openDetails(profile) { Profile.path = profile; specifics = profile; cast = "network" }
    onCastChanged: if (cast !== "network") { specifics = ""; Profile.path = "" }
    readonly property bool disappeared: specifics !== "" && Profile.details.label === undefined
    onDisappearedChanged: if (disappeared) cast = ""
    Component.onDestruction: Profile.path = ""
    parts: ({ network: Profile.details.label ?? "", vpn: qsTr("VPN"), advanced: qsTr("Advanced") })
    whereToSearch: ({ [qsTr("Add a VPN")]: "vpn", [qsTranslate("ProxySettings", "Proxy server")]: "advanced", [qsTr("Hidden network")]: "advanced" })
    readonly property var wifiNetwork: Internet.site.find(s => s.status === "attached")
    readonly property var cable: Internet.cables.find(k => k.status === "attached")
    readonly property var activeVpn: Vpn.list.find(v => v.status === "isOn")

    Loader { width: parent.width; active: page.cast === "network"; visible: active; sourceComponent: NetworkDetails { onForgetButton: { const p = page.specifics; page.cast = ""; Internet.forget(p) } } }

    Column {
        visible: page.cast === ""
        width: parent.width
        Explanation {
            visible: Internet.loaded && !Internet.is_running
            headline: qsTr("The network can't be managed here.")
            text: qsTr("NetworkManager, the system service that takes care of connections, isn't running. If the internet works, something else manages it.")
        }
        StatusCard {
            id: status
            readonly property var network: page.wifiNetwork ?? page.cable
            visible: Internet.is_running
            isGreen: !!network; character: page.wifiNetwork || !page.cable ? "wifi" : "cable"
            headline: page.wifiNetwork ? page.wifiNetwork.label : page.cable ? qsTr("Network cable") : qsTr("Not connected")
            text: network ? qsTr("Connected") : qsTr("Choose a network below or plug in a cable.")
            TextButton { visible: !!status.network && !!status.network.profile; text: qsTr("Details"); onTapped: page.openDetails(status.network.profile) }
            TextButton { visible: !!status.network && !!status.network.profile; text: qsTr("Disconnect"); onTapped: Internet.disconnect(status.network.profile) }
        }
        Notice { text: Internet.error; onClosed: Internet.closeError() }
        Wifi { id: wifi; visible: Internet.is_running; width: parent.width; onSpecifics: p => page.openDetails(p) }

        Group {
            visible: Internet.is_running
            label: qsTr("Other connections")
            Repeater {
                model: Internet.cables.length
                delegate: CardRow {
                    id: cable
                    required property int index
                    readonly property var details: Internet.cables[index] ?? ({})
                    further: !!details.profile; character: "cable"
                    label: Internet.cables.length > 1 ? qsTr("Cable %1").arg(details.label) : qsTr("Cable")
                    value: ({ attached: qsTr("Connected"), connecting: qsTr("Connecting…"), switchedOff: qsTr("Disconnected"), disconnected: qsTr("No cable is plugged in") })[details.status] ?? ""
                    onTapped: page.openDetails(details.profile)
                    TextButton { visible: cable.details.status === "switchedOff"; text: qsTr("Connect"); onTapped: Internet.connectCable(cable.details.devices) }
                }
            }
            CardRow { further: true; character: "shield"; label: qsTr("VPN"); value: page.activeVpn ? qsTr("%1, on").arg(page.activeVpn.label) : Vpn.list.length ? qsTr("Off") : qsTr("Not set up"); onTapped: page.cast = "vpn" }
            CardRow {
                visible: Internet.hasWifi && Internet.wifi
                character: "wifi"; label: qsTr("Wi-Fi hotspot")
                description: Internet.hotspotActive ? qsTr("Sharing internet as %1").arg(Internet.hotspotName) : qsTr("Share this computer's internet over Wi-Fi.")
                TextButton { visible: !Internet.hotspotActive; text: qsTr("Start…"); onTapped: hotspotForm.open_up() }
                TextButton { visible: Internet.hotspotActive; text: qsTr("Stop"); onTapped: Internet.stopHotspot() }
            }
            CardRow { further: true; character: "info"; label: qsTr("Advanced"); description: qsTr("Hidden network, proxy server"); onTapped: page.cast = "advanced" }
        }
    }

    Group {
        visible: page.cast === "vpn"; first: true
        Notice { text: Vpn.error; onClosed: Vpn.closeError() }
        Repeater {
            model: Internet.is_running ? Vpn.list.length : 0
            delegate: CardRow {
                id: vpn
                required property int index
                readonly property var details: Vpn.list[index] ?? ({})
                character: "key"
                label: details.label ?? ""
                description: details.status === "isOn" ? qsTr("%1, on").arg(details.kind) : details.status === "connecting" ? qsTr("Connecting…") : details.kind ?? ""
                IconButton { anchors.verticalCenter: parent.verticalCenter; character: "trash"; hintLabel: qsTr("Remove %1").arg(vpn.label); onTapped: { removeButton.vpn = vpn.details; removeButton.open_up() } }
                Switcher { anchors.verticalCenter: parent.verticalCenter; hintLabel: vpn.label; is_on: vpn.details.status === "isOn" || vpn.details.status === "connecting"; onToggled: yes => Vpn.toggle(vpn.details.profile, yes) }
            }
        }
        CardRow {
            visible: Internet.is_running
            label: qsTr("Add a VPN")
            description: Vpn.canAdd ? qsTr("From the WireGuard (.conf) or OpenVPN (.ovpn) file your company or provider gave you.") : qsTr("Adding from a file needs the program nmcli, which this system doesn't have.")
            TextButton { visible: Vpn.canAdd; enabled: !Vpn.adding; text: Vpn.adding ? qsTr("Adding…") : qsTr("Choose a file…"); onTapped: file.open() }
        }
    }
    Column {
        visible: page.cast === "advanced"
        width: parent.width
        Group {
            visible: Internet.hasWifi && Internet.wifi; first: true
            CardRow {
                character: "wifi"; label: qsTr("Hidden network"); description: qsTr("A network that doesn't announce its name.")
                TextButton { text: qsTr("Connect…"); onTapped: wifi.hiddenNetwork() }
            }
        }
        ProxySettings { width: parent.width }
    }

    FileDialog { id: file; title: qsTr("Choose a VPN file"); nameFilters: [qsTr("VPN configuration") + " (*.conf *.ovpn)"]; onAccepted: Vpn.add(selectedFile) }
    Form {
        id: hotspotForm
        headline: qsTr("Wi-Fi hotspot")
        text: qsTr("Other devices can connect to this computer using the name and password below.")
        confirmButton: qsTr("Start hotspot"); canConfirm: hsName.text.trim() !== "" && hsPass.text.length >= 8
        onOpened: { hsName.text = Internet.hotspotName || "Leven OS"; hsPass.text = Internet.hotspotPassword || ""; hsPass.revealed = false; hsPass.takeFocus() }
        onConfirmed: Internet.startHotspot(hsName.text.trim(), hsPass.text)
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: hsName; width: parent.width; hint: qsTr("Hotspot name"); onConfirmed: hsPass.takeFocus(); onCancelled: hotspotForm.closeUp() }
            PasswordField { id: hsPass; width: parent.width; hint: qsTr("Password, at least 8 characters"); onConfirmed: if (hotspotForm.canConfirm) hotspotForm.confirm(); onCancelled: hotspotForm.closeUp() }
        }
    }
    Form {
        id: removeButton
        property var vpn: ({})
        headline: qsTr("Remove %1?").arg(vpn.label ?? ""); text: qsTr("You'll need its file to add it again.")
        confirmButton: qsTr("Remove"); dangerous: true
        onConfirmed: Vpn.remove(vpn.profile)
    }
}
