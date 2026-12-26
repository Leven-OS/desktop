// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    Component.onCompleted: Printers.track(true)
    Component.onDestruction: Printers.track(false)

    readonly property var statuses: ({ waiting: qsTr("Ready"), isPrinting: qsTr("Printing"), isStalled: qsTr("Stopped") })
    readonly property var problems: ({ paperApp: qsTr("Out of paper"), jammed: qsTr("Paper is jammed"), cover: qsTr("The cover is open"), tint: qsTr("Out of ink or toner"),
        runningLow: qsTr("Ink or toner is running low"), paperRunningLow: qsTr("Paper is running low"), notResponding: qsTr("Not responding, check that it's turned on") })
    function name(id) { const t = Printers.list.find(t => t.id === id); return t ? t.label : id }
    function extent(b) { return b < 1048576 ? qsTr("%1 kB").arg(Math.max(1, Math.round(b / 1024))) : qsTr("%1 MB").arg((b / 1048576).toLocaleString(Qt.locale(), "f", 1)) }

    Notice { text: Printers.error; onClosed: Printers.closeError() }
    Explanation {
        visible: Printers.loaded && !Printers.list.length
        headline: Printers.is_running ? qsTr("No printer was found.") : qsTr("Printing isn't available.")
        text: Printers.is_running ? qsTr("Turn the printer on and connect it with a cable or to the same network as this computer. It shows up here by itself.") : qsTr("The part of the system that takes care of printing isn't running.")
    }
    Group {
        visible: Printers.list.length > 0
        first: true
        SelectionRow {
            width: page.contentBreadth
            label: qsTr("Print on"); description: qsTr("Apps offer this printer first.")
            picked: Printers.defaults; valueTitle: Printers.defaults ? page.name(Printers.defaults) : qsTr("Not chosen")
            entries: Printers.list.map(t => ({ id: t.id, label: t.label }))
            onChosenCount: id => Printers.setDefault(id)
        }
    }
    Group {
        visible: Printers.list.length > 0
        label: qsTr("Printers")
        Repeater {
            model: Printers.list.length
            delegate: CardRow {
                id: printer
                required property int index
                readonly property var details: Printers.list[index] ?? ({})
                character: "printer"; label: details.label ?? ""
                description: (page.problems[details.problem] ?? page.statuses[details.status] ?? "") + (details.spot ? ", " + details.spot : "")
                descriptionColor: details.problem || details.status === "isStalled" ? Tokens.warning : Tokens.text2
                TextButton { enabled: !Printers.beingTested; text: Printers.beingTested === printer.details.id ? qsTr("Sending…") : qsTr("Print a test page"); hintLabel: text + ", " + printer.label; onTapped: Printers.tryOut(printer.details.id) }
            }
        }
    }
    Group {
        visible: Printers.queue.length > 0
        label: qsTr("Waiting to print")
        Repeater {
            model: Printers.queue.length
            delegate: CardRow {
                id: job
                required property int index
                readonly property var details: Printers.queue[index] ?? ({})
                label: qsTr("Document %1").arg(details.number ?? ""); description: page.name(details.printer ?? "") + ", " + page.extent(details.extent ?? 0)
                TextButton { text: qsTr("Cancel printing"); hintLabel: text + ", " + job.label; onTapped: Printers.cancel(job.details.id) }
            }
        }
    }
}
