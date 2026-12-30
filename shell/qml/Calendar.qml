// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import Shell.Core

Item {
    id: cast
    property var management: null
    readonly property date today: Minutes.ted
    readonly property var localTime: Qt.locale()
    readonly property var lines: {
        const key = month.key(month.chosenOne), isToday = key === month.key(today)
        const time = u => u.allDay ? qsTr("All day") : u.od.toLocaleTimeString(localTime, Locale.ShortFormat)
        const v = (Reminders.days[key] || []).map(u => ({ label: u.label || qsTr("Untitled"), when: time(u), den: month.chosenOne }))
        if (v.length > 3) return v.slice(0, 2).concat([{ label: qsTr("%n more", "", v.length - 2), when: "", den: month.chosenOne }])
        if (v.length || !isToday) return v
        for (const k in Reminders.days) if (k > key) {
            const u = Reminders.days[k][0], p = k.split("-"), den = new Date(p[0], p[1] - 1, p[2]), o = Math.round((den - new Date(today.getFullYear(), today.getMonth(), today.getDate())) / 86400000)
            return o > 14 ? [] : [{ label: u.label || qsTr("Untitled"), when: o === 1 ? qsTr("Tomorrow") : den.toLocaleDateString(localTime, qsTr("ddd M/d")), den: den }]
        }
        return []
    }
    function open_up() { month.goToToday() }

    Column {
        id: upper
        width: parent.width
        Item {
            width: parent.width; height: 92
            TextLabel { id: clock; x: 20; anchors.verticalCenter: parent.verticalCenter; text: cast.today.toLocaleTimeString(cast.localTime, Settings.clock12h ? "h:mm AP" : "H:mm"); font { family: Tokens.strongFont; pixelSize: Tokens.fontDisplay; weight: Tokens.weightDisplay; letterSpacing: -2 } }
            Column {
                anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter }
                TextLabel { anchors.right: parent.right; text: { const d = cast.today.toLocaleDateString(cast.localTime, "dddd"); return d.charAt(0).toUpperCase() + d.slice(1) } }
                TextLabel { anchors.right: parent.right; color: Tokens.text2; text: cast.today.toLocaleDateString(cast.localTime, qsTr("MMMM d")) }
            }
        }
        Month { id: month; width: parent.width; height: implicitHeight; today: cast.today; days: Reminders.days }
        Repeater {
            model: cast.lines.length
            PushButton {
                id: calendarEvent
                required property int index
                readonly property var r: cast.lines[index] || ({})
                x: Tokens.space2; width: upper.width - 2 * x; height: 36
                hintLabel: (r.when || "") + " " + (r.label || "")
                onTapped: { Computer.closeUp(); Reminders.open_up(r.den) }
                TextLabel { id: when; x: Tokens.space2; width: Math.max(64, implicitWidth); anchors.verticalCenter: parent.verticalCenter; color: Tokens.text2; text: calendarEvent.r.when || ""; font.features: ({ "tnum": 1 }) }
                TextLabel { anchors { left: when.right; leftMargin: Tokens.space3; right: parent.right; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: calendarEvent.r.label || "" }
            }
        }
        Item { width: 1; height: Tokens.space2 }
        Bar {
            width: parent.width; text: qsTr("Notifications")
            Row {
                anchors { right: parent.right; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter }
                spacing: Tokens.space1
                IconButton { height: 32; tooltip: false; character: "month"; chosen: Settings.doNotDisturb; hintLabel: qsTr("Do not disturb"); onTapped: Settings.apply("doNotDisturb", !Settings.doNotDisturb) }
                PushButton {
                    visible: list.count > 0
                    width: clear.width + 2 * Tokens.space2; height: 32; hintLabel: qsTr("Clear all")
                    onTapped: { const h = cast.management.history; h.lastRead = new Date(); for (let i = h.count - 1; i >= 0; --i) h.close(h.index(i, 0)) }
                    TextLabel { id: clear; anchors.centerIn: parent; text: qsTr("Clear all"); color: Tokens.text2 }
                }
            }
        }
    }
    ListView {
        id: list
        anchors { left: parent.left; right: parent.right; top: upper.bottom; bottom: parent.bottom; bottomMargin: Tokens.space1 }
        topMargin: Tokens.space3; clip: true; boundsBehavior: Flickable.StopAtBounds
        model: cast.management ? cast.management.history : null
        delegate: NotificationRow {
            required property var model
            required property int index
            width: ListView.view.width
            card: true; m: model; order: index; list: cast.management.history; management: cast.management
        }
        TextLabel { visible: list.count === 0; x: Tokens.space4; y: Tokens.space4; color: Tokens.text2; text: cast.management ? (Settings.doNotDisturb ? qsTr("Nothing new. Do not disturb is on.") : qsTr("Nothing new.")) : qsTr("Notifications are not available.") }
    }
}
