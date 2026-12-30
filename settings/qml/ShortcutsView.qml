// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Main shortcuts list for everyone; editing and custom command shortcuts when editable is true
Column {
    id: root
    property bool editable: false
    width: parent ? parent.width : 0

    Notice { text: Shortcuts.error; onClosed: Shortcuts.closeError() }
    Group {
        first: true; label: qsTr("Main shortcuts")
        Repeater {
            model: Shortcuts.list.length
            delegate: CardRow {
                id: row
                required property int index
                readonly property var entry: Shortcuts.list[index] ?? ({})
                label: entry.label ?? ""
                value: !root.editable ? (entry.key || qsTr("Not set")) : ""
                TextButton {
                    visible: root.editable
                    text: row.entry.key || qsTr("Set…")
                    onTapped: editForm.openFor(row.entry)
                }
                IconButton {
                    visible: root.editable && !!row.entry.changed
                    character: "back"
                    hintLabel: qsTr("Restore default for %1").arg(row.label)
                    onTapped: Shortcuts.resetShortcut(row.entry.id)
                }
            }
        }
    }
    Group {
        visible: root.editable
        label: qsTr("Custom shortcuts")
        Repeater {
            model: Shortcuts.customList.length
            delegate: CardRow {
                id: crow
                required property int index
                readonly property var entry: Shortcuts.customList[index] ?? ({})
                label: entry.name ?? ""
                description: entry.command ?? ""
                value: entry.key || qsTr("Not set")
                IconButton { character: "trash"; hintLabel: qsTr("Remove %1").arg(crow.label); onTapped: Shortcuts.removeCustom(crow.entry.id) }
            }
        }
        CardRow {
            label: qsTr("Run a program with a shortcut")
            description: qsTr("Assign a key combination to launch any app or command.")
            TextButton { text: qsTr("Add shortcut…"); onTapped: customForm.open_up() }
        }
    }
    Item {
        visible: root.editable && Shortcuts.changedCount > 0; width: parent.width; height: resetAllBtn.height + Tokens.space3
        TextButton { id: resetAllBtn; anchors.bottom: parent.bottom; character: "back"; text: qsTr("Restore default shortcuts"); onTapped: Shortcuts.resetAll() }
    }

    Form {
        id: editForm
        property var entry: ({})
        property string collision: Shortcuts.conflict(keyField.text, entry.id ?? "")
        readonly property bool unreadable: keyField.text.trim() !== "" && Shortcuts.understood(keyField.text) === ""
        function openFor(e) { entry = e; keyField.text = e.key ?? ""; headline = e.label ?? ""; open_up(); keyField.takeFocus() }
        text: unreadable ? qsTr("That combination cannot be used. Write it like Ctrl+Alt+T or Meta+G.")
            : collision ? qsTr("Already used by %1. Saving will move it here.").arg(collision) : qsTr("Type a key combination such as Ctrl+Alt+T or Meta+G. Meta is the key with the logo.")
        confirmButton: qsTr("Save"); canConfirm: !unreadable
        onConfirmed: Shortcuts.setShortcut(entry.id, keyField.text)
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: keyField; width: parent.width; hint: qsTr("For example Ctrl+Alt+T"); onConfirmed: editForm.confirm(); onCancelled: editForm.closeUp() }
        }
    }
    Form {
        id: customForm
        headline: qsTr("New custom shortcut")
        readonly property string collision: Shortcuts.conflict(cKey.text, "")
        text: collision ? qsTr("Already used by %1. Saving will move it here.").arg(collision) : qsTr("Choose a name, the command to run and the key combination.")
        confirmButton: qsTr("Add"); canConfirm: cName.text.trim() !== "" && cCmd.text.trim() !== "" && Shortcuts.understood(cKey.text) !== ""
        onOpened: { cName.text = ""; cCmd.text = ""; cKey.text = ""; cName.takeFocus() }
        onConfirmed: Shortcuts.addCustom(cName.text, cCmd.text, cKey.text)
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: cName; width: parent.width; hint: qsTr("Name, for example Terminal"); onConfirmed: cCmd.takeFocus(); onCancelled: customForm.closeUp() }
            Field { id: cCmd; width: parent.width; hint: qsTr("Command, for example konsole"); onConfirmed: cKey.takeFocus(); onCancelled: customForm.closeUp() }
            Field { id: cKey; width: parent.width; hint: qsTr("Shortcut, for example Ctrl+Alt+T"); onConfirmed: if (customForm.canConfirm) customForm.confirm(); onCancelled: customForm.closeUp() }
        }
    }
}
