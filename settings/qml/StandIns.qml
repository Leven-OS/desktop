// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import ProgramList
import Design
import SettingsApp.Core
import "qrc:/Design/components/searching.js" as H

// Windows programs and replacements, data in platform/programs/list/ProgramsFromWindows.qml
Column {
    id: standIns
    ProgramsFromWindows { id: list }
    readonly property var groups: list.groups
    readonly property var shown: groups.map(s => ({ label: s.label, programs: s.programs.filter(p => H.matches(p.label + " " + p.instead + " " + (p.words ?? ""), searchField.text)) })).filter(s => s.programs.length > 0)
    spacing: 0

    Field { id: searchField; width: parent.width; character: "searchField"; hint: qsTr("Which program did you use?") }
    Notice { kind: "warning"; closable: false; text: Programs.hasStore ? "" : qsTr("There is no app store on this computer yet, so new programs can't be added from here.") }
    Explanation { visible: standIns.shown.length === 0; headline: qsTr("This program isn't in the list."); text: qsTr("Look on its maker's page for a version for Linux, or whether it works in the browser.") }
    Repeater {
        model: standIns.shown.length
        delegate: Group {
            id: group
            required property int index
            readonly property var details: standIns.shown[index] ?? ({ label: "", programs: [] })
            label: details.label
            Repeater {
                model: group.details.programs.length
                delegate: CardRow {
                    id: line
                    required property int index
                    readonly property var p: group.details.programs[index] ?? ({ label: "", instead: "" })
                    readonly property var names: p.names ?? []
                    readonly property bool je: names.length > 0 && Programs.je(names)
                    label: p.label; description: p.description ?? ""
                    TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "male"; text: line.p.instead }
                    TextButton { visible: !!line.p.web; text: qsTr("Website"); hintLabel: qsTr("Open the website: %1").arg(line.p.label); onTapped: Qt.openUrlExternally(line.p.web) }
                    TextButton { visible: line.je; text: qsTr("Open"); hintLabel: qsTr("Open: %1").arg(line.p.instead); onTapped: Programs.open_up(line.names) }
                    TextButton { visible: !line.je && line.names.length > 0 && Programs.hasStore; text: qsTr("Get"); hintLabel: qsTr("Get: %1").arg(line.p.instead); onTapped: Programs.inStore(line.names[0]) }
                }
            }
        }
    }
}
