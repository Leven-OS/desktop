// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Dialogs
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    readonly property bool isWorking: Protection.loaded && Protection.is_running

    Explanation {
        visible: Protection.loaded && !Protection.is_running
        headline: qsTr("The firewall isn't running.")
        text: qsTr("Nothing filters connections from the network to this computer. The system service firewalld takes care of it, turn it on or install it. Then this page will show who can connect.")
    }
    Notice { text: Protection.error; onClosed: Protection.closeError() }
    Column {
        visible: page.isWorking
        width: parent.width
        Group {
            first: true; label: Protection.network ? qsTr("Where you are: %1").arg(Protection.network) : qsTr("Where you are")
            Repeater {
                model: [["homeDevice", "home", qsTr("At home"), qsTr("A network of people you trust. Devices at home can find this computer.")], ["outside", "internet", qsTr("In public"), qsTr("Café, school, train. Only what you allow below can get in.")]]
                delegate: CardRow {
                    required property var modelData
                    clickable: true; enabled: !Protection.working
                    pickedOnes: Protection.spot === modelData[0]
                    character: modelData[1]; label: modelData[2]; description: modelData[3]
                    onTapped: { if (pickedOnes) return; if (modelData[0] === "homeDevice") homeDevice.open_up(); else Protection.setSpot(false) }
                    Character { visible: parent.parent.pickedOnes; anchors.verticalCenter: parent.verticalCenter; name: "checkmark"; extent: 18; stroke: 2.2 }
                }
            }
            Notice { kind: "info"; closable: false; text: Protection.spot === "other" ? qsTr("Somebody set special rules for this network (zone %1). They stay until you choose above.").arg(Protection.zone) : "" }
        }
        Group {
            label: qsTr("Who can get in")
            Repeater {
                model: Protection.services.length
                delegate: SwitcherRow {
                    required property int index
                    readonly property var details: Protection.services[index] ?? ({})
                    width: page.contentBreadth; enabled: !Protection.working
                    label: details.label ?? ""; description: details.allowed && !details.persistent ? qsTr("Allowed until the computer restarts.") : details.description ?? ""
                    is_on: !!details.allowed
                    onChange: yes => { if (yes && Protection.spot !== "homeDevice") allow.reveal(details.id, details.label); else Protection.setService(details.id, yes) }
                }
            }
        }
        Group {
            label: qsTr("Advanced: ports")
            CardRow {
                label: qsTr("Open a port"); description: qsTr("When a game or a program tells you to, for example a server for friends.")
                TextButton { text: qsTr("Add a port…"); enabled: !Protection.working; onTapped: port.open_up() }
            }
            Repeater {
                model: Protection.ports.length
                delegate: CardRow {
                    id: portRow
                    required property int index
                    readonly property var details: Protection.ports[index] ?? ({})
                    label: String(details.port ?? "").includes("-") ? qsTr("Ports %1").arg(details.port) : qsTr("Port %1").arg(details.port ?? "")
                    description: String(details.protocol ?? "").toUpperCase() + ", " + (details.persistent ? details.is_running ? qsTr("permanent") : qsTr("from the next start") : qsTr("until restart"))
                    IconButton { character: "trash"; enabled: !Protection.working; hintLabel: qsTr("Close port %1").arg(portRow.details.port ?? ""); onTapped: Protection.removePort(portRow.details.port, portRow.details.protocol) }
                }
            }
            Repeater {
                model: Protection.others.length
                delegate: CardRow {
                    id: foreign
                    required property int index
                    readonly property var details: Protection.others[index] ?? ({})
                    label: details.id ?? ""; description: qsTr("Allowed by the system or another program.")
                    IconButton { character: "trash"; enabled: !Protection.working; hintLabel: qsTr("Block %1").arg(foreign.label); onTapped: block.reveal(foreign.label) }
                }
            }
        }
        Explanation { headline: qsTr("Does somebody need to connect from the internet?"); text: qsTr("Then the port has to be opened on your router too. Its address is usually in the details of your network on the Internet page as Router.") }
    }
    Column {
        width: parent.width
        Group {
            visible: SystemExtras.hasSharing
            label: qsTr("Folders shared with Windows")
            Notice { text: SystemExtras.error; onClosed: SystemExtras.closeError() }
            Repeater {
                model: SystemExtras.shares.length
                delegate: CardRow {
                    id: shareRow
                    required property int index
                    readonly property var details: SystemExtras.shares[index] ?? ({})
                    label: details.name ?? ""; description: qsTr("On the other computer: %1").arg(SystemExtras.address + "\\" + (details.name ?? ""))
                    IconButton { enabled: !SystemExtras.sharingBusy; character: "trash"; hintLabel: qsTr("Stop sharing %1").arg(shareRow.label); onTapped: SystemExtras.removeShare(shareRow.details.name) }
                }
            }
            CardRow {
                label: qsTr("Share a folder"); description: qsTr("Computers on your home network open it with your name %1 and a password you choose.").arg(SystemExtras.user)
                TextButton { enabled: !SystemExtras.sharingBusy; text: qsTr("Share…"); onTapped: sharedFolder.open() }
            }
        }
        KdeLinks {
            links: [
                { id: "kcm_krdpserver", label: qsTr("Remote desktop"), description: qsTr("See and control this computer from another one. Off until you set it up.") },
            ]
        }
    }

    FolderDialog { id: sharedFolder; title: qsTr("Choose a folder to share"); onAccepted: { shareForm.folder = selectedFolder; shareForm.open_up() } }
    Form {
        id: shareForm
        property url folder
        headline: qsTr("Share %1").arg(decodeURIComponent(folder.toString().split("/").pop()))
        text: qsTr("Choose a password that the other computer will ask for. It is used for all your shared folders.")
        confirmButton: qsTr("Share"); canConfirm: sharePassword.text.length >= 4
        onOpened: { sharePassword.text = ""; writable.checked = false; sharePassword.takeFocus() }
        onConfirmed: { SystemExtras.addShare(folder, sharePassword.text, writable.checked); sharePassword.text = "" }
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            PasswordField { id: sharePassword; width: parent.width; hint: qsTr("Password, at least 4 characters"); onConfirmed: if (shareForm.canConfirm) shareForm.confirm(); onCancelled: shareForm.closeUp() }
            SwitcherRow { id: writable; property bool checked; width: parent.width; label: qsTr("Others may change files"); is_on: checked; onChange: yes => checked = yes }
        }
    }

    Form {
        id: homeDevice
        headline: qsTr("Is this your home network?"); text: qsTr("Devices in it will be able to find this computer and use what you share. Don't choose this in a café or at school.")
        confirmButton: qsTr("Yes, I'm at home"); onConfirmed: Protection.setSpot(true)
    }
    Form {
        id: allow
        property string service
        function reveal(id, label) { service = id; headline = qsTr("Allow in public: %1?").arg(label); open_up() }
        text: qsTr("Anyone in the same network will be able to try to connect, even a stranger.")
        confirmButton: qsTr("Allow"); onConfirmed: Protection.setService(service, true)
    }
    Form {
        id: block
        property string service
        function reveal(id) { service = id; headline = qsTr("Block %1?").arg(id); open_up() }
        text: qsTr("Some part of the system may stop working. If you don't know what it is, leave it allowed.")
        confirmButton: qsTr("Block"); dangerous: true; onConfirmed: Protection.setService(service, false)
    }
    Form {
        id: port
        property string protocol: "tcp"
        property bool permanently: false
        property bool attempted: false
        readonly property string problem: Protection.inspectPort(number.text.trim())
        headline: qsTr("Open a port")
        text: Protection.spot === "homeDevice" ? qsTr("Devices in your home network will be able to connect to it.") : qsTr("You're in public: anyone in the same network will be able to connect to it, even a stranger.")
        confirmButton: qsTr("Open"); closeItself: false
        onOpened: { number.text = ""; attempted = false; permanently = false; number.takeFocus() }
        onConfirmed: { attempted = true; if (problem) return; closeUp(); Protection.addPort(number.text.trim(), protocol, permanently) }
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: number; width: parent.width; hint: qsTr("Number or range, for example 25565"); error: port.attempted && port.problem !== ""; onConfirmed: port.confirm(); onCancelled: port.closeUp() }
            TextLabel { visible: port.attempted && port.problem !== ""; width: parent.width; wrapMode: Text.WordWrap; styleName: "male"; color: Tokens.error; text: port.problem }
            Row {
                spacing: Tokens.space2
                Switching { options: [["tcp", "TCP"], ["udp", "UDP"]]; value: port.protocol; onChosenCount: h => port.protocol = h }
                Switching { options: [["ne", qsTr("Until restart")], ["yes", qsTr("Permanently")]]; value: port.permanently ? "yes" : "ne"; onChosenCount: h => port.permanently = h === "yes" }
            }
        }
    }
}
