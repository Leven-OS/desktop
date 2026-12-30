// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    // The KDE library may be missing, then only Do not disturb remains
    Loader { id: loadingResult; source: "NotificationRules.qml" }
    readonly property var rules: loadingResult.item
    readonly property var app: rules ? Notifiers.description(rules.knownApplications) : []

    Group {
        first: true
        SwitcherRow {
            width: page.contentBreadth
            character: "month"; label: qsTr("Do not disturb"); description: qsTr("Notifications wait in the list. Only urgent ones show up.")
            is_on: Settings.doNotDisturb; onChange: yes => Settings.apply("doNotDisturb", yes)
        }
        TimeRange { prefix: "doNotDisturb" }
    }
    Group {
        label: qsTr("At the top of the screen")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Only a thin strip"); description: qsTr("Notifications and progress don't open by themselves. Hold the pointer at the top edge to see them. Alarms always open.")
            is_on: Settings.islandStrip; onChange: yes => Settings.apply("islandStrip", yes)
        }
        SelectionRow {
            width: page.contentBreadth
            label: qsTr("How long a notification stays"); description: qsTr("Then it waits in the list.")
            entries: [3, 6, 10, 15, 30].map(s => ({ id: String(s), label: qsTr("%1 s").arg(s) }))
            picked: String(Settings.notificationTimeout); onChosenCount: id => Settings.apply("notificationTimeout", Number(id))
        }
    }
    Group {
        visible: page.app.length > 0
        label: qsTr("Who may send notifications")
        Repeater {
            model: page.app.length
            delegate: SwitcherRow {
                required property int index
                readonly property var details: page.app[index] ?? ({})
                width: page.contentBreadth
                icon: details.icon || "application-x-executable"; label: details.label ?? ""
                is_on: page.rules.allowed(details.id); onChange: yes => page.rules.apply(details.id, yes)
            }
        }
    }
    Group {
        visible: page.app.length === 0
        label: qsTr("Who may send notifications")
        CardRow { label: qsTr("No app has sent a notification yet."); description: qsTr("Each one shows up here after its first notification.") }
    }
}
