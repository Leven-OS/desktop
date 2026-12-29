// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

Item {
    id: clock
    property int digit: Tokens.fontClock
    property int den: Tokens.fontLarge
    property bool beside: false
    property date ted: new Date()
    width: beside ? time.width + Tokens.space5 + dayDate.width : Math.max(time.width, dayDate.width)
    height: beside ? time.height : time.height + dayDate.height + Tokens.space2
    Timer { interval: 1000; repeat: true; running: true; onTriggered: { const t = new Date(); if (t.getMinutes() !== clock.ted.getMinutes()) clock.ted = t } }
    Text { id: time; x: clock.beside ? 0 : (clock.width - width) / 2; height: Math.round(clock.digit * 1.02); verticalAlignment: Text.AlignVCenter; text: clock.ted.toLocaleTimeString(Qt.locale(), "H:mm"); color: Tokens.fillText; font { family: Tokens.strongFont; pixelSize: clock.digit; weight: Tokens.weightClock; letterSpacing: -clock.digit * 0.03 } }
    Text {
        id: dayDate
        x: clock.beside ? time.width + Tokens.space5 : (clock.width - width) / 2
        y: clock.beside ? time.baselineOffset - baselineOffset : time.height + Tokens.space2
        readonly property string text1: clock.ted.toLocaleDateString(Qt.locale(), qsTr("dddd, MMMM d"))
        text: text1.charAt(0).toUpperCase() + text1.slice(1); color: Tokens.fillText; font { family: Tokens.strongFont; pixelSize: clock.den; weight: Tokens.weightLarge }
    }
}
