// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Named links to vetted KDE settings modules; hides absent modules and the whole group when empty
Group {
    id: root
    property var links: []
    readonly property var shown: links.filter(l => l.when !== false && Connection.hasKdeModule(l.id))
    visible: shown.length > 0
    label: qsTr("More in KDE settings")
    Repeater {
        model: root.shown.length
        delegate: CardRow {
            required property int index
            readonly property var entry: root.shown[index] ?? ({})
            further: true
            character: "advanced"
            label: entry.label ?? ""
            description: entry.description ?? ""
            onTapped: Connection.openKdeModule(entry.id)
        }
    }
}
