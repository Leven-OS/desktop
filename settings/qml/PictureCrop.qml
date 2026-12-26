// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

// Square crop of a picture: drag to move, slider to zoom
Form {
    id: crop
    property url file
    // Part of the picture as ratios 0 to 1
    signal done(rect cutout)
    function reveal(url) { file = url; sliderBar.value = 100; open_up() }
    headline: qsTr("Adjust the picture"); text: qsTr("Drag the picture so that the face is in the square.")
    confirmButton: qsTr("Use the picture"); canConfirm: picture.status === Image.Ready
    onConfirmed: done(Qt.rect(-picture.x / picture.width, -picture.y / picture.height, frame.width / picture.width, frame.height / picture.height))
    Item {
        id: frame
        anchors.horizontalCenter: parent.horizontalCenter
        width: 260; height: 260; clip: true
        Rectangle { anchors.fill: parent; color: Tokens.lowered }
        Image {
            id: picture
            source: crop.visible ? crop.file : ""
            autoTransform: true; asynchronous: true; sourceSize.width: 1040
            readonly property real ratio: implicitHeight > 0 ? implicitWidth / implicitHeight : 1
            width: (ratio >= 1 ? 260 * ratio : 260) * sliderBar.value / 100; height: width / ratio
            onStatusChanged: if (status === Image.Ready) { x = (260 - width) / 2; y = (260 - height) / 2 }
            property real lastTime: width
            onWidthChanged: { if (lastTime > 0 && status === Image.Ready) { const k = width / lastTime; x = bounds(130 - (130 - x) * k, width); y = bounds(130 - (130 - y) * k, height) } lastTime = width }
            function bounds(p, len) { return Math.min(0, Math.max(260 - len, p)) }
        }
        TextLabel { visible: picture.status === Image.Error; anchors { fill: parent; margins: 16 } text: qsTr("The picture can't be opened. Choose another one."); wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        MouseArea {
            anchors.fill: parent; cursorShape: Qt.OpenHandCursor
            property point beginning
            onPressed: u => beginning = Qt.point(u.x - picture.x, u.y - picture.y)
            onPositionChanged: u => { picture.x = picture.bounds(u.x - beginning.x, picture.width); picture.y = picture.bounds(u.y - beginning.y, picture.height) }
            onWheel: u => sliderBar.value = Math.max(100, Math.min(300, sliderBar.value + (u.angleDelta.y > 0 ? 10 : -10)))
        }
    }
    SliderBar { id: sliderBar; anchors.horizontalCenter: parent.horizontalCenter; width: 260; least: 100; most: 300; step: 5; defaults: 100; withoutDefault: true; value: 100; hintLabel: qsTr("Zoom"); onChange: h => value = h }
}
