// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

Column {
    id: list
    property bool withoutBounds: false
    // Every installed app, not only those with or without limits
    property bool everything: false
    signal reveal(string destination)
    readonly property var app: Access.list.filter(a => everything || ["flatpak", "windows"].includes(a.kind) !== withoutBounds)
    Component.onCompleted: Access.load()
    Explanation { visible: list.withoutBounds; headline: qsTr("These can't be limited."); text: qsTr("They came with the system or from a downloaded file, and they can do everything you can. Only their notifications can be turned off.") }
    Explanation { visible: !list.everything && !list.withoutBounds && list.app.length === 0; headline: qsTr("No app to limit yet."); text: qsTr("Apps you get in the App Store will show up here.") }
    Group {
        first: true; visible: list.app.length > 0
        Repeater {
            model: list.app.length
            delegate: CardRow {
                required property int index
                readonly property var a: list.app[index] ?? ({})
                icon: a.icon || "application-x-executable"; label: a.label ?? ""; description: a.system ? qsTr("Part of the system") : a.kind === "windows" || a.kind === "wine" ? qsTr("Program for Windows") : ""
                further: true; onTapped: list.reveal("app:" + a.id)
            }
        }
    }
    Group {
        visible: !list.withoutBounds && !list.everything
        CardRow { label: qsTr("Apps without limits"); description: qsTr("Those that came with the system or from a downloaded file."); further: true; onTapped: list.reveal("others") }
    }
}
