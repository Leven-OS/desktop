// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    readonly property var screens: Screens.list

    Repeater {
        model: page.screens.length
        delegate: Column {
            id: single
            required property int index
            readonly property var details: page.screens[index] ?? ({ "label": "", "options": [], "resolution": [], "frequency": [], "isOn": true, "main": true })
            readonly property bool more: page.screens.length > 1
            width: parent.width
            Group {
                first: single.index === 0; label: single.more ? single.details.label : qsTr("Picture")
                SwitcherRow {
                    visible: single.more && !single.details.main; width: page.contentBreadth
                    label: qsTr("Use this display"); is_on: single.details.isOn; onChange: yes => Screens.turn_on(single.details.id, yes)
                }
                SelectionRow {
                    visible: single.details.isOn; width: page.contentBreadth
                    label: qsTr("Resolution"); description: qsTr("Text is sharpest at the recommended one."); picked: single.details.breadth + "x" + single.details.tallness
                    entries: single.details.resolution; onChosenCount: id => Screens.setResolution(single.details.id, id)
                }
                SelectionRow {
                    visible: single.details.isOn; width: page.contentBreadth
                    label: qsTr("Refresh rate"); description: qsTr("Higher makes movement smoother."); picked: single.details.hz ?? ""
                    entries: single.details.frequency; onChosenCount: id => Screens.setFrequency(single.details.id, single.details.frequency.find(f => f.id === id).mhz)
                }
                SelectionRow {
                    visible: single.details.isOn; width: page.contentBreadth
                    label: qsTr("Orientation"); description: qsTr("Rotate the picture for a vertical monitor or projector.")
                    picked: String(single.details.turn ?? 0)
                    entries: [{ id: "0", label: qsTr("Landscape") }, { id: "1", label: qsTr("Portrait (90°)") }, { id: "2", label: qsTr("Landscape (flipped)") }, { id: "3", label: qsTr("Portrait (270°)") }]
                    onChosenCount: id => Screens.setRotation(single.details.id, Number(id))
                }
                SwitcherRow {
                    visible: single.more && !single.details.main && single.details.isOn && single.details.canMirror === true; width: page.contentBreadth
                    label: qsTr("Mirror main display"); description: qsTr("Shows the same picture as %1.").arg(single.details.mainLabel ?? "")
                    is_on: (single.details.mirrorOf ?? "") !== ""
                    onChange: yes => Screens.setMirror(single.details.id, yes ? (single.details.mainUuid ?? "") : "")
                }
                SelectionRow {
                    visible: single.details.isOn && single.details.supportsVrr === true; width: page.contentBreadth
                    label: qsTr("Adaptive sync (VRR)"); description: qsTr("Matches the refresh rate to games to reduce tearing.")
                    picked: String(single.details.vrrPolicy ?? 1)
                    entries: [{ id: "0", label: qsTr("Never") }, { id: "2", label: qsTr("Automatic") }, { id: "1", label: qsTr("Always") }]
                    onChosenCount: id => Screens.setVrrPolicy(single.details.id, Number(id))
                }
                SwitcherRow {
                    visible: single.details.isOn && single.details.supportsHdr === true; width: page.contentBreadth
                    label: qsTr("HDR"); description: qsTr("Wider brightness and color range on supported displays.")
                    is_on: !!single.details.hdr
                    onChange: yes => Screens.setHdr(single.details.id, yes)
                }
                FieldRow {
                    visible: single.details.isOn && single.details.supportsIcc === true; width: page.contentBreadth
                    label: qsTr("Color profile (ICC)"); description: qsTr("Path to an .icc color profile file, empty for default.")
                    text: single.details.iccProfile ?? ""
                    onConfirmed: t => Screens.setIccProfile(single.details.id, t.trim())
                }
                SwitcherRow {
                    visible: single.more && single.details.isOn; width: page.contentBreadth; enabled: !single.details.main
                    label: qsTr("Main display"); description: qsTr("New windows and sign-in appear here."); is_on: single.details.main; onChange: yes => { if (yes) Screens.setMain(single.details.id) }
                }
                SelectionRow {
                    visible: single.more && !single.details.main && single.details.isOn; width: page.contentBreadth
                    label: qsTr("Where it stands"); description: qsTr("Seen from the main display, so the pointer goes the right way."); picked: single.details.spot ?? "toRight"
                    entries: [{ id: "toLeft", label: qsTr("Left") }, { id: "toRight", label: qsTr("Right") }, { id: "onTop", label: qsTr("Above") }, { id: "below", label: qsTr("Below") }]
                    onChosenCount: id => Screens.setSpot(single.details.id, id)
                }
            }
            Group {
                visible: single.details.isOn
                vacant: true
                label: single.more ? qsTr("Size of text and controls: %1").arg(single.details.label) : qsTr("Size of text and controls")
                ScaleOptions { width: parent.width; details: single.details }
            }
        }
    }
    Group {
        visible: Backlight.displays.length > 0
        label: qsTr("Brightness")
        Repeater {
            model: Backlight.displays.length
            delegate: SliderRow {
                id: light
                required property int index
                readonly property var display: Backlight.displays[index] ?? ({ id: "", label: "", percent: 0 })
                width: page.contentBreadth
                character: "sun"; label: Backlight.displays.length > 1 ? display.label : qsTr("This display")
                sliderBar.withoutDefault: true; sliderBar.step: 5; sliderBar.value: display.percent
                valueText: qsTr("%1 %").arg(display.percent)
                onChange: h => Backlight.set(light.display.id, h)
            }
        }
    }
    Group {
        label: qsTr("Colors in the evening")
        SwitcherRow {
            width: page.contentBreadth
            character: "month"; label: qsTr("Night light"); description: qsTr("Warmer colors that are easier on the eyes.")
            is_on: Settings.nightMode; onChange: yes => Settings.apply("nightMode", yes)
        }
        TimeRange { prefix: "night" }
        SliderRow {
            width: page.contentBreadth
            enabled: Settings.nightMode; opacity: enabled ? 1 : 0.45
            label: qsTr("Night light warmth"); description: qsTr("Lower values make the screen warmer.")
            sliderBar { least: 1700; most: 6500; step: 100; defaults: 4000; value: Settings.nightTemperature }
            valueText: qsTr("%1 K").arg(sliderBar.value)
            onChange: h => Settings.apply("nightTemperature", h)
        }
        TextLabel {
            visible: text !== ""
            x: Tokens.space4; width: page.contentBreadth - 2 * x; height: visible ? 48 : 0; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap
            text: page.screens.length === 0 ? qsTr("The display size can't be changed here.") : Screens.error ? qsTr("The size couldn't be changed. Try another one.") : ""
        }
    }

    // A bad resolution can black out the screen, it reverts after this countdown
    property int remaining: 15
    Timer { running: Screens.waiting; interval: 1000; repeat: true; onRunningChanged: if (running) page.remaining = 15; onTriggered: if (--page.remaining <= 0) { question.closeUp(); Screens.undoButton() } }
    readonly property bool waiting: Screens.waiting
    onWaitingChanged: if (waiting) question.reveal(); else question.visible = false
    Dialog {
        id: question
        parent: page.Window.contentItem
        headline: qsTr("Keep this display setting?")
        text: qsTr("If you don't answer, the previous one returns in %1 s.").arg(page.remaining)
        buttonList: [{ text: qsTr("Go back"), action: () => Screens.undoButton() }, { text: qsTr("Keep"), main: true, action: () => Screens.keep() }]
        onCancelled: Screens.undoButton()
    }
}
