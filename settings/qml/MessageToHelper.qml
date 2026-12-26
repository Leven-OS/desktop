// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Computer report for a helper, copies exactly what is shown
Column {
    id: page
    readonly property var drives: Computer.drives.map(d => ({ label: d.main ? qsTr("System and files") : qsTr("Other disk"), value: qsTr("%1 free of %2").arg(d.is_vacant).arg(d.total) }))
    readonly property var problems: Message.withoutLog ? Message.problems.concat([{ label: "", value: qsTr("The system log couldn't be read, so it isn't known whether something went wrong.") }])
        : Message.problems.length > 0 ? Message.problems : [{ label: "", value: qsTr("The system didn't write down any error.") }]
    readonly property var partitions: [
        { label: qsTr("Errors in the last 24 hours"), lines: problems },
        { label: qsTr("Computer"), lines: Computer.hardwareParts.concat(drives) },
        { label: qsTr("System"), lines: Computer.version.concat(Message.status) }]
    function message() { return Message.text(description.text, partitions) }
    spacing: 0
    Component.onCompleted: { Computer.restore(); Message.detect() }

    StatusCard {
        isGreen: false; character: "info"; headline: qsTr("For someone who helps you")
        text: qsTr("Nothing is sent by itself. Look through it, then copy it and send it to whom you want.")
        TextButton { enabled: !Message.isDetecting; text: qsTr("Save"); hintLabel: qsTr("Save the report to Documents"); onTapped: Message.save(page.message()) }
        TextButton { enabled: !Message.isDetecting; main: true; text: readBack.running ? qsTr("Copied") : qsTr("Copy"); hintLabel: qsTr("Copy the report"); onTapped: { Message.copyOver(page.message()); readBack.restart() } }
        Timer { id: readBack; interval: 2000 }
    }
    Notice { text: Message.error; onClosed: Message.closeError() }
    Notice {
        kind: "success"; closable: false
        text: Message.saved ? qsTr("Saved in Documents as “%1”.").arg(Message.saved) : ""
        TextButton { text: qsTr("Show"); hintLabel: qsTr("Show the saved report in Files"); onTapped: Message.revealFile() }
    }
    Group {
        label: qsTr("What is happening?")
        Field { id: description; width: parent.width; hint: qsTr("For example: the printer stopped printing yesterday") }
    }
    Notice { kind: "info"; closable: false; text: Message.isDetecting ? qsTr("Looking for errors…") : "" }
    Repeater {
        model: Message.isDetecting ? 0 : page.partitions.length
        delegate: Group {
            id: partition
            required property int index
            label: page.partitions[index].label
            Repeater {
                model: page.partitions[partition.index].lines.length
                delegate: DetailRow {
                    required property int index
                    readonly property var r: page.partitions[partition.index].lines[index] ?? ({ label: "", value: "" })
                    label: r.label; value: r.value
                }
            }
        }
    }
    Explanation { headline: qsTr("What was left out"); text: qsTr("Your name, the names of files in your folders, network names and addresses are removed. Programs can still write something personal into an error, so look through the list before sending.") }
}
