// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    readonly property var mouse: Mice.mouse
    readonly property var touchpad: Mice.touchpad

    // KWin speed is -1 to 1, here 50 is the middle
    component Speed: SliderRow {
        property bool touch
        property var details
        width: page.contentBreadth
        label: qsTr("Pointer speed")
        sliderBar { step: 5; defaults: 50; value: Math.round(((details.pointerAcceleration ?? 0) + 1) * 50) }
        valueText: qsTr("%1 %").arg(sliderBar.value)
        onChange: h => Mice.apply(touch, "pointerAcceleration", h / 50 - 1)
    }
    component ScrollSpeed: SliderRow {
        property bool touch
        property var details
        visible: details.scrollFactor !== undefined
        width: page.contentBreadth
        label: qsTr("Scrolling speed")
        sliderBar { least: 20; most: 300; step: 10; defaults: 100; value: Math.round((details.scrollFactor ?? 1) * 100) }
        valueText: qsTr("%1 %").arg(sliderBar.value)
        onChange: h => Mice.apply(touch, "scrollFactor", h / 100)
    }
    component ChoiceRow: SwitcherRow {
        property bool touch
        property string propertyValue
        width: page.contentBreadth
        is_on: !!(touch ? page.touchpad : page.mouse)[propertyValue]
        onChange: yes => Mice.apply(touch, propertyValue, yes)
    }

    Explanation {
        visible: Mice.loaded && !page.mouse.name && !page.touchpad.name
        headline: qsTr("No mouse or touchpad is connected.")
        text: qsTr("Plug one in and its settings show up here.")
    }
    Notice { text: Mice.error; onClosed: Mice.closeError() }
    Group {
        visible: !!page.mouse.name
        first: true; label: qsTr("Mouse")
        Speed { details: page.mouse }
        ChoiceRow { label: qsTr("Pointer acceleration"); description: qsTr("A quick move takes the pointer further. Some players turn this off."); propertyValue: "pointerAccelerationProfileAdaptive"; onChange: yes => { if (!yes) Mice.apply(false, "pointerAccelerationProfileFlat", true) } }
        ChoiceRow { label: qsTr("Left-handed mouse"); description: qsTr("Swaps the left and right button."); propertyValue: "leftHanded" }
        ChoiceRow { label: qsTr("Reverse wheel direction"); description: qsTr("The page follows the wheel like on a phone."); propertyValue: "naturalScroll" }
        ScrollSpeed { details: page.mouse }
    }
    Group {
        visible: !!page.touchpad.name
        first: !page.mouse.name; label: qsTr("Touchpad")
        ChoiceRow { touch: true; label: qsTr("Use the touchpad"); propertyValue: "enabled" }
        Column {
            width: parent.width; enabled: !!page.touchpad.enabled; opacity: enabled ? 1 : 0.45
            Speed { touch: true; details: page.touchpad }
            ChoiceRow { touch: true; label: qsTr("Tap to click"); description: qsTr("A tap with two fingers is a right click."); propertyValue: "tapToClick" }
            ChoiceRow { touch: true; label: qsTr("Page follows the fingers"); description: qsTr("Scrolling works like on a phone."); propertyValue: "naturalScroll" }
            ChoiceRow { touch: true; label: qsTr("Ignore while typing"); description: qsTr("The palm won't move the pointer by accident."); propertyValue: "disableWhileTyping" }
            ChoiceRow { touch: true; label: qsTr("Turn off when a mouse is connected"); propertyValue: "disableEventsOnExternalMouse" }
            ScrollSpeed { touch: true; details: page.touchpad }
        }
    }
}
