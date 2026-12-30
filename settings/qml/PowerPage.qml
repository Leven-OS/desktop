// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page

    component Duration: SelectionRow {
        required property string option
        property var minutes: [1, 2, 5, 10, 15, 30, 60]
        readonly property int seconds: Power.options[option] ?? 0
        width: page.contentBreadth
        picked: String(seconds)
        entries: minutes.map(m => m * 60).concat(seconds > 0 && !minutes.includes(seconds / 60) ? [seconds] : []).sort((a, b) => a - b)
            .map(s => ({ id: String(s), label: qsTr("After %1").arg(Power.duration(s)) })).concat([{ id: "0", label: qsTr("Never") }])
        onChosenCount: id => Power.apply(option, Number(id))
    }
    component Activity: SelectionRow {
        required property string option
        required property var activities
        width: page.contentBreadth
        picked: String(Power.options[option] ?? 0)
        entries: activities.filter(c => Power.canSuspend || c[0] !== Power.Suspend).map(c => ({ id: String(c[0]), label: c[1] }))
        onChosenCount: id => Power.apply(option, Number(id))
    }

    Notice { text: Power.error; onClosed: Power.closeError() }
    Explanation {
        visible: Power.loaded && !Power.is_running && !Power.hasBattery && !Power.performanceLevels.length
        headline: qsTr("Power settings aren't available.")
        text: qsTr("The part of the system that dims the display and puts the computer to sleep isn't running.")
    }
    Group {
        visible: Power.hasBattery || Power.performanceLevels.length > 1
        first: true
        CardRow {
            visible: Power.hasBattery
            character: "battery"
            label: qsTr("Battery"); description: Power.batteryStatus; value: qsTr("%1 %").arg(Power.battery)
        }
        SelectionRow {
            visible: Power.hasChargeLimit
            width: page.contentBreadth
            label: qsTr("Battery charge limit"); description: qsTr("Stops charging early to help the battery last longer.")
            picked: String(Power.chargeLimit)
            entries: [{ id: "100", label: qsTr("100 % (full)") }, { id: "80", label: qsTr("80 % (recommended)") }, { id: "60", label: qsTr("60 % (always plugged in)") }]
            onChosenCount: id => Power.setChargeLimit(Number(id))
        }
        SelectionRow {
            visible: Power.performanceLevels.length > 1
            width: page.contentBreadth
            readonly property var titles: ({ "power-saver": qsTr("Save energy"), "balanced": qsTr("Balanced"), "performance": qsTr("Full power") })
            label: qsTr("Performance"); description: qsTr("More power means more noise and a shorter battery life.")
            picked: Power.performance; entries: Power.performanceLevels.map(v => ({ id: v, label: titles[v] ?? v }))
            onChosenCount: id => Power.setPerformance(id)
        }
    }
    Group {
        visible: Power.is_running
        label: Power.hasBattery ? qsTr("When plugged in") : qsTr("When nobody is using the computer")
        Duration { option: "AC/screen"; label: qsTr("Turn off the display") }
        Duration { visible: Power.canSuspend; option: "AC/suspend"; label: qsTr("Put the computer to sleep"); minutes: [5, 10, 15, 30, 60, 120] }
    }
    Group {
        visible: Power.is_running && Power.hasBattery
        label: qsTr("On battery")
        Duration { option: "Battery/screen"; label: qsTr("Turn off the display") }
        Duration { visible: Power.canSuspend; option: "Battery/suspend"; label: qsTr("Put the computer to sleep"); minutes: [5, 10, 15, 30, 60, 120] }
        SliderRow {
            visible: Power.hasKeyboardBacklight; width: page.contentBreadth
            label: qsTr("Keyboard backlight")
            sliderBar { withoutDefault: true; step: 10; value: Power.keyboardBacklight }
            valueText: qsTr("%1 %").arg(Power.keyboardBacklight)
            onChange: h => Power.setKeyboardBacklight(h)
        }
    }
    Group {
        label: qsTr("Security")
        Duration { option: "lock"; label: qsTr("Lock the screen when not in use") }
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Lock after waking from sleep")
            is_on: (Power.options.lockOnResume ?? 1) !== 0
            onChange: yes => Power.apply("lockOnResume", yes ? 1 : 0)
        }
        SwitcherRow {
            visible: Power.is_running; width: page.contentBreadth
            label: qsTr("Dim display before turning off")
            is_on: (Power.options.dimIdle ?? 1) !== 0
            onChange: yes => Power.apply("dimIdle", yes ? 1 : 0)
        }
    }
    Group {
        visible: Power.is_running
        label: qsTr("Button and lid")
        Activity { option: "button"; label: qsTr("Power button"); activities: [[Power.Ask, qsTr("Ask what to do")], [Power.Suspend, qsTr("Sleep")], [Power.TurnOff, qsTr("Shut down")], [Power.Nothing, qsTr("Do nothing")]] }
        Activity { visible: Power.hasLid; option: "lid"; label: qsTr("Closing the lid"); activities: [[Power.Suspend, qsTr("Sleep")], [Power.Lock, qsTr("Lock")], [Power.Dim, qsTr("Turn off the display")], [Power.Nothing, qsTr("Do nothing")]] }
        SwitcherRow {
            visible: Power.hasLid; width: page.contentBreadth
            label: qsTr("Keep awake with an external monitor"); description: qsTr("Closing the lid does nothing while another screen is plugged in.")
            is_on: (Power.options.lidExternal ?? 1) !== 0
            onChange: yes => Power.apply("lidExternal", yes ? 1 : 0)
        }
    }
}
