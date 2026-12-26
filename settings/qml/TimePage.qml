// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: false
    property string clock: Cas.clock()
    property string dayDate: Cas.dayDate()
    function restore() { clock = Cas.clock(); dayDate = Cas.dayDate() }
    Timer { interval: 1000; repeat: true; running: true; onTriggered: page.restore() }
    Connections { target: Cas; function onChanged() { page.restore() } }

    StatusCard { isGreen: false; character: "clock"; headline: page.clock; text: page.dayDate }
    Notice { text: Cas.error; onClosed: Cas.closeError() }
    Explanation {
        visible: Cas.loaded && !Cas.is_running
        headline: qsTr("The time can't be changed here.")
        text: qsTr("The system service timedated isn't available. The clock shows the time of the computer.")
    }
    Column {
        visible: Cas.is_running
        width: parent.width
        Group {
            SelectionRow {
                label: qsTr("Time zone"); description: qsTr("Choose the nearest big city.")
                entries: Cas.timezones; picked: Cas.timezone; valueTitle: Cas.timezoneTitle; onChosenCount: id => Cas.setTimezone(id)
            }
            SwitcherRow {
                width: page.contentBreadth; enabled: Cas.canBeAutomatic; opacity: enabled ? 1 : 0.45
                label: qsTr("Set the time automatically")
                description: !Cas.canBeAutomatic ? qsTr("The program that gets the time from the internet isn't installed.") : Cas.automatic ? Cas.aligned ? qsTr("Matched with the internet.") : qsTr("Waiting for the internet.") : qsTr("The clock may drift by a few minutes a month.")
                is_on: Cas.automatic; onChange: yes => Cas.setAutomatic(yes)
            }
            CardRow {
                visible: !Cas.automatic
                label: qsTr("Set the time yourself"); description: qsTr("With a wrong time some websites won't open.")
                TextButton { text: qsTr("Set…"); hintLabel: qsTr("Set the time yourself"); onTapped: manual.open_up() }
            }
        }
    }
    Form {
        id: manual
        headline: qsTr("Date and time"); confirmButton: qsTr("Set the time")
        canConfirm: Cas.isDateValid(den.text) && Cas.isTimeValid(time.text)
        onOpened: { den.text = Cas.dateForField(); time.text = Cas.timeForField(); time.takeFocus(); time.input.selectAll() }
        onConfirmed: Cas.setManually(den.text, time.text)
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space2
            Field { id: den; width: parent.width; hint: qsTr("Date"); error: !Cas.isDateValid(text); onConfirmed: manual.confirm(); onCancelled: manual.closeUp() }
            Field { id: time; width: parent.width; hint: qsTr("Time"); error: !Cas.isTimeValid(text); onConfirmed: manual.confirm(); onCancelled: manual.closeUp() }
            TextLabel { styleName: "male"; width: parent.width; wrapMode: Text.WordWrap; text: qsTr("For example %1 and %2.").arg(Cas.dateForField()).arg(Cas.timeForField()) }
        }
    }
}
