// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes
import Design
import Greeter.Core

// Big clock, one user's card and others in a row; low screens put the clock beside
Item {
    id: r
    property var o
    readonly property real spot: height - o.driver - o.margin
    readonly property real is_vacant: spot - clock.height - card.height - others.height
    readonly property real space: Math.max(Tokens.space3, Math.min(is_vacant / 4, o.isPortrait ? height * 0.07 : is_vacant))
    readonly property real beginning: (spot - clock.height - card.height - others.height - 2 * space) / 2
    Clock {
        id: clock
        digit: r.o.isLow ? Math.min(r.o.height * 0.24, r.o.width * 0.13) : Math.min(300, Math.max(64, Math.min(r.o.height * 0.17, r.o.width * 0.18)))
        den: Math.max(16, Math.round(26 * r.o.u))
        x: r.o.isLow ? r.width / 4 - width / 2 : (r.width - width) / 2
        y: r.o.isLow ? (r.spot - height - others.height - Tokens.space4) / 2 : r.beginning
    }
    SheetColor {
        id: card
        shadow: true
        background_mode: r.o.blurred
        width: Math.min(r.width, Math.max(280, Math.round(380 * r.o.u))); height: contents.height + Math.round(48 * r.o.u)
        x: r.o.isLow ? r.width * 3 / 4 - width / 2 : (r.width - width) / 2
        y: r.o.isLow ? (r.spot - height) / 2 : r.beginning + clock.height + r.space
        Column {
            id: contents
            anchors.centerIn: parent; width: parent.width - Math.round(48 * r.o.u); spacing: Math.round(14 * r.o.u)
            Item {
                id: who
                width: parent.width; height: photo.height + name.height + parent.spacing
                Avatar { id: photo; anchors.horizontalCenter: parent.horizontalCenter; extent: Math.round(104 * r.o.u); picture: r.o.person.picture; name: r.o.person.name }
                // An outline draws around the picture on success
                Shape {
                    anchors { fill: photo; margins: -5 }
                    visible: r.o.success; preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: Tokens.accent; strokeWidth: 3; fillColor: "transparent"; capStyle: ShapePath.RoundCap
                        trim.end: r.o.success ? 1 : 0
                        Behavior on trim.end { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
                        PathRectangle { x: 1.5; y: 1.5; width: photo.width + 7; height: photo.height + 7; radius: Tokens.radiusM + 4 }
                    }
                }
                TextLabel { id: name; anchors { bottom: parent.bottom; left: parent.left; right: parent.right } horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; styleName: "big"; font.pixelSize: Math.max(20, Math.round(Tokens.fontLarge * r.o.u)); text: r.o.person.name }
                SequentialAnimation { id: swap; NumberAnimation { target: who; property: "opacity"; from: 0; to: 1; duration: Tokens.durationLarge } }
                Connections { target: r.o; function onChosenOneChanged() { swap.restart() } }
            }
            Secret { width: parent.width; o: r.o }
        }
    }
    ListView {
        id: others
        readonly property var people: People.list
        visible: count > 1
        orientation: ListView.Horizontal; spacing: Math.round(10 * r.o.u); boundsBehavior: Flickable.StopAtBounds
        interactive: contentWidth > width
        height: visible ? r.o.driver + 14 : 0; width: Math.min(contentWidth, r.o.isLow ? r.width / 2 - 24 : r.width)
        x: r.o.isLow ? r.width / 4 - width / 2 : (r.width - width) / 2
        y: r.o.isLow ? clock.y + clock.height + Tokens.space4 : card.y + card.height + r.space
        cacheBuffer: 4000; keyNavigationEnabled: false
        model: People.list.length
        delegate: Item {
            id: entry
            required property int index
            readonly property bool ja: index === r.o.chosenOne
            // The selected one is on the card, hide it from the row
            visible: !ja; width: ja ? -ListView.view.spacing : button.width; height: button.height
            Person { id: button; person: others.people[entry.index]; background_mode: r.o.blurred; tallness: r.o.driver; onlyPicture: r.o.isLow; enabled: !r.o.success; onTapped: r.o.selection(entry.index) }
        }
    }
}
