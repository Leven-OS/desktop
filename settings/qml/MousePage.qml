// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    readonly property var mouse: Mice.mouse
    readonly property var touchpad: Mice.touchpad
    parts: ({ more: qsTr("More options") })
    whereToSearch: ({ [qsTr("Middle click with both buttons")]: "more", [qsTr("Scroll while holding the middle button")]: "more", [qsTr("Paste with middle click")]: "more", [qsTr("Left-handed touchpad")]: "more",
                      [qsTr("Tap and drag")]: "more", [qsTr("Keep dragging after lifting the finger")]: "more", [qsTr("Scroll along the edge")]: "more" })

    // [touchpad, property, property holding its default]
    readonly property var rare: [[false, "middleEmulation", "middleEmulationEnabledByDefault"], [false, "scrollOnButtonDown", "scrollOnButtonDownEnabledByDefault"],
        [true, "leftHanded", "leftHandedEnabledByDefault"], [true, "tapAndDrag", "tapAndDragEnabledByDefault"], [true, "tapDragLock", "tapDragLockEnabledByDefault"],
        [true, "scrollEdge", "scrollEdgeEnabledByDefault"]]
    readonly property var changedRare: rare.filter(r => {
        const d = r[0] ? touchpad : mouse
        return d[r[2]] !== undefined && !!d[r[1]] !== !!d[r[2]]
    })
    readonly property int changedCount: changedRare.length + (Mice.middleClickPaste ? 0 : 1)
    function restore() {
        for (const r of changedRare) {
            const on = !!(r[0] ? touchpad : mouse)[r[2]]
            if (r[1] === "scrollEdge" && !on) Mice.apply(true, "scrollTwoFinger", true)
            else Mice.apply(r[0], r[1], on)
        }
        if (!Mice.middleClickPaste) Mice.middleClickPaste = true
    }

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

    Column {
        visible: page.cast === ""; width: parent.width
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
                ChoiceRow {
                    touch: true; visible: page.touchpad.supportsClickMethodAreas === true && page.touchpad.supportsClickMethodClickfinger === true
                    label: qsTr("Right click in the bottom corner"); description: qsTr("Otherwise press the touchpad with two fingers."); propertyValue: "clickMethodAreas"
                    onChange: yes => { if (!yes) Mice.apply(true, "clickMethodClickfinger", true) }
                }
                ChoiceRow { touch: true; label: qsTr("Page follows the fingers"); description: qsTr("Scrolling works like on a phone."); propertyValue: "naturalScroll" }
                ChoiceRow { touch: true; label: qsTr("Ignore while typing"); description: qsTr("The palm won't move the pointer by accident."); propertyValue: "disableWhileTyping" }
                ChoiceRow { touch: true; label: qsTr("Turn off when a mouse is connected"); propertyValue: "disableEventsOnExternalMouse" }
                ScrollSpeed { touch: true; details: page.touchpad }
            }
        }
        Group {
            visible: !!page.mouse.name || !!page.touchpad.name
            CardRow {
                label: qsTr("More options"); description: qsTr("Middle click, dragging and scrolling"); further: true
                value: page.changedCount ? qsTr("Changed: %1").arg(page.changedCount) : qsTr("Default")
                onTapped: page.cast = "more"
            }
        }
    }
    Column {
        visible: page.cast === "more"; width: parent.width
        Group {
            visible: !!page.mouse.name
            first: true; label: qsTr("Mouse")
            ChoiceRow { visible: page.mouse.supportsMiddleEmulation === true; label: qsTr("Middle click with both buttons"); description: qsTr("Press left and right at once."); propertyValue: "middleEmulation" }
            ChoiceRow { visible: page.mouse.supportsScrollOnButtonDown === true; label: qsTr("Scroll while holding the middle button"); description: qsTr("Move the mouse to scroll, for mice without a good wheel."); propertyValue: "scrollOnButtonDown" }
            SwitcherRow { width: page.contentBreadth; label: qsTr("Paste with middle click"); description: qsTr("Pastes the last selected text when you click the middle button."); is_on: Mice.middleClickPaste; onChange: yes => Mice.middleClickPaste = yes }
            SliderRow {
                width: page.contentBreadth
                label: qsTr("Double-click speed"); description: qsTr("How quickly two clicks count as a double-click.")
                sliderBar { least: 200; most: 1000; step: 50; defaults: 400; value: Mice.doubleClickInterval }
                valueText: qsTr("%1 ms").arg(sliderBar.value)
                onChange: h => Mice.doubleClickInterval = h
            }
            SwitcherRow { width: page.contentBreadth; label: qsTr("Open files with a single click"); description: qsTr("Instead of double-clicking.") ; is_on: Mice.singleClick; onChange: yes => Mice.singleClick = yes }
        }
        Group {
            visible: !!page.touchpad.name
            first: !page.mouse.name; label: qsTr("Touchpad")
            ChoiceRow { touch: true; visible: page.touchpad.supportsLeftHanded === true; label: qsTr("Left-handed touchpad"); description: qsTr("Swaps the left and right click."); propertyValue: "leftHanded" }
            ChoiceRow { touch: true; visible: (page.touchpad.tapFingerCount ?? 0) > 0; label: qsTr("Tap and drag"); description: qsTr("Tap, then tap again and move to drag."); propertyValue: "tapAndDrag" }
            ChoiceRow { touch: true; visible: (page.touchpad.tapFingerCount ?? 0) > 0; enabled: !!page.touchpad.tapAndDrag; label: qsTr("Keep dragging after lifting the finger"); propertyValue: "tapDragLock" }
            ChoiceRow {
                touch: true; visible: page.touchpad.supportsScrollEdge === true && page.touchpad.supportsScrollTwoFinger === true
                label: qsTr("Scroll along the edge"); description: qsTr("One finger at the right edge instead of two fingers anywhere."); propertyValue: "scrollEdge"
                onChange: yes => { if (!yes) Mice.apply(true, "scrollTwoFinger", true) }
            }
        }
        KdeLinks {
            links: [
                { id: "kcm_tablet", label: qsTr("Drawing tablet"), description: qsTr("Pen pressure, mapping and buttons."), when: Mice.hasTablet },
                { id: "kcm_touchscreen", label: qsTr("Touchscreen"), description: qsTr("Enable or assign to a display."), when: Mice.hasTouchscreen },
                { id: "kcm_gamecontroller", label: qsTr("Game controllers"), description: qsTr("Test buttons and sticks.") },
            ]
        }
        Item {
            visible: page.changedCount > 0; width: parent.width; height: restoreButton.height + Tokens.space3
            TextButton { id: restoreButton; anchors.bottom: parent.bottom; character: "back"; text: qsTr("Restore defaults"); onTapped: page.restore() }
        }
    }
}
