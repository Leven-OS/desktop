// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    parts: ({ spot: qsTr("What takes up space"), message: qsTr("Report for a helper"), more: qsTr("More options") })
    whereToSearch: ({ [qsTranslate("DiskSpace", "Can be cleaned up")]: "spot", [qsTr("Report for a helper")]: "message", spot: "spot" })
    Loader { width: parent.width; active: page.cast === "message"; visible: active; sourceComponent: MessageToHelper { width: page.contentBreadth } }
    Loader { width: parent.width; active: page.cast === "spot"; visible: active; sourceComponent: DiskSpace { width: page.contentBreadth } }
    Column {
        visible: page.cast === "more"; width: parent.width
        Notice { text: SystemExtras.error; onClosed: SystemExtras.closeError() }
        Group {
            first: true; label: qsTr("Devices and startup")
            SelectionRow {
                width: page.contentBreadth
                label: qsTr("When a drive is plugged in"); description: qsTr("What happens when you plug in a USB stick or memory card.")
                picked: Settings.driveAction
                entries: [{ id: "ask", label: qsTr("Ask what to do") }, { id: "open", label: qsTr("Open in Files") }, { id: "nothing", label: qsTr("Do nothing") }]
                onChosenCount: id => Settings.apply("driveAction", id)
            }
            CardRow {
                visible: SystemExtras.canRebootFirmware
                label: qsTr("Restart into firmware setup (UEFI)"); description: qsTr("Restarts the computer directly into the BIOS / UEFI menu.")
                TextButton { text: qsTr("Restart…"); onTapped: firmwareConfirmation.open_up() }
            }
        }
        Group {
            visible: SystemExtras.thunderbolt.length > 0
            label: qsTr("Thunderbolt devices")
            Repeater {
                model: SystemExtras.thunderbolt.length
                delegate: CardRow {
                    id: tbRow
                    required property int index
                    readonly property var details: SystemExtras.thunderbolt[index] ?? ({})
                    label: details.name ?? ""
                    description: details.status === "authorized" ? qsTr("Allowed") : details.status === "connected" ? qsTr("Waiting for your permission") : details.status === "disconnected" ? qsTr("Not connected") : qsTr("Connecting…")
                    TextButton { visible: tbRow.details.status === "connected"; text: qsTr("Allow"); onTapped: SystemExtras.authorizeThunderbolt(tbRow.details.uid) }
                }
            }
        }
        KdeLinks {
            id: kdeMore
            links: [
                { id: "kcm_desktoppaths", label: qsTr("User folder locations"), description: qsTr("Change where Documents, Downloads and Pictures are stored.") },
            ]
        }
    }
    Column {
        visible: page.cast === ""; width: parent.width
        StatusCard {
            isGreen: false; character: "screen"; headline: Computer.name; text: qsTr("In the network: %1").arg(Computer.networkName)
            TextButton { visible: Computer.canRename; text: qsTr("Rename…"); onTapped: name.open_up() }
        }
        Notice { text: Computer.error; onClosed: Computer.closeError() }

        Group {
            label: qsTr("Hardware")
            Repeater { model: Computer.hardwareParts; delegate: DetailRow { required property var modelData; label: modelData.label; value: modelData.value } }
            SwitcherRow {
                visible: CompressedMemory.available; width: page.contentBreadth; enabled: !CompressedMemory.busy
                character: "grid"; label: qsTr("Compressed memory"); description: qsTr("Fits more open apps into memory. Changing it needs the administrator's password.")
                is_on: CompressedMemory.isOn; onChange: yes => CompressedMemory.set(yes)
            }
        }
        Notice {
            text: CompressedMemory.error === "" ? "" : CompressedMemory.error === "memory" ? qsTr("Too much is open to turn it off. Close some apps and try again.") : qsTr("The change didn't work. Try it again.")
            onClosed: CompressedMemory.closeError()
        }
        Group {
            visible: Computer.drives.length > 0
            label: qsTr("Disk space")
            Repeater {
                model: Computer.drives
                delegate: Item {
                    id: disk
                    required property var modelData
                    readonly property bool filled: modelData.ratio > 0.9
                    width: page.contentBreadth; height: 72
                    Character { x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; name: "disk" }
                    TextLabel { id: diskTitle; x: 54; y: 13; width: parent.width * 0.4; elide: Text.ElideRight; styleName: "emphasis"; text: disk.modelData.main ? qsTr("System and files") : disk.modelData.label }
                    TextLabel { anchors { right: parent.right; rightMargin: Tokens.space4 } y: 13; styleName: "male"; color: disk.filled ? Tokens.warning : Tokens.text2; text: qsTr("%1 free of %2").arg(disk.modelData.is_vacant).arg(disk.modelData.total); font.features: ({ "tnum": 1 }) }
                    Indicator { x: 54; y: 44; width: parent.width - x - Tokens.space4; ratio: disk.modelData.ratio; tint: disk.filled ? Tokens.warning : Tokens.accent }
                }
            }
            CardRow { further: true; character: "graph"; label: qsTr("What takes up space"); description: qsTr("Sizes of your folders, trash and what can be cleaned up."); onTapped: page.cast = "spot" }
        }
        Group {
            label: qsTr("Versions")
            Repeater { model: Computer.version; delegate: DetailRow { required property var modelData; label: modelData.label; value: modelData.value } }
            CardRow { further: true; character: "info"; label: qsTr("Asking for help?"); description: qsTr("A readable report about the computer and its errors, for whoever helps you."); onTapped: page.cast = "message" }
        }
        Group {
            CardRow { further: true; label: qsTr("More options"); description: qsTr("Plugged-in drives, firmware setup and folder locations"); value: Settings.driveAction !== "ask" ? qsTr("Changed: %1").arg(1) : qsTr("Default"); onTapped: page.cast = "more" }
        }
    }

    Form {
        id: name
        headline: qsTr("Name of the computer"); confirmButton: qsTr("Rename"); canConfirm: Computer.forNetwork(pole.text) !== ""
        text: qsTr("Others will see it in the network and over Bluetooth.")
        onOpened: { pole.text = Computer.name; pole.takeFocus(); pole.input.selectAll() }
        onConfirmed: Computer.rename(pole.text)
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: pole; width: parent.width; hint: qsTr("For example Living room PC"); onConfirmed: name.confirm(); onCancelled: name.closeUp() }
            TextLabel { styleName: "male"; text: Computer.forNetwork(pole.text) ? qsTr("In the network: %1").arg(Computer.forNetwork(pole.text)) : qsTr("The name needs at least one letter without accents or a digit.") }
        }
    }
    Form {
        id: firmwareConfirmation
        headline: qsTr("Restart into firmware setup?"); text: qsTr("The computer restarts now. Save your work first.")
        confirmButton: qsTr("Restart"); onConfirmed: SystemExtras.rebootToFirmware()
    }
}
