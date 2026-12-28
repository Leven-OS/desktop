// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page

    component ChoiceRow: SwitcherRow {
        required property string option
        width: page.contentBreadth
        is_on: !!Accessibility.options[option]
        onChange: yes => Accessibility.apply(option, yes)
    }
    component Selection: SelectionRow {
        required property string option
        width: page.contentBreadth
        picked: String(Accessibility.options[option])
        onChosenCount: id => Accessibility.apply(option, Number(id))
    }

    Group {
        first: true; label: qsTr("Seeing")
        CardRow { further: true; label: qsTr("Bigger text and buttons"); onTapped: page.window.page = "screen" }
        CardRow {
            label: qsTr("Magnifier"); description: qsTr("Enlarges the whole screen around the pointer. Also Super with + and −.")
            IconButton { anchors.verticalCenter: parent.verticalCenter; character: "minus"; hintLabel: qsTr("Zoom out"); onTapped: Accessibility.magnifier(-1) }
            IconButton { anchors.verticalCenter: parent.verticalCenter; character: "plus"; hintLabel: qsTr("Zoom in"); onTapped: Accessibility.magnifier(1) }
            TextButton { anchors.verticalCenter: parent.verticalCenter; text: qsTr("Actual size"); onTapped: Accessibility.magnifier(0) }
        }
        Selection {
            option: "filterMode"
            label: qsTr("Color filter"); description: qsTr("Makes colors that look alike easier to tell apart.")
            // Type numbers come from KWin
            entries: [{ id: "-1", label: qsTr("Off") }, { id: "1", label: qsTr("Hard to see green") }, { id: "0", label: qsTr("Hard to see red") }, { id: "2", label: qsTr("Hard to see blue") }, { id: "3", label: qsTr("Shades of gray") }]
        }
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("High contrast"); description: qsTr("Solid backgrounds, stronger text and visible edges.")
            is_on: Settings.contrast; onChange: yes => Settings.apply("contrast", yes)
        }
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Reduce motion"); description: qsTr("Shorter animations, nothing slides.")
            is_on: Settings.reduceMotion; onChange: yes => Settings.apply("reduceMotion", yes)
        }
        ChoiceRow { visible: Accessibility.hasScreenReader; option: "imageReader"; label: qsTr("Screen reader"); description: qsTr("Reads aloud what is on the screen.") }
    }
    Group {
        label: qsTr("Hearing")
        ChoiceRow { option: "monoAudio"; label: qsTr("Mono audio"); description: qsTr("Combines left and right sound into both ears.") }
        SliderRow {
            width: page.contentBreadth
            label: qsTr("Sound balance"); description: qsTr("Shifts sound toward the left or right speaker.")
            sliderBar { least: -100; most: 100; step: 10; defaults: 0; value: Accessibility.options.audioBalance ?? 0 }
            valueText: sliderBar.value === 0 ? qsTr("Center") : sliderBar.value < 0 ? qsTr("Left %1 %").arg(-sliderBar.value) : qsTr("Right %1 %").arg(sliderBar.value)
            onChange: h => Accessibility.apply("audioBalance", h)
        }
        ChoiceRow { option: "visualBell"; label: qsTr("Visual alert instead of sound"); description: qsTr("Flashes the screen when a program beeps.") }
    }
    Group {
        label: qsTr("Pointer")
        Selection { option: "indicator"; label: qsTr("Pointer size"); entries: [{ id: "24", label: qsTr("Normal") }, { id: "36", label: qsTr("Large") }, { id: "48", label: qsTr("Larger") }, { id: "72", label: qsTr("Huge") }] }
        ChoiceRow { option: "find"; label: qsTr("Shake to find the pointer"); description: qsTr("Move the mouse quickly from side to side and the pointer grows for a moment.") }
        ChoiceRow { option: "mouseKeys"; label: qsTr("Move the pointer with the keyboard"); description: qsTr("Uses the number pad. The 5 key clicks.") }
    }
    Group {
        label: qsTr("Typing")
        ChoiceRow { option: "stickyKeys"; label: qsTr("Press shortcuts one key at a time"); description: qsTr("Press Shift, Ctrl or Alt first, let go, then press the other key.") }
        ChoiceRow { option: "slowKeys"; label: qsTr("Ignore short presses"); description: qsTr("A key works only when you hold it for a moment. Helps with shaky hands.") }
        ChoiceRow { option: "bounceKeys"; label: qsTr("Ignore repeated presses"); description: qsTr("Pressing the same key twice in a row by accident counts once.") }
        ChoiceRow { option: "virtualKeyboard"; label: qsTr("On-screen keyboard"); description: qsTr("Shows a keyboard on the screen for touch or mouse typing.") }
    }
}
