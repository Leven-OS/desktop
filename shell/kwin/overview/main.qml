// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.kwin as KWin
import org.kde.kirigami as Kirigami

// Window and desktop overview (Super+Tab) inside KWin; colors come from decoration/color-switcher.h
KWin.SceneEffect {
    id: effect
    // The decoration loads with the first window, so ask for colors until we have them
    property var nas: null
    function takeColors() { if (!nas) try { nas = Qt.createQmlObject("import QtQml; import Environment.WindowFrame; QtObject { readonly property var b: ColorSwitcher }", effect).b } catch (e) { nas = null } }
    readonly property color text: nas ? nas.text : Kirigami.Theme.textColor
    readonly property color area: nas ? nas.area : Kirigami.Theme.backgroundColor
    readonly property color chosenCount: nas ? nas.chosenCount : Kirigami.Theme.highlightColor
    readonly property color hover: nas ? nas.hover : Qt.alpha(text, 0.08)
    readonly property int corner: nas ? nas.corner : 8
    readonly property string textFont: nas ? nas.textFont : ""
    readonly property var texts: nas && nas.texts ? nas.texts : ({ addButton: "Add desktop", closeAction: "Close window", removeButton: "Remove desktop", blankMessage: "No open windows" })
    property bool opened: false
    // 0 = windows in place, 1 = spread in the overview
    property real procedure: 0
    // Durations and curves come from tokens.json; the system speed factor scales them
    onOpenedChanged: {
        motion.stop()
        motion.to = opened ? 1 : 0
        motion.duration = Kirigami.Units.longDuration * (opened ? @MOTION_LARGE@ : @MOTION_MEDIUM@) / 200
        motion.start()
    }
    NumberAnimation { id: motion; target: effect; property: "procedure"; easing.type: Easing.BezierSpline; easing.bezierCurve: [0.3, 0, 0.1, 1, 1, 1] }
    onProcedureChanged: if (procedure === 0 && !opened) visible = false

    function toggle() { if (opened) opened = false; else { takeColors(); visible = true; opened = true } }
    function closeUp() { opened = false }
    function go_over(window) { if (window) { if (window.desktops.length && window.desktops.indexOf(KWin.Workspace.currentDesktop) < 0) KWin.Workspace.currentDesktop = window.desktops[0]; KWin.Workspace.activeWindow = window } closeUp() }

    KWin.ShortcutHandler { name: "Prostredi Prehled"; text: "Overview of windows and desktops"; sequence: "Meta+Tab"; onActivated: effect.toggle() }
    KWin.SwipeGestureHandler { direction: KWin.SwipeGestureHandler.Up; fingerCount: 3; onActivated: if (!effect.opened) effect.toggle() }
    KWin.SwipeGestureHandler { direction: KWin.SwipeGestureHandler.Down; fingerCount: 3; onActivated: effect.closeUp() }

    delegate: Item {
        id: image
        readonly property var monitor: KWin.SceneView.screen
        readonly property bool main: monitor === KWin.Workspace.activeScreen
        readonly property var areas: KWin.Workspace.desktops
        property int chosenOne: -1
        property var spots: []
        focus: true

        // Pick the row count giving the largest thumbnails, never above real size
        function layOut() {
            const v = [], who = [], space = 32, hintLabel = 36, W = room.width, H = room.height
            for (let i = 0; i < windows.count; ++i) { const o = windows.itemAt(i); if (!o || !o.window) return; if (!o.isCounting) continue; who.push(i); v.push({ w: Math.max(1, o.window.width), h: Math.max(1, o.window.height) }) }
            let best = { v: 0, keyRows: [] }
            for (let r = 1; r <= v.length; ++r) {
                const goal = v.reduce((s, o) => s + o.w / o.h, 0) / r, keyRows = [[]]
                let s = 0
                v.forEach((o, i) => { const p = o.w / o.h; if (s > 0 && s + p / 2 > goal && keyRows.length < r) { keyRows.push([]); s = 0 } keyRows[keyRows.length - 1].push(i); s += p })
                let h = (H - (keyRows.length - 1) * space) / keyRows.length - hintLabel
                for (const series of keyRows) h = Math.min(h, (W - (series.length - 1) * space) / series.reduce((a, i) => a + v[i].w / v[i].h, 0))
                if (h > best.v) best = { v: h, keyRows: keyRows }
            }
            const m = [], tallness = best.v
            let y = room.y + (H - best.keyRows.length * (tallness + hintLabel) - (best.keyRows.length - 1) * space) / 2
            for (const series of best.keyRows) {
                const widths = series.map(i => Math.min(tallness, v[i].h) * v[i].w / v[i].h)
                let x = room.x + (W - widths.reduce((a, b) => a + b, 0) - (series.length - 1) * space) / 2
                series.forEach((i, k) => { const h = Math.min(tallness, v[i].h); m[who[i]] = { x: x, y: y + hintLabel + (tallness - h) / 2, w: widths[k], h: h }; x += widths[k] + space })
                y += tallness + hintLabel + space
            }
            spots = m
        }
        function offset(dx, dy) {
            const o = spots[chosenOne]
            if (!o) { chosenOne = spots.findIndex(c => c); return }
            let best = -1, d = 1e9
            spots.forEach((c, i) => {
                if (!c) return
                const x = c.x + c.w / 2 - o.x - o.w / 2, y = c.y + c.h / 2 - o.y - o.h / 2, forward = x * dx + y * dy, beside = Math.abs(x * dy) + Math.abs(y * dx)
                if (i !== chosenOne && forward > 1 && forward + 2 * beside < d) { d = forward + 2 * beside; best = i }
            })
            if (best >= 0) chosenOne = best
        }
        function desktopUnder(x, y) { for (let i = 0; i < desktopPreviews.count; ++i) { const p = desktopPreviews.itemAt(i), b = p.mapFromItem(image, x, y); if (p.contains(b)) return p.modelData } return null }

        Keys.onEscapePressed: effect.closeUp()
        Keys.onLeftPressed: offset(-1, 0)
        Keys.onRightPressed: offset(1, 0)
        Keys.onUpPressed: offset(0, -1)
        Keys.onDownPressed: offset(0, 1)
        Keys.onTabPressed: { for (let i = 1; i <= windows.count; ++i) if (spots[(chosenOne + i) % windows.count]) { chosenOne = (chosenOne + i) % windows.count; break } }
        Keys.onReturnPressed: { const o = windows.itemAt(chosenOne); effect.go_over(o ? o.window : null) }
        Keys.onEnterPressed: { const o = windows.itemAt(chosenOne); effect.go_over(o ? o.window : null) }
        Keys.onDeletePressed: { const o = windows.itemAt(chosenOne); if (o) o.window.closeWindow() }

        // ReleaseWithinBounds on all clicks, or a button click also closes the overview
        KWin.DesktopBackground { anchors.fill: parent; output: image.monitor; activity: KWin.Workspace.currentActivity; desktop: KWin.Workspace.currentDesktop }
        Rectangle { anchors.fill: parent; color: effect.area; opacity: 0.65 * effect.procedure }
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: effect.closeUp() }

        Item { id: room; x: 64; y: upper.height + 48; width: parent.width - 2 * x; height: parent.height - y - 48; onWidthChanged: Qt.callLater(image.layOut); onHeightChanged: Qt.callLater(image.layOut) }
        Text {
            anchors.centerIn: room; visible: !image.spots.some(m => m); opacity: effect.procedure
            text: effect.texts.blankMessage; color: effect.text; font { family: effect.textFont; pixelSize: 18; weight: 500 }
        }
        Repeater {
            id: windows
            onCountChanged: { if (image.chosenOne >= count) image.chosenOne = count - 1; Qt.callLater(image.layOut) }
            model: KWin.WindowFilterModel {
                activity: KWin.Workspace.currentActivity; desktop: KWin.Workspace.currentDesktop; screenName: image.monitor.name
                windowModel: windowList; minimizedWindows: true
                windowType: ~KWin.WindowFilterModel.Dock & ~KWin.WindowFilterModel.Desktop & ~KWin.WindowFilterModel.Notification & ~KWin.WindowFilterModel.CriticalNotification
            }
            delegate: Item {
                id: cell
                required property int index
                required property var window
                readonly property bool isCounting: !window.skipSwitcher
                readonly property bool chosen: image.chosenOne === index
                readonly property var spot: image.spots[index] ?? null
                readonly property real p: effect.procedure
                readonly property real zx: window.x - image.monitor.geometry.x
                readonly property real yInScreen: window.y - image.monitor.geometry.y
                visible: isCounting && spot !== null
                z: stroke.active ? 1000 : window.stackingOrder
                x: spot ? zx + (spot.x - zx) * p : zx
                y: spot ? yInScreen + (spot.y - yInScreen) * p : yInScreen
                width: spot ? window.width + (spot.w - window.width) * p : window.width
                height: spot ? window.height + (spot.h - window.height) * p : window.height
                opacity: window.minimized ? p : 1
                Component.onCompleted: if (KWin.Workspace.activeWindow === window) image.chosenOne = index
                Rectangle {
                    x: -10; y: -40; width: parent.width + 20; height: parent.height + 50; radius: effect.corner; opacity: cell.p
                    visible: !stroke.active; color: cell.chosen ? effect.chosenCount : mouse.hovered ? effect.hover : "transparent"
                }
                Item {
                    id: contents
                    width: parent.width; height: parent.height
                    scale: stroke.active ? Math.min(1, 220 / width) : 1; opacity: stroke.active ? 0.85 : 1
                    Behavior on scale { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                    KWin.WindowThumbnail { anchors.fill: parent; wId: cell.window.internalId }
                }
                Kirigami.Icon { id: icon; y: -32; width: 24; height: 24; source: cell.window.icon; opacity: cell.p; visible: !stroke.active }
                Text {
                    anchors { left: icon.right; leftMargin: 8; right: parent.right; rightMargin: closeAction.visible ? 32 : 0; verticalCenter: icon.verticalCenter }
                    visible: !stroke.active; opacity: cell.p; text: cell.window.caption; elide: Text.ElideRight; textFormat: Text.PlainText
                    color: effect.text; font { family: effect.textFont; pixelSize: 14; weight: 500 }
                }
                HoverHandler { id: mouse }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: effect.go_over(cell.window) }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; acceptedButtons: Qt.MiddleButton; onTapped: cell.window.closeWindow() }
                DragHandler {
                    id: stroke; target: contents
                    onActiveChanged: if (!active) {
                        const b = contents.mapToItem(image, contents.width / 2, contents.height / 2), destination = image.desktopUnder(b.x, b.y)
                        contents.x = 0; contents.y = 0
                        if (destination) cell.window.desktops = [destination]
                    }
                }
                PushButton { id: closeAction; anchors { right: parent.right; verticalCenter: icon.verticalCenter } visible: mouse.hovered || cell.chosen; opacity: cell.p; description: effect.texts.closeAction; onTapped: cell.window.closeWindow() }
                Accessible.role: Accessible.Button
                Accessible.name: window.caption
                Accessible.onPressAction: effect.go_over(window)
            }
        }

        Row {
            id: upper
            readonly property bool more: image.areas.length > 1
            readonly property int tallness: Math.max(72, Math.min(140, Math.round(image.height * 0.12)))
            anchors.horizontalCenter: parent.horizontalCenter
            y: 24 - (1 - effect.procedure) * (height + 24); height: more ? tallness + 32 : 40; spacing: 16; z: 500; opacity: effect.procedure
            Repeater {
                id: desktopPreviews
                model: upper.more ? image.areas : []
                delegate: Item {
                    id: single
                    required property var modelData
                    required property int index
                    readonly property bool ted: modelData === KWin.Workspace.currentDesktop
                    readonly property real reduction: upper.tallness / image.height
                    width: Math.round(image.width * reduction); height: upper.height
                    Rectangle { x: -6; y: -6; width: parent.width + 12; height: parent.height + 10; radius: effect.corner; color: single.ted ? effect.chosenCount : desktopMouse.hovered ? effect.hover : "transparent" }
                    Item {
                        width: parent.width; height: upper.tallness; clip: true
                        Item {
                            width: image.width; height: image.height; scale: single.reduction; transformOrigin: Item.TopLeft
                            KWin.DesktopBackground { anchors.fill: parent; output: image.monitor; activity: KWin.Workspace.currentActivity; desktop: single.modelData }
                            Repeater {
                                model: KWin.WindowFilterModel { activity: KWin.Workspace.currentActivity; desktop: single.modelData; screenName: image.monitor.name; windowModel: windowList; minimizedWindows: false; windowType: ~KWin.WindowFilterModel.Dock & ~KWin.WindowFilterModel.Desktop & ~KWin.WindowFilterModel.Notification & ~KWin.WindowFilterModel.CriticalNotification }
                                delegate: KWin.WindowThumbnail { required property var window; wId: window.internalId; x: window.x - image.monitor.geometry.x; y: window.y - image.monitor.geometry.y; width: window.width; height: window.height; z: window.stackingOrder }
                            }
                        }
                    }
                    Text { y: upper.tallness + 6; width: parent.width - (removeButton.visible ? 28 : 0); text: single.modelData.name; elide: Text.ElideRight; textFormat: Text.PlainText; color: effect.text; font { family: effect.textFont; pixelSize: 13; weight: single.ted ? 500 : 400 } }
                    PushButton { id: removeButton; anchors { right: parent.right; bottom: parent.bottom; bottomMargin: 2 } visible: desktopMouse.hovered; description: effect.texts.removeButton; onTapped: KWin.Workspace.removeDesktop(single.modelData) }
                    HoverHandler { id: desktopMouse }
                    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: { if (single.ted) effect.closeUp(); else KWin.Workspace.currentDesktop = single.modelData } }
                    Accessible.role: Accessible.Button
                    Accessible.name: modelData.name
                }
            }
            Rectangle {
                width: upper.more ? height : textLabel.implicitWidth + 60; height: upper.more ? upper.tallness : 40; radius: effect.corner
                color: effect.area
                Rectangle { anchors.fill: parent; radius: parent.radius; color: effect.hover; visible: addMouse.hovered }
                Rectangle { id: comma; x: upper.more ? (parent.width - width) / 2 : 18; anchors.verticalCenter: parent.verticalCenter; width: upper.more ? 20 : 14; height: 2; radius: 1; color: effect.text
                    Rectangle { anchors.centerIn: parent; width: 2; height: parent.width; radius: 1; color: effect.text } }
                Text { id: textLabel; visible: !upper.more; x: 42; anchors.verticalCenter: parent.verticalCenter; text: effect.texts.addButton; color: effect.text; font { family: effect.textFont; pixelSize: 14; weight: 500 } }
                HoverHandler { id: addMouse }
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: KWin.Workspace.createDesktop(image.areas.length, "") }
                Accessible.role: Accessible.Button
                Accessible.name: effect.texts.addButton
            }
        }
    }
    KWin.WindowModel { id: windowList }

    component PushButton: Rectangle {
        id: button
        property string description
        signal tapped()
        width: 24; height: 24; radius: Math.min(effect.corner, 12); color: buttonMouse.hovered ? Qt.alpha(effect.text, 0.18) : "transparent"
        Repeater { model: [45, -45]; Rectangle { required property int modelData; anchors.centerIn: parent; width: 13; height: 1.6; radius: 1; rotation: modelData; color: effect.text; antialiasing: true } }
        HoverHandler { id: buttonMouse }
        TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: button.tapped() }
        Accessible.role: Accessible.Button
        Accessible.name: description
    }
}
