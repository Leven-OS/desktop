// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    property bool allItems: false
    property var restoredRecord: ({})
    readonly property int waiting: Updates.waiting - Updates.awaitingApproval
    function when(d) {
        const daysLeft = Math.round((new Date().setHours(0, 0, 0, 0) - new Date(d).setHours(0, 0, 0, 0)) / 86400000), time = d.toLocaleTimeString(Qt.locale(), "H:mm")
        return daysLeft === 0 ? qsTr("today at %1").arg(time) : daysLeft === 1 ? qsTr("yesterday at %1").arg(time) : d.toLocaleDateString(Qt.locale(), Locale.ShortFormat)
    }
    function reason(error) {
        return error === "network" ? qsTr("The app store can't be reached. Check the internet connection.") : error === "spot" ? qsTr("There isn't enough space on the disk for the updates.")
            : error === "missing" ? qsTr("The earlier version is no longer available.") : error ? qsTr("It didn't work. Try it again.") : ""
    }

    function systemReason(d) {
        return d === "spot" ? qsTr("There isn't enough space on the disk for the updates.") : d === "internet" ? qsTr("They couldn't be downloaded. Check the internet connection.")
            : d === "interrupted" ? qsTr("The installation was interrupted. The system stayed as it was, try it again.") : qsTr("It didn't work this time. The system stayed as it was.")
    }
    readonly property var system: SystemUpdate

    // Apps are watched by the Store; without it only the system remains
    StatusCard {
        visible: Programs.hasStore
        isGreen: !(page.system.supported && page.system.status !== "nothing") && Updates.loaded && !Updates.is_running && Updates.waiting === 0 && !isNaN(Updates.checkedAt)
        character: isGreen ? "checkmark" : "downloads"
        headline: !Updates.loaded ? qsTr("Checking…") : Updates.is_running ? qsTr("Apps are being updated") : isNaN(Updates.checkedAt) ? qsTr("Apps not checked yet")
            : page.waiting > 0 ? qsTr("%n app(s) can be updated", "", page.waiting) : Updates.awaitingApproval > 0 ? qsTr("Other apps are up to date") : qsTr("Your apps are up to date")
        text: Updates.is_running ? qsTr("You can keep working.") : isNaN(Updates.checkedAt) ? "" : qsTr("Checked %1").arg(page.when(Updates.checkedAt))
        TextButton { enabled: Updates.loaded && !Updates.isChecking && !Updates.is_running; text: Updates.isChecking ? qsTr("Checking…") : qsTr("Check now"); onTapped: { Updates.checkNow(); SystemUpdate.checkNow() } }
        TextButton { visible: page.waiting > 0 && !Updates.is_running; main: true; text: qsTr("Update now"); onTapped: Updates.runUpdate() }
    }
    Item { visible: Updates.is_running; width: parent.width; height: visible ? 26 : 0; Indicator { anchors.verticalCenter: parent.verticalCenter; ratio: Updates.ratio } }
    Notice { text: page.reason(Updates.error); onClosed: Updates.closeError() }

    Notice { kind: "warning"; text: page.system.wasRolledBack ? qsTr("The last system update didn't work, so the computer returned to the earlier version. Your files and settings are as they were.") : ""; onClosed: SystemUpdate.closeUp() }
    Notice { closable: false; text: page.system.notTransferred ? qsTr("After the return, some passwords and networks are from the time before the update.") : "" }
    Notice { text: page.system.hasFailed ? qsTr("It couldn't be changed. It stays as it was.") : ""; onClosed: SystemUpdate.closeUp() }
    Group {
        visible: page.system.supported
        label: qsTr("System")
        CardRow {
            id: systemRow
            readonly property string status: page.system.status
            label: status === "ready" ? qsTr("The system will update when the computer is next turned on") : status === "downloaded" ? qsTr("System updates are ready")
                : status === "error" ? qsTr("The system couldn't be updated") : status === "nothing" ? qsTr("The system is up to date") : qsTr("Not checked yet")
            description: status === "ready" || status === "downloaded" ? qsTr("It takes a few minutes. If the new version didn't work, the computer returns to this one by itself.")
                : status === "error" ? page.systemReason(page.system.reason) : isNaN(page.system.checkedAt) ? "" : qsTr("Checked %1").arg(page.when(page.system.checkedAt))
            TextButton { visible: !Programs.hasStore && systemRow.status !== "ready"; enabled: !page.system.isChecking; text: qsTr("Check now"); onTapped: SystemUpdate.checkNow() }
            TextButton { visible: systemRow.status === "ready"; enabled: !page.system.working; text: qsTr("Cancel"); onTapped: SystemUpdate.approve(false) }
            TextButton { visible: systemRow.status === "ready"; main: true; text: qsTr("Restart now"); onTapped: SystemUpdate.reboot() }
            TextButton { visible: systemRow.status === "downloaded"; main: true; enabled: !page.system.working; text: qsTr("Update at next start"); onTapped: SystemUpdate.approve(true) }
        }
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Update the system on its own"); description: qsTr("Only while the computer is being turned on, never while you work.")
            is_on: page.system.automatically; onChange: yes => SystemUpdate.setAutomatic(yes)
        }
    }
    Group {
        visible: Programs.hasStore
        label: qsTr("Apps from the store")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Update on their own"); description: qsTr("In the background, never over paid mobile data, on a low battery or during a game.")
            is_on: Updates.automatically; onChange: yes => Updates.setAutomatic(yes)
        }
        CardRow {
            visible: Updates.awaitingApproval > 0
            label: qsTr("%n app(s) want new permissions", "", Updates.awaitingApproval); description: qsTr("The update waits for your consent.")
            TextButton { text: qsTr("Show in the store"); onTapped: Updates.openStore() }
        }
    }
    Group {
        visible: Updates.history.length > 0
        label: qsTr("Recently updated")
        Repeater {
            model: page.allItems ? Updates.history.length : Math.min(5, Updates.history.length)
            delegate: CardRow {
                id: line
                required property int index
                readonly property var h: Updates.history[index] ?? ({})
                icon: h.id ?? ""; label: h.label ?? ""
                description: {
                    const v = h.fromVersion && h.toVersion && h.fromVersion !== h.toVersion ? h.fromVersion + " → " + h.toVersion : h.toVersion ? qsTr("version %1").arg(h.toVersion) : ""
                    return [h.wasRolledBack ? qsTr("Returned to the earlier version") : v, h.when ? page.when(h.when) : ""].filter(x => x).join(", ")
                }
                TextButton {
                    visible: line.h.canRestore === true; enabled: !Updates.is_running
                    text: line.h.isGoingBack ? qsTr("Going back…") : qsTr("Go back…"); hintLabel: text + ", " + line.label
                    onTapped: { page.restoredRecord = line.h; isRollback.open_up() }
                }
            }
        }
        CardRow { visible: !page.allItems && Updates.history.length > 5; label: qsTr("Show older"); clickable: true; onTapped: page.allItems = true }
    }
    Form {
        id: isRollback
        headline: qsTr("Return %1 to the earlier version?").arg(page.restoredRecord.label ?? "")
        text: qsTr("Do this when the app stopped working properly after an update. It stays that way until a newer version comes out. Your files don't change.")
        confirmButton: qsTr("Go back"); onConfirmed: Updates.undo(page.restoredRecord.id)
    }
}
