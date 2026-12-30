// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQml.Models
import QtQuick
import QtQuick.Dialogs
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    readonly property var screens: Screens.list

    readonly property bool more: screens.length > 1
    // Index of the screen whose settings are shown, the main one until another is clicked
    property int chosen: -1
    readonly property int current: !Screens.mirrored && chosen >= 0 && chosen < screens.length ? chosen : Math.max(0, screens.findIndex(s => s.main))
    readonly property var details: screens[current] ?? ({ "number": 1, "label": "", "options": [], "resolution": [], "frequency": [], "isOn": true, "main": true, "turn": 0 })

    Group {
        visible: page.more
        first: true; label: qsTr("Arrangement of displays")
        SelectionRow {
            visible: Screens.canMirror; width: page.contentBreadth
            label: qsTr("Multiple displays"); picked: Screens.mirrored ? "same" : "extend"
            entries: [{ id: "extend", label: qsTr("Extend the desktop") }, { id: "same", label: qsTr("Same picture on all") }]
            onChosenCount: id => Screens.setMirrored(id === "same")
        }
        ScreenArrangement {
            visible: !Screens.mirrored
            id: arrangement
            width: page.contentBreadth; height: 240
            screens: page.screens; current: page.current
            onPicked: index => page.chosen = index
        }
        TextLabel {
            visible: !Screens.mirrored
            x: Tokens.space4; width: page.contentBreadth - 2 * x; wrapMode: Text.WordWrap; color: Tokens.text2
            text: qsTr("Drag the displays to match how they stand on your desk.")
        }
        Item {
            visible: !Screens.mirrored
            width: page.contentBreadth; height: Tokens.sizeControl + 2 * Tokens.space3
            Row {
                anchors { right: parent.right; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter }
                spacing: Tokens.space2
                TextButton { visible: !Screens.mirrored; text: qsTr("Identify"); onTapped: page.identify() }
                TextButton { visible: !Screens.mirrored; text: qsTr("Apply"); main: enabled; enabled: arrangement.changed; onTapped: arrangement.apply() }
            }
        }
    }
    Group {
        visible: page.screens.length > 0
        first: !page.more; label: page.more ? qsTr("Display %1: %2").arg(page.details.number).arg(page.details.label) : qsTr("Picture")
        SwitcherRow {
            visible: page.more && !page.details.main && !Screens.mirrored; width: page.contentBreadth
            label: qsTr("Use this display"); is_on: page.details.isOn; onChange: yes => Screens.turn_on(page.details.id, yes)
        }
        SwitcherRow {
            visible: page.more && page.details.isOn && !Screens.mirrored; width: page.contentBreadth; enabled: !page.details.main
            label: qsTr("Main display"); description: qsTr("New windows and sign-in appear here."); is_on: page.details.main; onChange: yes => { if (yes) Screens.setMain(page.details.id) }
        }
        SelectionRow {
            visible: page.details.isOn; width: page.contentBreadth
            label: qsTr("Resolution"); description: qsTr("Text is sharpest at the recommended one."); picked: page.details.breadth + "x" + page.details.tallness
            entries: page.details.resolution; onChosenCount: id => Screens.setResolution(page.details.id, id)
        }
        SelectionRow {
            visible: page.details.isOn; width: page.contentBreadth
            label: qsTr("Refresh rate"); description: qsTr("Higher makes movement smoother."); picked: page.details.hz ?? ""
            entries: page.details.frequency; onChosenCount: id => Screens.setFrequency(page.details.id, page.details.frequency.find(f => f.id === id).mhz)
        }
        SelectionRow {
            visible: page.details.isOn; width: page.contentBreadth
            label: qsTr("Orientation"); description: qsTr("For a display turned on its side."); picked: String(page.details.turn ?? 0)
            entries: [{ id: "0", label: qsTr("Landscape") }, { id: "1", label: qsTr("Portrait") }, { id: "2", label: qsTr("Landscape, upside down") }, { id: "3", label: qsTr("Portrait, upside down") }]
            onChosenCount: id => Screens.setTurn(page.details.id, Number(id))
        }
        SelectionRow {
            visible: page.details.isOn && page.details.supportsVrr === true; width: page.contentBreadth
            label: qsTr("Variable refresh rate"); description: qsTr("Matches the refresh rate to what is on screen, for smoother games.")
            picked: String(page.details.vrrPolicy ?? 0)
            entries: [{ id: "0", label: qsTr("Never") }, { id: "2", label: qsTr("Automatic") }, { id: "1", label: qsTr("Always") }]
            onChosenCount: id => Screens.setVrrPolicy(page.details.id, Number(id))
        }
        SwitcherRow {
            visible: page.details.isOn && page.details.supportsHdr === true; width: page.contentBreadth
            label: qsTr("HDR"); description: qsTr("Wider brightness and color range on displays that support it.")
            is_on: !!page.details.hdr; onChange: yes => Screens.setHdr(page.details.id, yes)
        }
        CardRow {
            visible: page.details.isOn && page.details.supportsIcc === true
            label: qsTr("Color profile"); description: page.details.iccProfile ? page.details.iccProfile.split("/").pop() : qsTr("From a calibration file (.icc).")
            TextButton { text: qsTr("Choose a file…"); onTapped: profileFile.open() }
            IconButton { visible: !!page.details.iccProfile; character: "back"; hintLabel: qsTr("Remove the color profile"); onTapped: Screens.setIccProfile(page.details.id, "") }
        }
        FileDialog { id: profileFile; title: qsTr("Choose a color profile"); nameFilters: [qsTr("Color profiles") + " (*.icc *.icm)"]; onAccepted: Screens.setIccProfile(page.details.id, selectedFile) }
    }
    Group {
        visible: page.screens.length > 0 && page.details.isOn
        vacant: true
        label: page.more ? qsTr("Size of text and controls: %1").arg(page.details.label) : qsTr("Size of text and controls")
        ScaleOptions { width: parent.width; details: page.details }
    }

    property bool identifying: false
    function identify() { identifying = false; identifying = true; identifyTime.restart() }
    Timer { id: identifyTime; interval: 4000; onTriggered: page.identifying = false }
    Instantiator {
        model: page.identifying ? page.screens.filter(s => s.isOn) : []
        delegate: Window {
            id: number
            required property var modelData
            flags: Qt.FramelessWindowHint | Qt.WindowTransparentForInput
            color: "transparent"
            width: 200; height: 200
            Rectangle {
                anchors.fill: parent; radius: Tokens.radiusL; color: Tokens.raised
                border { width: Tokens.focusWidth; color: Tokens.accent }
                TextLabel { anchors.centerIn: parent; text: number.modelData.number; styleName: "headline"; font.pixelSize: 112 }
            }
            Component.onCompleted: { Screens.pin(number, number.modelData.connector); visible = true }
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
