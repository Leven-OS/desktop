// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    // Subpage "app:" + id, the Store links to it directly: app/org.mozilla.firefox
    parts: Access.list.reduce((v, a) => { v["app:" + a.id] = a.label; return v }, { standIns: qsTr("Programs from Windows"), permissions: qsTr("What apps may do"), others: qsTr("Apps without limits"), installed: qsTr("Installed apps") })
    whereToSearch: Access.list.reduce((v, a) => { v[a.id] = "app:" + a.id; return v }, { [qsTr("Programs from Windows")]: "standIns", [qsTr("What apps may do")]: "permissions", [qsTr("Installed apps")]: "installed" })
    // An app's page goes back to the list it was opened from
    property string cameFrom: "permissions"
    parentPart: !cast.startsWith("app:") ? cast === "others" ? "permissions" : "" : cameFrom
    onCastChanged: if (cast.startsWith("app:")) Access.reveal(cast.slice(4))
    Loader {
        width: parent.width; active: ["permissions", "others", "installed"].includes(page.cast); visible: active
        sourceComponent: PermissionList {
            width: page.contentBreadth; withoutBounds: page.cast === "others"; everything: page.cast === "installed"
            onReveal: destination => { page.cameFrom = destination === "others" ? "permissions" : page.cast; page.cast = destination }
        }
    }
    Loader { width: parent.width; active: page.cast.startsWith("app:"); visible: active; sourceComponent: SinglePermissions { width: page.contentBreadth } }
    Loader { width: parent.width; active: page.cast === "standIns"; visible: active; sourceComponent: StandIns { width: page.contentBreadth } }
    Column {
        visible: page.cast === ""; width: parent.width
        Group {
            first: true; label: qsTr("Apps")
            CardRow { label: qsTr("Installed apps"); description: qsTr("Everything on this computer, with removing and permissions."); further: true; onTapped: page.cast = "installed" }
        }
        Group {
            label: qsTr("What opens what")
            Notice { text: Defaults.error; onClosed: Defaults.closeError() }
            Repeater {
                model: Defaults.kinds.length
                delegate: SelectionRow {
                    required property int index
                    readonly property var details: Defaults.kinds[index] ?? ({ menu: [] })
                    label: details.label ?? ""; height: 48; enabled: entries.length > 0
                    picked: details.app ?? ""; valueIcon: details.icon ?? ""
                    valueTitle: entries.length === 0 ? qsTr("No app for this is installed") : details.appTitle || qsTr("Not chosen")
                    entries: details.menu; listHeading: qsTr("Open with: %1").arg(label)
                    onChosenCount: id => Defaults.apply(details.id, id)
                }
            }
        }
        Group {
            label: qsTr("Permissions")
            CardRow { label: qsTr("What apps may do"); description: qsTr("Internet, files, camera and more, for each app."); further: true; onTapped: page.cast = "permissions" }
        }
        Group {
            label: qsTr("After signing in")
            Notice { text: AfterStartup.error; onClosed: AfterStartup.closeError() }
            CardRow {
                label: qsTr("Open what was open last time"); description: qsTr("Apps from before you signed out open again. Where each window was is not remembered.")
                Switcher { anchors.verticalCenter: parent.verticalCenter; hintLabel: qsTr("Open what was open last time"); is_on: AfterStartup.restore; onToggled: yes => AfterStartup.restore = yes }
            }
            Repeater {
                model: AfterStartup.list.length
                delegate: CardRow {
                    id: automatically
                    required property int index
                    readonly property var details: AfterStartup.list[index] ?? ({})
                    icon: details.icon || "application-x-executable"; label: details.label ?? ""; description: details.description ?? ""
                    IconButton { visible: !!automatically.details.mine; anchors.verticalCenter: parent.verticalCenter; character: "trash"; hintLabel: qsTr("Remove %1").arg(automatically.label); onTapped: AfterStartup.remove(automatically.details.id) }
                    Switcher { anchors.verticalCenter: parent.verticalCenter; hintLabel: automatically.label; is_on: !!automatically.details.is_on; onToggled: yes => AfterStartup.toggle(automatically.details.id, yes) }
                }
            }
            CardRow {
                label: qsTr("Start an app automatically"); description: AfterStartup.list.length ? qsTr("Every one makes signing in a little slower.") : qsTr("Nothing starts by itself now.")
                TextButton { text: qsTr("Add an app…"); onTapped: { addButton.entries = AfterStartup.menu(); addButton.open_up() } }
            }
        }
        Group {
            label: qsTr("Coming from Windows")
            CardRow { label: qsTr("Programs from Windows"); description: qsTr("What to use here instead of the programs you know."); further: true; onTapped: page.cast = "standIns" }
        }
    }
    SelectionList { id: addButton; headline: qsTr("Start after signing in"); onChosenCount: id => AfterStartup.add(id) }
}
