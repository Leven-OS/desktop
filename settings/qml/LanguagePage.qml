// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    parts: ({ more: qsTr("More options"), shortcuts: qsTr("Keyboard shortcuts"), editShortcuts: qsTr("Edit keyboard shortcuts") })
    whereToSearch: ({ [qsTr("Repeat a held key")]: "more", [qsTr("Num Lock after starting")]: "more", [qsTr("Caps Lock key")]: "more", [qsTr("Key for special characters")]: "more",
                      [qsTr("Time format")]: "more", [qsTr("Numbers format")]: "more", [qsTr("Currency format")]: "more", [qsTr("Units of measurement")]: "more", [qsTr("Paper size")]: "more",
                      [qsTr("Keyboard shortcuts")]: "shortcuts", [qsTr("Edit keyboard shortcuts")]: "editShortcuts",
                      [qsTr("Run a program with a shortcut")]: "editShortcuts" })
    parentPart: cast === "editShortcuts" ? "more" : ""
    readonly property int moreChanges: Keyboard.typingChanges + Language.separateFormatChanges + Shortcuts.changedCount
    readonly property var typing: Keyboard.typing
    readonly property var languageOffer: Language.languages.map(j => ({ id: j.id, label: j.label, description: j.finished ? j.description : qsTr("will be downloaded") }))
    readonly property var hotkeys: [
        { id: "grp:alt_shift_toggle", label: qsTr("Alt + Shift") }, { id: "grp:win_space_toggle", label: qsTr("Super + Space") }, { id: "grp:ctrl_shift_toggle", label: qsTr("Ctrl + Shift") },
        { id: "grp:caps_toggle", label: qsTr("Caps Lock") }, { id: "grp:ctrl_space_toggle", label: qsTr("Ctrl + Space") }, { id: "", label: qsTr("None") }]

    Column {
        visible: page.cast === ""; width: parent.width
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
            SelectionRow {
                label: qsTr("Clock format"); description: qsTr("Applies to the panel, side panel and desktop clock.")
                entries: [{ id: "24", label: qsTr("24-hour (14:30)") }, { id: "12", label: qsTr("12-hour (2:30 PM)") }]
                picked: Settings.clock12h ? "12" : "24"
                onChosenCount: id => Settings.apply("clock12h", id === "12")
            }
            SelectionRow {
                label: qsTr("First day of week"); description: qsTr("Applies to the calendar in the side panel and the Calendar app.")
                entries: [{ id: "0", label: qsTr("Automatic (by region)") }, { id: "1", label: qsTr("Monday") }, { id: "7", label: qsTr("Sunday") }]
                picked: String(Settings.firstDayOfWeek)
                onChosenCount: id => Settings.apply("firstDayOfWeek", Number(id))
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
            CardRow {
                label: qsTr("Keyboard shortcuts"); description: qsTr("Which keys open and do what."); further: true
                onTapped: page.cast = "shortcuts"
            }
        }
        Group {
            CardRow {
                label: qsTr("More options"); description: qsTr("Held keys, Caps Lock, special characters and separate formats"); further: true
                value: page.moreChanges ? qsTr("Changed: %1").arg(page.moreChanges) : qsTr("Default")
                onTapped: page.cast = "more"
            }
        }
    }
    Column {
        visible: page.cast === "more"; width: parent.width
        Notice { text: Keyboard.error; onClosed: Keyboard.closeError() }
        Group {
            first: true; label: qsTr("Held keys")
            SwitcherRow { width: page.contentBreadth; label: qsTr("Repeat a held key"); is_on: page.typing.repeats; onChange: yes => Keyboard.setTyping("repeats", yes) }
            SliderRow {
                width: page.contentBreadth; enabled: page.typing.repeats; opacity: enabled ? 1 : 0.45; label: qsTr("Wait before repeating")
                sliderBar { least: 200; most: 1000; step: 50; defaults: 600; value: page.typing.delay }
                valueText: qsTr("%1 ms").arg(sliderBar.value)
                onChange: h => Keyboard.setTyping("delay", h)
            }
            SliderRow {
                width: page.contentBreadth; enabled: page.typing.repeats; opacity: enabled ? 1 : 0.45; label: qsTr("Repeat speed")
                sliderBar { least: 5; most: 60; step: 5; defaults: 25; value: page.typing.rate }
                valueText: qsTr("%1 / s").arg(sliderBar.value)
                onChange: h => Keyboard.setTyping("rate", h)
            }
        }
        Group {
            label: qsTr("Keys")
            SelectionRow {
                label: qsTr("Num Lock after starting"); description: qsTr("For keyboards with a number pad.")
                entries: [{ id: "2", label: qsTr("Leave as it is") }, { id: "0", label: qsTr("On") }, { id: "1", label: qsTr("Off") }]
                picked: page.typing.numLock; onChosenCount: id => Keyboard.setTyping("numLock", id)
            }
            SelectionRow {
                enabled: Keyboard.hotkey !== "grp:caps_toggle"
                label: qsTr("Caps Lock key"); description: enabled ? "" : qsTr("It switches the keyboard layout now.")
                entries: [{ id: "", label: qsTr("Caps Lock") }, { id: "ctrl:nocaps", label: qsTr("Another Ctrl") }, { id: "caps:escape", label: qsTr("Escape") }, { id: "caps:none", label: qsTr("Does nothing") }]
                picked: page.typing.caps; onChosenCount: id => Keyboard.setTyping("caps", id)
            }
            SelectionRow {
                label: qsTr("Key for special characters"); description: qsTr("Press it, then two characters: o and c gives ©.")
                entries: [{ id: "", label: qsTr("None") }, { id: "compose:rctrl", label: qsTr("Right Ctrl") }, { id: "compose:menu", label: qsTr("Menu key") }]
                picked: page.typing.compose; onChosenCount: id => Keyboard.setTyping("compose", id)
            }
            SwitcherRow {
                width: page.contentBreadth; visible: Keyboard.picked.length > 1
                label: qsTr("Each window keeps its layout"); is_on: page.typing.perWindow; onChange: yes => Keyboard.setTyping("perWindow", yes)
            }
        }
        Group {
            label: qsTr("Separate formats")
            SelectionRow { label: qsTr("Time format"); enabled: !Language.working && entries.length > 0; entries: page.languageOffer; picked: Language.separateFormats.LC_TIME ?? Language.formats; valueTitle: Language.label(picked); onChosenCount: id => Language.setFormatKey("LC_TIME", id) }
            SelectionRow { label: qsTr("Numbers format"); enabled: !Language.working && entries.length > 0; entries: page.languageOffer; picked: Language.separateFormats.LC_NUMERIC ?? Language.formats; valueTitle: Language.label(picked); onChosenCount: id => Language.setFormatKey("LC_NUMERIC", id) }
            SelectionRow { label: qsTr("Currency format"); enabled: !Language.working && entries.length > 0; entries: page.languageOffer; picked: Language.separateFormats.LC_MONETARY ?? Language.formats; valueTitle: Language.label(picked); onChosenCount: id => Language.setFormatKey("LC_MONETARY", id) }
            SelectionRow { label: qsTr("Units of measurement"); enabled: !Language.working && entries.length > 0; entries: page.languageOffer; picked: Language.separateFormats.LC_MEASUREMENT ?? Language.formats; valueTitle: Language.label(picked); onChosenCount: id => Language.setFormatKey("LC_MEASUREMENT", id) }
            SelectionRow { label: qsTr("Paper size"); enabled: !Language.working && entries.length > 0; entries: page.languageOffer; picked: Language.separateFormats.LC_PAPER ?? Language.formats; valueTitle: Language.label(picked); onChosenCount: id => Language.setFormatKey("LC_PAPER", id) }
        }
        Group {
            label: qsTr("Shortcuts")
            CardRow {
                label: qsTr("Edit keyboard shortcuts"); description: qsTr("Change system shortcuts or add one that starts a program."); further: true
                value: Shortcuts.changedCount ? qsTr("Changed: %1").arg(Shortcuts.changedCount) : qsTr("Default")
                onTapped: page.cast = "editShortcuts"
            }
        }
        KdeLinks {
            links: [
                { id: "kcmspellchecking", label: qsTr("Spell checking"), description: qsTr("Languages and dictionary options.") },
            ]
        }
        Item {
            visible: page.moreChanges > 0; width: parent.width; height: restoreButton.height + Tokens.space3
            TextButton { id: restoreButton; anchors.bottom: parent.bottom; character: "back"; text: qsTr("Restore defaults"); onTapped: { Keyboard.restoreTyping(); Language.resetSeparateFormats(); Shortcuts.resetAll() } }
        }
    }
    Loader { width: parent.width; active: page.cast === "shortcuts"; visible: active; sourceComponent: ShortcutsView { width: page.contentBreadth; editable: false } }
    Loader { width: parent.width; active: page.cast === "editShortcuts"; visible: active; sourceComponent: ShortcutsView { width: page.contentBreadth; editable: true } }
    SelectionList { id: layoutList; headline: qsTr("Add a layout"); entries: Keyboard.allLayouts; onChosenCount: id => Keyboard.add(id) }
}
