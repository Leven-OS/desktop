// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Shapes
import Design
import Design.Core
import Shell.Core

// Island at top center, one item at a time, hidden when nothing happens
Window {
    id: window
    property alias management: activities.management
    Activities { id: activities }

    readonly property var colors: Tokens.darkAreas
    property var chosenItem: null
    readonly property var ted: chosenItem && activities.list.includes(chosenItem) ? chosenItem : activities.count ? activities.list[0] : null
    readonly property int order: Math.max(0, activities.list.indexOf(ted))
    readonly property bool ringing: activities.count > 0 && activities.list[0] === activities.alarm
    readonly property bool onlyStrip: Settings.islandStrip
    // Opened by a click
    property bool expanded: false
    // The mouse rests on the island
    property bool hovering: false
    readonly property bool opened: expanded || hovering
    property bool isDragging: false

    enum Look { Nothing, Strip, SmallCalendar, Big }
    readonly property int look: !ted ? Island.Nothing : ringing ? Island.Big : isDragging || Computer.topStatus === 2 ? Island.Nothing : opened ? Island.Big
        : ted.isLarge && !onlyStrip ? Island.Big : onlyStrip || Computer.topStatus === 1 ? Island.Strip : Island.SmallCalendar
    property int tvar: Island.SmallCalendar
    // Opening always floats; at rest it follows the gaps setting
    readonly property bool stuck: tvar === Island.Strip || !(Tokens.spaces || opened)
    property bool growing: true

    // Last shown item, so content does not vanish before the cutout
    property var revealed: null
    onTedChanged: { if (ted) { revealed = ted; hideLater.restart() } else { expanded = false; hovering = false } }
    // Do not show before stacking is set, or an alarm at startup makes it an ordinary window
    property bool enqueued: false
    onEnqueuedChanged: revealSelf()
    onLookChanged: revealSelf()
    function revealSelf() {
        if (!enqueued) return
        if (look === Island.Nothing) { end.restart(); return }
        end.stop()
        growing = !visible || look > tvar
        tvar = look
        if (!visible) { toScreen(); visible = true }
        hideLater.restart()
        Qt.callLater(clicks)
    }
    onExpandedChanged: { Frame.keyboard(window, expanded); if (expanded) requestActivate() }
    onActiveChanged: if (!active) expanded = false
    function toScreen() { const s = Application.screens.find(o => o.name === Computer.topScreen); if (s && window.screen.name !== s.name) window.screen = s }
    Connections {
        target: Computer
        function onTopEdited() { if (window.visible && !window.expanded && !mouse.hovered && window.screen.name !== Computer.topScreen && Computer.topScreen !== "") { window.visible = false; window.toScreen(); window.visible = window.look !== Island.Nothing } }
        function onWindowDrag(description) { window.isDragging = JSON.parse(description).status > 0 }
    }
    Timer { id: end; interval: Tokens.durationMedium; onTriggered: window.visible = false }
    Timer { id: hideLater; interval: Math.max(1, window.ted ? window.ted.forTime : 1); running: !!window.ted && window.ted.forTime > 0 && !mouse.hovered; onTriggered: if (window.ted) window.ted.ranOut() }
    // The strip waits longer, so reaching for a tab under it does not open the island
    Timer { interval: window.look === Island.Strip ? 300 : Tokens.durationSmall; running: mouse.hovered && !window.hovering; onTriggered: window.hovering = true }
    Timer { interval: 400; running: !mouse.hovered && window.hovering; onTriggered: window.hovering = false }
    Timer { interval: 8000; running: window.expanded && !mouse.hovered; onTriggered: window.expanded = false }

    width: cutout.largeWidth + 2 * Tokens.space4; height: 200
    color: "transparent"
    visible: false
    title: qsTr("In progress")
    Component.onCompleted: { Frame.enqueue(window, Frame.Island); enqueued = true }
    // Takes mouse only on the cutout and the strip above, by target size
    function clicks() { Frame.clicking(window, Qt.rect(Math.round((width - cutout.targetWidth) / 2), 0, cutout.targetWidth, window.look === Island.Strip ? cutout.targetHeight : cutout.targetY + cutout.targetHeight)) }

    function offset(o) {
        if (activities.count < 2) return
        chosenItem = activities.list[(order + o + activities.count) % activities.count]
    }

    Item {
        id: cutout
        readonly property int largeWidth: 336
        readonly property bool big: window.tvar === Island.Big
        readonly property bool strip: window.tvar === Island.Strip
        readonly property int targetWidth: big ? largeWidth : strip ? 120 : Math.min(largeWidth, small_calendar.implicitWidth + 2 * Tokens.space3)
        readonly property int targetHeight: big ? largeContents.height : strip ? 5 : 30
        readonly property int targetY: window.look === Island.Nothing ? -height - 2 : window.stuck ? 0 : Tokens.space2
        onTargetWidthChanged: Qt.callLater(window.clicks)
        onTargetHeightChanged: Qt.callLater(window.clicks)
        onTargetYChanged: Qt.callLater(window.clicks)
        x: Math.round((window.width - width) / 2); y: targetY
        width: targetWidth; height: targetHeight
        property real lift: window.stuck ? 0 : 1
        component Motion: NumberAnimation { duration: window.growing ? Tokens.durationLarge : Tokens.durationMedium; easing.type: Easing.BezierSpline; easing.bezierCurve: window.growing ? Tokens.entranceCurve : Tokens.moveCurve }
        // New content waits for room, old content leaves at once
        component Fade: Behavior {
            id: fade
            SequentialAnimation {
                PauseAnimation { duration: fade.targetValue > 0 ? Tokens.durationInstant : 0 }
                NumberAnimation { duration: fade.targetValue > 0 ? Tokens.durationSmall : Tokens.durationInstant }
            }
        }
        Behavior on lift { Motion {} }
        Behavior on width { Motion {} }
        Behavior on height { Motion {} }
        Behavior on y { Motion {} }

        Accessible.role: Accessible.AlertMessage
        Accessible.name: window.revealed ? window.revealed.headline + ", " + window.revealed.text : ""
        focus: true
        Keys.onEscapePressed: window.expanded = false
        Keys.onUpPressed: window.offset(-1)
        Keys.onLeftPressed: window.offset(-1)
        Keys.onDownPressed: window.offset(1)
        Keys.onRightPressed: window.offset(1)

        component Fusion: Shape {
            property bool toLeft: true
            property color tint
            width: Tokens.radiusL; height: width; preferredRendererType: Shape.CurveRenderer
            transform: Scale { origin.x: Tokens.radiusL / 2; xScale: toLeft ? 1 : -1 }
            ShapePath {
                strokeWidth: -1; fillColor: tint
                startX: 0; startY: 0
                PathLine { x: Tokens.radiusL; y: 0 }
                PathLine { x: Tokens.radiusL; y: Tokens.radiusL }
                PathArc { x: 0; y: 0; radiusX: Tokens.radiusL; radiusY: Tokens.radiusL; direction: PathArc.Counterclockwise }
            }
        }
        Fusion { x: -width; y: -cutout.y; tint: window.colors.island; opacity: 1 - cutout.lift; visible: opacity > 0 && !cutout.strip }
        Fusion { x: cutout.width; y: -cutout.y; toLeft: false; tint: window.colors.island; opacity: 1 - cutout.lift; visible: opacity > 0 && !cutout.strip }
        Rectangle {
            id: backdrop
            readonly property int below: Math.min(Tokens.radiusL, height / 2)
            readonly property real topRadius: below * cutout.lift
            anchors.fill: parent; color: window.colors.island; clip: true
            topLeftRadius: topRadius; topRightRadius: topRadius; bottomLeftRadius: below; bottomRightRadius: below
            border { width: Tokens.frame; color: window.colors.margin }

            Indicator {
                visible: cutout.strip
                readonly property bool message: !!window.revealed && window.revealed.isLarge
                x: 6; y: 2; width: parent.width - 12; height: 2
                ratio: message || !window.revealed ? 1 : Math.max(0, window.revealed.ratio); color: window.colors.is_active; tint: message ? window.colors.text : window.colors.accent
            }
            Row {
                id: small_calendar
                anchors.centerIn: parent
                height: 30; spacing: Tokens.space2
                opacity: window.tvar === Island.SmallCalendar ? 1 : 0; visible: opacity > 0
                Fade on opacity {}
                Loader { anchors.verticalCenter: parent.verticalCenter; sourceComponent: picture; property int side: 16 }
                TextLabel {
                    anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; font.pixelSize: Tokens.fontSmall; color: window.colors.text
                    text: !window.revealed ? "" : window.revealed.character === "checkmark" && window.revealed.text ? window.revealed.text : window.revealed.headline; width: Math.min(implicitWidth, 200); elide: Text.ElideRight
                }
                Indicator { visible: !!window.revealed && window.revealed.ratio >= 0; anchors.verticalCenter: parent.verticalCenter; width: 72; height: 4; ratio: window.revealed ? window.revealed.ratio : 0; color: window.colors.is_active; tint: window.colors.accent }
                TextLabel { visible: !!window.revealed && window.revealed.ratio >= 0; anchors.verticalCenter: parent.verticalCenter; styleName: "male"; font.features: ({ "tnum": 1 }); color: window.colors.text2; text: window.revealed ? qsTr("%1 %").arg(Math.round(window.revealed.ratio * 100)) : "" }
                Dots { anchors.verticalCenter: parent.verticalCenter; count: activities.count; order: window.order; tint: window.colors.text }
            }
            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.ArrowCursor
                onClicked: if (cutout.big && window.ted && window.ted.canOpen) { window.expanded = false; window.hovering = false; window.ted.open_up() } else { window.chosenItem = window.ted; window.expanded = true }
            }
            Item {
                id: largeContents
                readonly property var buttonList: window.revealed && window.revealed.buttonList ? window.revealed.buttonList.concat(window.opened && window.revealed.moreButtons || []).slice(-3) : []
                // Shown only after the person opens the island
                readonly property var facts: window.opened && window.revealed && window.revealed.facts || []
                readonly property int factsHeight: facts.length ? factLines.height + Tokens.space1 : 0
                // One button fits beside the text, more get their own row; alarm has two short ones
                readonly property bool belowText: !window.ringing && (buttonList.length > 1 || buttonList.length === 1 && facts.length > 0)
                width: cutout.largeWidth; height: 68 + factsHeight + (belowText ? Tokens.sizeTargetMin + Tokens.space2 : 0)
                anchors.horizontalCenter: parent.horizontalCenter
                opacity: cutout.big ? 1 : 0; visible: opacity > 0
                Fade on opacity {}
                transform: Translate { y: (largeContents.opacity - 1) * Tokens.entranceOffset }
                Loader { id: shot_card; x: 14; y: (68 - height) / 2; sourceComponent: picture; property int side: 28 }
                Column {
                    id: words
                    anchors { left: shot_card.right; leftMargin: Tokens.space3; right: beside.visible ? beside.left : vertical.visible ? vertical.left : parent.right; rightMargin: beside.visible || vertical.visible ? Tokens.space3 : 14 }
                    y: (68 - height) / 2
                    TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "emphasis"; color: window.colors.text; text: window.revealed ? window.revealed.headline : "" }
                    TextLabel { visible: text !== ""; width: parent.width; elide: Text.ElideRight; wrapMode: Text.Wrap; maximumLineCount: progress.visible ? 1 : 2; styleName: "male"; color: window.colors.text2; text: !window.revealed ? "" : window.opened && window.revealed.what ? window.revealed.what : window.revealed.text || "" }
                    Item { visible: progress.visible; width: 1; height: 7 }
                    Indicator { id: progress; visible: !!window.revealed && window.revealed.ratio >= 0; height: 4; ratio: window.revealed ? window.revealed.ratio : 0; color: window.colors.is_active; tint: window.colors.accent }
                }
                Column {
                    id: factLines
                    x: 14 + 28 + Tokens.space3; y: 58; width: parent.width - x - 14
                    Repeater { model: largeContents.facts.length; delegate: TextLabel { required property int index; width: parent.width; elide: Text.ElideRight; styleName: "male"; font.features: ({ "tnum": 1 }); color: window.colors.text2; text: largeContents.facts[index] ?? "" } }
                }
                Row {
                    id: beside
                    visible: !largeContents.belowText && largeContents.buttonList.length > 0; spacing: Tokens.space2
                    anchors { right: vertical.visible ? vertical.left : parent.right; rightMargin: vertical.visible ? 10 : 14 }
                    y: (68 - height) / 2
                    Repeater { model: beside.visible ? largeContents.buttonList.length : 0; delegate: Action { colors: window.colors; co: largeContents.buttonList[index] ?? ({ text: "" }); onTapped: { window.expanded = false; co.action() } } }
                }
                Row {
                    visible: largeContents.belowText
                    x: 14 + 28 + Tokens.space3; y: 60 + largeContents.factsHeight; spacing: Tokens.space2
                    Repeater { model: largeContents.belowText ? largeContents.buttonList.length : 0; delegate: Action { colors: window.colors; co: largeContents.buttonList[index] ?? ({ text: "" }); onTapped: { window.expanded = false; co.action() } } }
                }
                Dots { id: vertical; verticalBar: true; count: activities.count; order: window.order; tint: window.colors.text; anchors { right: parent.right; rightMargin: 14 } y: (68 - height) / 2 }
            }
        }
        component Action: TextButton {
            required property int index
            property var co: ({ text: "" })
            property var colors
            height: Tokens.sizeTargetMin; text: co.text; hintLabel: co.description || co.text; main: co.main === true
            backdrop: colors.button; tint: main ? Tokens.fillText : colors.text
        }
        component Dots: Grid {
            property bool verticalBar: false
            property int count: 0
            property int order: 0
            property color tint
            columns: verticalBar ? 1 : 5; spacing: Tokens.space1
            visible: count > 1
            Repeater { model: Math.min(5, parent.count); delegate: Rectangle { required property int index; width: 4; height: 4; radius: 2; color: parent.tint; opacity: index === Math.min(4, parent.order) ? 1 : 0.3 } }
        }
        Component {
            id: picture
            Item {
                readonly property int side: parent ? parent.side : 16
                width: side; height: side
                readonly property bool isGlyph: !!window.revealed && window.revealed.character !== ""
                Character { visible: parent.isGlyph; anchors.centerIn: parent; extent: parent.side > 16 ? 22 : 16; name: parent.isGlyph ? window.revealed.character : "info"; tint: window.colors.text }
                Icon { againstDark: true; visible: !parent.isGlyph; anchors.fill: parent; extent: parent.side; sourceRef: window.revealed ? window.revealed.icon : "" }
            }
        }
        // Wheel by whole steps, touchpad by distance, finger by swipe
        WheelHandler {
            property int travel: 0
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: u => { travel += u.angleDelta.y || u.angleDelta.x; if (Math.abs(travel) >= 120) { window.offset(travel > 0 ? -1 : 1); travel = 0 } }
        }
        DragHandler { target: null; acceptedDevices: PointerDevice.TouchScreen; onActiveChanged: if (!active && Math.hypot(activeTranslation.x, activeTranslation.y) > 24) window.offset((Math.abs(activeTranslation.x) > Math.abs(activeTranslation.y) ? activeTranslation.x : activeTranslation.y) > 0 ? -1 : 1) }
    }
    Item { anchors.fill: parent; HoverHandler { id: mouse } }
}
