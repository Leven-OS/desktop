// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

// Time range; prefix picks the settings, e.g. "night" = nightScheduled, nightFrom, nightTo
Column {
    id: timestamps
    required property string prefix
    property bool switcher: true
    property string fromTitle: qsTr("From")
    property string toTitle: qsTr("Until")
    readonly property bool is_on: Settings[prefix + "Scheduled"]
    readonly property var entries: Array.from({ length: 48 }, (_, i) => ({ id: String(i * 30), label: time(i * 30) }))
    function time(m) { return new Date(2026, 0, 1, Math.floor(m / 60), m % 60).toLocaleTimeString(Qt.locale(), Locale.ShortFormat) }
    function turn_on(yes) {
        if (yes) Settings.apply(prefix + "Last", "")
        Settings.apply(prefix + "Scheduled", yes)
    }
    width: parent ? parent.width : 0
    SwitcherRow {
        visible: timestamps.switcher; width: parent.width
        label: qsTr("Turn on at set times"); description: qsTr("Every day. You can still switch it by hand at any time.")
        is_on: timestamps.is_on; onChange: yes => timestamps.turn_on(yes)
    }
    component Selection: SelectionRow {
        required property string option
        width: timestamps.width; visible: timestamps.is_on
        entries: timestamps.entries
        picked: String(Settings[option]); valueTitle: timestamps.time(Settings[option])
        onChosenCount: id => Settings.apply(option, Number(id))
    }
    Selection { option: timestamps.prefix + "From"; label: timestamps.fromTitle }
    Selection { option: timestamps.prefix + "To"; label: timestamps.toTitle }
}
