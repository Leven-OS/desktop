// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    readonly property var languageOffer: Language.languages.map(j => ({ id: j.id, label: j.label, description: j.finished ? j.description : qsTr("will be downloaded") }))
    readonly property var hotkeys: [
        { id: "grp:alt_shift_toggle", label: qsTr("Alt + Shift") }, { id: "grp:win_space_toggle", label: qsTr("Super + Space") }, { id: "grp:ctrl_shift_toggle", label: qsTr("Ctrl + Shift") },
        { id: "grp:caps_toggle", label: qsTr("Caps Lock") }, { id: "grp:ctrl_space_toggle", label: qsTr("Ctrl + Space") }, { id: "", label: qsTr("None") }]

    Group {
        first: true; label: qsTr("Language")
        Notice { text: Language.error; onClosed: Language.closeError() }
        Notice { kind: "info"; closable: false; text: Language.working ? qsTr("Adding the language to the system…") : Language.waitingForSignIn ? qsTr("The change applies after you sign out and in again.") : "" }
        SelectionRow {
            label: qsTr("Language of the system"); description: qsTr("Menus and apps that are translated to it.")
            enabled: !Language.working && entries.length > 0
            entries: page.languageOffer; picked: Language.language; valueTitle: Language.label(Language.language); onChosenCount: id => Language.setLanguage(id)
        }
        SelectionRow {
            label: qsTr("Dates, numbers and currency"); description: Language.demo
            enabled: !Language.working && entries.length > 0
            entries: page.languageOffer; picked: Language.formats; valueTitle: Language.label(Language.formats); onChosenCount: id => Language.setFormats(id)
        }
        CardRow {
            label: qsTr("Sign-in screen"); description: !Language.systemRunning ? qsTr("The system service for languages isn't available.") : Language.systemLanguage === Language.language ? qsTr("Uses the same language.") : qsTr("Uses %1.").arg(Language.label(Language.systemLanguage))
            TextButton { visible: Language.systemRunning && Language.systemLanguage !== Language.language; text: qsTr("Use the same language"); onTapped: Language.setSystem() }
        }
    }
    Group {
        label: qsTr("Keyboard")
        Notice { text: Keyboard.error; onClosed: Keyboard.closeError() }
        Repeater {
            model: Keyboard.picked.length
            delegate: CardRow {
                id: arrangement
                required property int index
                readonly property var details: Keyboard.picked[index] ?? ({})
                character: "keyboard"; label: details.label ?? ""
                description: index === 0 ? qsTr("Used after signing in") : ""
                IconButton { visible: Keyboard.picked.length > 1; enabled: arrangement.index > 0; character: "up"; hintLabel: qsTr("Move %1 up").arg(arrangement.label); onTapped: Keyboard.offset(arrangement.index, -1) }
                IconButton { visible: Keyboard.picked.length > 1; enabled: arrangement.index < Keyboard.picked.length - 1; character: "down"; hintLabel: qsTr("Move %1 down").arg(arrangement.label); onTapped: Keyboard.offset(arrangement.index, 1) }
                IconButton { visible: Keyboard.picked.length > 1; character: "trash"; hintLabel: qsTr("Remove %1").arg(arrangement.label); onTapped: Keyboard.remove(arrangement.index) }
            }
        }
        CardRow {
            label: qsTr("Add a layout"); description: Keyboard.picked.length >= 4 ? qsTr("Four is the most the system can hold at once.") : qsTr("For writing in another language.")
            TextButton { enabled: Keyboard.picked.length < 4 && Keyboard.allLayouts.length > 0; text: qsTr("Add…"); hintLabel: qsTr("Add a layout"); onTapped: layoutList.open_up() }
        }
        SelectionRow {
            visible: Keyboard.picked.length > 1
            label: qsTr("Shortcut for switching"); description: qsTr("Changes to the next layout in the list.")
            entries: page.hotkeys; picked: Keyboard.hotkey; onChosenCount: id => Keyboard.setShortcut(id)
        }
        CardRow {
            label: qsTr("Try it"); description: qsTr("Changes of the keyboard apply right away.")
            Field { width: 280; hint: qsTr("Type something here") }
        }
        CardRow {
            visible: Keyboard.systemRunning
            label: qsTr("Keyboard of the sign-in screen"); description: Keyboard.systemIsSame ? qsTr("Has the same layouts.") : qsTr("Has different layouts. The password could come out differently there.")
            TextButton { visible: !Keyboard.systemIsSame; text: qsTr("Use the same layouts"); onTapped: Keyboard.setSystem() }
        }
    }
    SelectionList { id: layoutList; headline: qsTr("Add a layout"); entries: Keyboard.allLayouts; onChosenCount: id => Keyboard.add(id) }
}
