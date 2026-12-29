// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Design
import Greeter.Core

// Large pictures, the selected one bigger with password; others in a row if no room
Item {
    id: r
    property var o
    readonly property var people: People.list
    readonly property real spot: height - o.driver - o.margin
    readonly property real largeWidth: Math.min(o.isPortrait ? width * 0.7 : width * 0.4, Math.max(300, Math.round(430 * o.u)))
    readonly property real smallWidth: Math.min(Math.round(250 * o.u), width * 0.17)
    readonly property real spaceD: Math.round(16 * o.u)
    readonly property bool narrow: o.isPortrait || width < 900 || o.isLow || largeWidth + (people.length - 1) * (smallWidth + spaceD) > width
    Clock { id: clock; beside: true; x: Tokens.space5; digit: Math.min(150, Math.max(40, r.o.height * 0.082)); den: Math.max(16, Math.round(26 * r.o.u)) }
    Row {
        id: series
        spacing: r.spaceD
        anchors.horizontalCenter: parent.horizontalCenter
        readonly property real tallness: r.spot - clock.height - (bottomSeries.visible ? bottomSeries.height + Tokens.space4 : 0)
        y: clock.height + (tallness - height) / 2
        height: r.o.isLow ? Math.min(260, tallness) : Math.min(Math.round(680 * r.o.u), tallness - Tokens.space4, r.o.isPortrait ? r.largeWidth * 1.1 : 9999)
        Repeater {
            model: r.people.length
            Item {
                id: d
                required property int index
                readonly property bool ja: index === r.o.chosenOne
                readonly property var who: r.people[index]
                visible: ja || !r.narrow
                width: ja ? (r.o.isLow ? Math.min(620, r.width * 0.9) : r.largeWidth) : r.smallWidth
                height: ja ? series.height : Math.round(series.height * 0.74); anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                Behavior on width { enabled: !Tokens.reduceMotion && !r.narrow; NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
                Behavior on height { enabled: !Tokens.reduceMotion && !r.narrow; NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
                RectangularShadow { visible: d.ja; anchors.fill: parent; radius: Tokens.radiusL; offset.y: 24; blur: 60; spread: -14; color: Qt.alpha(Tokens.shadow, 0.7) }
                Cutout {
                    anchors.fill: parent
                    Rectangle { anchors.fill: parent; color: Qt.alpha(Tokens.overlay, 1) }
                    Rectangle {
                        id: area
                        readonly property bool beside: d.ja && r.o.isLow
                        width: beside ? parent.width * 0.4 : parent.width; height: beside ? parent.height : parent.height - description.height
                        color: Tokens.accent
                        TextLabel { anchors.centerIn: parent; visible: photo.status !== Image.Ready; styleName: "docTitle"; font.pixelSize: Math.round(Tokens.fontDisplay * r.o.u); color: Tokens.dark ? Tokens.shadow : Tokens.fillText; text: d.who.name.charAt(0).toUpperCase() }
                        Image { id: photo; anchors.fill: parent; source: d.who.picture; fillMode: Image.PreserveAspectCrop; sourceSize.height: 1200; asynchronous: true; clip: true }
                        Rectangle { anchors.bottom: parent.bottom; height: 4; color: Tokens.accent; visible: d.ja && r.o.success; width: visible ? parent.width : 0; Behavior on width { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } } }
                    }
                    Item {
                        id: description
                        readonly property int kraj: Math.round(22 * r.o.u)
                        x: area.beside ? area.width : 0; width: parent.width - x
                        height: d.ja ? name.height + r.o.driver + Math.round(12 * r.o.u) + 2 * kraj : name.height + 2 * Math.round(20 * r.o.u)
                        y: area.beside ? (parent.height - height) / 2 : parent.height - height
                        TextLabel { id: name; x: description.kraj; y: d.ja ? description.kraj : (description.height - height) / 2; width: parent.width - 2 * x; elide: Text.ElideRight; styleName: d.ja ? "big" : "headline"; font.pixelSize: d.ja ? Math.max(20, Math.round(Tokens.fontLarge * r.o.u)) : Math.max(15, Math.round(Tokens.fontHeading * r.o.u)); text: d.who.name }
                        Loader { active: d.ja; x: description.kraj; width: parent.width - 2 * x; y: name.y + name.height + Math.round(12 * r.o.u); height: r.o.driver; sourceComponent: Secret { o: r.o } }
                    }
                }
                PushButton { visible: !d.ja; anchors.fill: parent; hintLabel: d.who.name; enabled: !r.o.success; onTapped: r.o.selection(d.index) }
            }
        }
    }
    Row {
        id: bottomSeries
        visible: r.narrow
        anchors.horizontalCenter: parent.horizontalCenter; y: r.spot - height; spacing: Math.round(10 * r.o.u)
        Repeater { model: r.narrow ? r.people.length : 0; Person { required property int index; visible: index !== r.o.chosenOne; person: r.people[index]; background_mode: r.o.blurred; tallness: r.o.driver; onlyPicture: r.o.isLow || r.people.length > 5; enabled: !r.o.success; onTapped: r.o.selection(index) } }
    }
}
