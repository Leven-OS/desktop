// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.taskmanager as TaskManager
import Design
import Design.Core
import Shell.Core

Window {
    id: window
    property var sound: null
    property var microphone: null
    property var status: null
    property var media: null
    property var management: null
    property var menu: null
    readonly property bool dock: Settings.panelDock
    // The dock always floats, the wide panel follows the gaps mode
    readonly property int margin: dock ? Tokens.sizeSpace : Tokens.space
    readonly property int corner: dock ? Tokens.radiusL : Tokens.desktopRadius
    readonly property alias barX: toolRow.x
    readonly property alias barWidth: toolRow.width
    readonly property bool here: Frame.is_active === "" || Application.screens.length < 2 || Frame.is_active === window.screen.name
    readonly property bool shown: !Settings.panelAutohide || above.hovered || graceDeadline.running || Computer.opened !== ""

    // Window reaches the screen edge so a click in the corner hits the menu
    height: Tokens.panelDimension + margin
    color: "transparent"
    visible: false
    Component.onCompleted: { Frame.enqueue(window, Frame.Panel, Tokens.panelDimension); settle(); visible = true; graceDeadline.restart(); restore() }
    onWidthChanged: Qt.callLater(restore)
    onHeightChanged: { settle(); Qt.callLater(restore) }
    onCornerChanged: Qt.callLater(restore)
    onShownChanged: Qt.callLater(restore)
    onDockChanged: Qt.callLater(restore)
    readonly property bool autohide: Settings.panelAutohide
    onAutohideChanged: settle()
    function settle() { Frame.size(window, autohide ? 0 : height) }
    // Tells KWin where each icon is, so minimized windows fly to it
    Timer {
        id: places
        interval: 300
        onTriggered: {
            for (let i = 0; i < icons.count; ++i) {
                const item = icons.itemAt(i)
                if (!item) continue
                const p = item.mapToGlobal(0, 0)
                tasks.requestPublishDelegateGeometry(tasks.makeModelIndex(i), Qt.rect(p.x, p.y, item.width, item.height), item)
            }
        }
    }
    Connections { target: tasks; function onDataChanged() { places.restart() } function onRowsInserted() { places.restart() } function onRowsRemoved() { places.restart() } function onRowsMoved() { places.restart() } }
    function restore() {
        if (width <= 0) return
        const outside = toolRow.y < Tokens.panelDimension
        Glass.blur(window, outside ? Qt.rect(toolRow.x, toolRow.y, toolRow.width, toolRow.height) : Qt.rect(0, 0, 0, 0), corner, false)
        // Desktop stays clickable beside the dock, a hidden panel keeps an edge strip
        const x = dock ? toolRow.x : 0, s = dock ? toolRow.width : width
        Frame.clicking(window, shown ? Qt.rect(x, 0, s, height) : Qt.rect(x, height - 3, s, 3))
    }
    Timer { id: graceDeadline; interval: 600 }
    Connections {
        target: Daily
        function onTime() { if (tasks.data(tasks.activeTask, TaskManager.AbstractTasksModel.IsFullScreen) === true) Daily.stash(); else Daily.say() }
    }

    App { id: pinned; onlyKind: Settings.pinnedPanel }
    readonly property string programFormat: "application/x-leven-app"
    readonly property string rowFormat: "application/x-leven-panel"
    // A program dragged here: its id, or a shortcut file from the desktop
    function droppedProgram(d) {
        if (d.formats.includes(programFormat)) return d.getDataAsString(programFormat)
        const u = d.hasUrls && d.urls.length === 1 ? String(d.urls[0]) : ""
        return u.endsWith(".desktop") ? decodeURIComponent(u.slice(u.lastIndexOf("/") + 1, -8)) : ""
    }
    function iconId(line) { return String(tasks.data(tasks.makeModelIndex(line), TaskManager.AbstractTasksModel.AppId) || "").replace(/\.desktop$/, "") }
    // Puts the program before or after the icon at line; -1 is the end
    function placeProgram(d, id, line, after) {
        const from = d.formats.includes(rowFormat) ? Number(d.getDataAsString(rowFormat)) : -1
        let to = line < 0 ? icons.count : line + (after ? 1 : 0)
        let before = ""
        for (let i = to; i < icons.count && !before; ++i) if (i !== from && Settings.pinnedPanel.includes(iconId(i))) before = iconId(i)
        // Pinned ones move through the saved list; moving them in the model too splits icon and window
        if (from >= 0 && !Settings.pinnedPanel.includes(id)) { if (line >= 0 && from !== line) tasks.move(from, line) }
        else Settings.placeOnPanel(id, before)
    }
    AbovePanel {
        id: above_
        screen: window.screen
        below: Tokens.panelDimension + window.margin + Tokens.sizeSpace
        onSelection: i => tasks.requestActivate(i)
        onCloseWindow: i => tasks.requestClose(i)
    }
    // Windows of one icon; with more windows the model has a group
    function iconWindows(line) {
        const i = tasks.makeModelIndex(line), R = TaskManager.AbstractTasksModel, more = tasks.rowCount(i)
        const one = j => ({ index: j, label: tasks.data(j, 0) || "", icon: tasks.data(j, 1), uuid: String((tasks.data(j, R.WinIdList) || [""])[0]), is_active: tasks.data(j, R.IsActive) === true, dismissed: tasks.data(j, R.IsMinimized) === true })
        if (tasks.data(i, R.IsLauncher) || tasks.data(i, R.IsStartup)) return []
        return more > 0 ? Array.from({ length: more }, (_, k) => one(tasks.makeModelIndex(line, k))) : [one(i)]
    }
    function iconOffer(line, job, x) {
        const i = tasks.makeModelIndex(line), windows = iconWindows(line), id = String(job.model.AppId || "").replace(/\.desktop$/, "")
        const v = windows.length > 1 ? windows.map(o => ({ text: o.label, isChecked: o.is_active, action: () => tasks.requestActivate(o.index) })).concat([{ pathLine: true }]) : []
        if (!windows.length) v.push({ text: qsTr("Open"), action: () => tasks.requestActivate(i) })
        else if (job.model.CanLaunchNewInstance) v.push({ text: qsTr("New window"), action: () => tasks.requestNewInstance(i) })
        if (id) v.push({ text: Settings.pinnedPanel.includes(id) ? qsTr("Unpin from panel") : qsTr("Pin to panel"), action: () => Settings.togglePanel(id) })
        if (windows.length) v.push({ pathLine: true }, { text: windows.length > 1 ? qsTr("Close all windows") : qsTr("Close"), action: () => windows.forEach(o => tasks.requestClose(o.index)) })
        above_.closeUp(); menu.reveal(v, x)
    }
    Connections { target: Computer; function onPanelIcon(n) { const t = icons.itemAt(n - 1); if (t && window.screen.name === Icons.mainScreen) t.tapped() } }

    Item {
        anchors.fill: parent
        HoverHandler { id: above; onHoveredChanged: if (!hovered) graceDeadline.restart() }
    }
    Item {
        id: toolRow
        x: Math.round((window.width - width) / 2)
        y: window.shown ? 0 : window.height
        width: window.dock ? Math.min(window.width - 2 * window.margin, app.width + toRight.width + 9) : window.width - 2 * window.margin
        height: Tokens.panelDimension
        onXChanged: { Qt.callLater(window.restore); places.restart() }
        onYChanged: window.restore()
        onWidthChanged: { Qt.callLater(window.restore); places.restart() }
        Behavior on y { NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }

        Rectangle { anchors.fill: parent; radius: window.corner; color: Tokens.panel }
        MouseArea {
            anchors { fill: parent; bottomMargin: -window.margin }
            acceptedButtons: Qt.RightButton
            onClicked: m => window.menu.reveal([
                { text: qsTr("Task Manager"), action: () => Computer.launch(Windows.id + ".tasks") },
                { text: qsTr("Panel settings"), action: () => Computer.openSettings("panel") }], toolRow.x + m.x)
        }

        // Free room of the panel takes a program too
        DropArea {
            anchors.fill: parent
            onDropped: d => { const id = window.droppedProgram(d); if (!id) { d.accepted = false; return } window.placeProgram(d, id, -1, false); d.accept(Qt.CopyAction) }
        }

        Row {
            id: app
            height: parent.height
            PushButton {
                width: Tokens.menuButtonWidth; height: parent.height
                overhangLeft: window.margin; overhangBottom: window.margin; corner: 0; leftRadius: window.corner
                chosen: window.here && Computer.menuOpened
                hintLabel: qsTr("Menu")
                onTapped: Computer.toggleMenu()
                Character { anchors.centerIn: parent; name: "logo"; extent: Math.round(Tokens.panelDimension / 2); stroke: 2.2 }
            }
            Repeater {
                id: icons
                model: TaskManager.TasksModel {
                    id: tasks
                    launcherList: pinned.ids.map(id => "applications:" + id + ".desktop")
                    groupMode: TaskManager.TasksModel.GroupApplications
                    sortMode: TaskManager.TasksModel.SortManual
                    separateLaunchers: false
                    launchInPlace: true
                    filterByScreen: false
                }
                delegate: PushButton {
                    id: job
                    required property int index
                    required property var model
                    readonly property bool is_running: !model.IsLauncher && !model.IsStartup
                    readonly property bool is_active: model.IsActive === true
                    width: Tokens.panelButtonWidth; height: app.height
                    overhangBottom: window.margin; corner: 0
                    backdrop: is_active ? Tokens.is_active : "transparent"
                    hintLabel: Computer.appName(model.AppId || "", model.AppName || model.display || "")
                    onIsHoveredChanged: isHovered ? above_.wait(job, hintLabel, () => window.iconWindows(index)) : above_.leave(job)
                    Component.onDestruction: above_.forget(job)
                    onRightClick: x => window.iconOffer(index, job, job.mapToItem(null, x, 0).x)
                    Connections { target: tasks; enabled: above_.element === job; function onDataChanged() { Qt.callLater(above_.restore) } function onRowsRemoved() { Qt.callLater(above_.restore) } function onRowsInserted() { Qt.callLater(above_.restore) } }
                    onTapped: {
                        const i = tasks.makeModelIndex(index)
                        if (model.IsGroupParent) { if (above_.byClick && above_.element === job) above_.closeUp(); else above_.immediateLimit(job, hintLabel, () => window.iconWindows(index)); return }
                        above_.closeUp()
                        if (model.IsLauncher) tasks.requestActivate(i)
                        else if (model.IsActive) tasks.requestToggleMinimized(i)
                        else tasks.requestActivate(i)
                    }
                    onMiddle: tasks.requestNewInstance(tasks.makeModelIndex(index))
                    readonly property string programId: String(model.AppId || "").replace(/\.desktop$/, "")
                    dragData: { if (!programId) return null; const m = {}; m[window.programFormat] = programId; m[window.rowFormat] = String(index); return m }
                    // Files held over an icon bring its window up, a program dropped here takes this place
                    DropArea {
                        anchors.fill: parent
                        onEntered: d => { if (!window.droppedProgram(d) && !job.model.IsLauncher) raise.restart() }
                        onExited: raise.stop()
                        onDropped: d => {
                            raise.stop()
                            const id = window.droppedProgram(d)
                            if (!id) { d.accepted = false; return }
                            window.placeProgram(d, id, job.index, d.x > width / 2)
                            d.accept(Qt.CopyAction)
                        }
                        Timer { id: raise; interval: 500; onTriggered: { above_.closeUp(); tasks.requestActivate(tasks.makeModelIndex(job.index)) } }
                    }
                    Icon { anchors.centerIn: parent; sourceRef: job.model.decoration; extent: Tokens.panelIcon; opacity: job.model.IsStartup ? 0.55 : 1 }
                    Indicator {
                        readonly property var how_many: Progresses.ratios[String(job.model.AppId || "").replace(/\.desktop$/, "")]
                        visible: how_many !== undefined; ratio: how_many ?? 0
                        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 6 }
                        width: Tokens.panelIcon; height: 4
                    }
                    Rectangle {
                        // Short dash = running, full width in accent = active
                        visible: job.is_running
                        anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter }
                        width: job.is_active ? parent.width : 16; height: 2
                        color: job.is_active ? Tokens.accent : Tokens.text2
                        Behavior on width { NumberAnimation { duration: Tokens.durationSmall; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
                    }
                }
            }
        }

        Row {
            id: toRight
            anchors.right: parent.right
            height: parent.height
            Rectangle { visible: window.dock; width: 1; height: parent.height - 2 * Tokens.space3; anchors.verticalCenter: parent.verticalCenter; color: Tokens.edge }
            TaskManager.VirtualDesktopInfo { id: areas }
            Repeater {
                model: areas.numberOfDesktops > 1 ? areas.numberOfDesktops : 0
                delegate: PushButton {
                    id: area
                    required property int index
                    readonly property bool ted: areas.desktopIds[index] === areas.currentDesktop
                    width: 32; height: toRight.height
                    overhangBottom: window.margin; corner: 0
                    hintLabel: areas.desktopNames[index] ?? ""
                    onTapped: Windows.goToDesktop(areas.desktopIds[index])
                    onWheelTurn: o => { const destination = areas.desktopIds.indexOf(areas.currentDesktop) - Math.sign(o); if (destination >= 0 && destination < areas.numberOfDesktops) Windows.goToDesktop(areas.desktopIds[destination]) }
                    Rectangle { anchors.centerIn: parent; width: 24; height: 24; radius: Tokens.radiusS; color: Tokens.is_active; visible: area.ted }
                    TextLabel { anchors.centerIn: parent; styleName: area.ted ? "emphasis" : "text"; color: area.ted ? Tokens.text : Tokens.text2; text: area.index + 1 }
                }
            }
            PushButton {
                visible: window.media !== null && window.media.je
                width: visible ? isPlaying.width + 2 * Tokens.space2 : 0; height: parent.height
                overhangBottom: window.margin; corner: 0
                chosen: window.here && Computer.opened === "sidebar" && Computer.sidebarPart === 1
                hintLabel: qsTr("Player") + (window.media && window.media.je ? ": " + window.media.p.track : "")
                onTapped: Computer.toggleSidebar(1)
                onMiddle: window.media.p.PlayPause()
                Row {
                    id: isPlaying
                    x: Tokens.space2; anchors.verticalCenter: parent.verticalCenter; spacing: Tokens.space2
                    Rectangle {
                        width: Tokens.panelIcon; height: width; radius: Tokens.radiusXs; color: Tokens.lowered; clip: true; anchors.verticalCenter: parent.verticalCenter
                        Image { id: small_calendar; anchors.fill: parent; source: window.media && window.media.je ? window.media.p.artUrl : ""; sourceSize { width: 96; height: 96 } fillMode: Image.PreserveAspectCrop; asynchronous: true }
                        Character { visible: small_calendar.status !== Image.Ready; anchors.centerIn: parent; name: "music"; extent: 16 }
                    }
                    Column {
                        visible: !window.dock && window.width > 1200; anchors.verticalCenter: parent.verticalCenter; width: Math.min(140, Math.max(song.implicitWidth, artistName.implicitWidth))
                        TextLabel { id: song; width: parent.width; elide: Text.ElideRight; styleName: "emphasis"; text: window.media && window.media.je ? window.media.p.track : "" }
                        TextLabel { id: artistName; width: parent.width; elide: Text.ElideRight; styleName: "male"; text: window.media ? window.media.artistName : "" }
                    }
                }
            }
            Repeater {
                model: RunningJobs
                delegate: PushButton {
                    id: runningJobs
                    required property int index
                    required property string label
                    required property var icon
                    required property string description
                    required property bool mask
                    width: 34; height: parent.height
                    overhangBottom: window.margin; corner: 0
                    hintLabel: description ? label + ", " + description : label
                    onIsHoveredChanged: isHovered ? above_.wait(runningJobs, hintLabel, () => []) : above_.leave(runningJobs)
                    Component.onDestruction: above_.forget(runningJobs)
                    function kde(co) { const p = mapToGlobal(width / 2, 0); co(index, p.x, p.y) }
                    onTapped: kde((i, x, y) => { above_.closeUp(); RunningJobs.click(i, x, y, window) })
                    onRightClick: kde((i, x, y) => { above_.closeUp(); RunningJobs.wantMenu(i, x, y) })
                    onMiddle: kde((i, x, y) => RunningJobs.middle(i, x, y))
                    onWheelTurn: o => RunningJobs.wheelTurn(index, o)
                    Icon { anchors.centerIn: parent; extent: 20; sourceRef: runningJobs.icon; isMask: runningJobs.mask; color: Tokens.text }
                }
            }
            PushButton {
                id: sharesExtents
                visible: Picture.who.length > 0
                width: visible ? 40 : 0; height: parent.height
                overhangBottom: window.margin; corner: 0
                hintLabel: qsTr("Your screen is shared with: %1").arg(Picture.who.join(", "))
                onIsHoveredChanged: isHovered ? above_.wait(sharesExtents, hintLabel, () => []) : above_.leave(sharesExtents)
                function selection() {
                    above_.closeUp()
                    window.menu.reveal(Picture.who.map(j => ({ text: qsTr("Watching: %1").arg(j), is_off: true })).concat([{ pathLine: true }, { text: qsTr("Stop sharing"), action: () => Picture.terminate() }]), mapToItem(null, width / 2, 0).x)
                }
                onTapped: selection()
                onRightClick: selection()
                Character { anchors.centerIn: parent; name: "screen" }
            }
            PushButton {
                id: visibleToAll
                visible: Sharing.mode === "everyone"
                width: visible ? 40 : 0; height: parent.height
                overhangBottom: window.margin; corner: 0
                hintLabel: qsTr("Everyone nearby can see this computer. Click to turn it off.")
                onIsHoveredChanged: isHovered ? above_.wait(visibleToAll, hintLabel, () => []) : above_.leave(visibleToAll)
                onTapped: { above_.closeUp(); Sharing.setMode("mine") }
                Character { anchors.centerIn: parent; name: "share" }
            }
            PushButton {
                id: viewer
                visible: Camera.who.length > 0
                width: visible ? 40 : 0; height: parent.height
                overhangBottom: window.margin; corner: 0
                hintLabel: qsTr("The camera is used by: %1").arg(Camera.who.join(", "))
                onIsHoveredChanged: isHovered ? above_.wait(viewer, hintLabel, () => []) : above_.leave(viewer)
                // No option to turn off another program's camera, impossible without a manager
                function selection() {
                    above_.closeUp()
                    window.menu.reveal(Camera.who.map(j => ({ text: qsTr("Watching: %1").arg(j), is_off: true })).concat([{ pathLine: true },
                        { text: qsTr("Privacy settings"), action: () => Computer.openSettings("privacy") }]), mapToItem(null, width / 2, 0).x)
                }
                onTapped: selection()
                onRightClick: selection()
                Character { anchors.centerIn: parent; name: "camera" }
            }
            PushButton {
                id: listener
                readonly property var who: window.microphone ? window.microphone.listeners : []
                visible: who.length > 0
                width: visible ? 40 : 0; height: parent.height
                overhangBottom: window.margin; corner: 0
                hintLabel: window.microphone && window.microphone.turnedOn ? qsTr("Listening to the microphone: %1").arg(who.join(", ")) : qsTr("The microphone is turned off")
                onIsHoveredChanged: isHovered ? above_.wait(listener, hintLabel, () => []) : above_.leave(listener)
                function selection() {
                    above_.closeUp()
                    window.menu.reveal(who.map(j => ({ text: qsTr("Listening: %1").arg(j), is_off: true })).concat([{ pathLine: true },
                        { text: window.microphone.turnedOn ? qsTr("Turn off the microphone") : qsTr("Turn on the microphone"), action: () => window.microphone.apply(!window.microphone.turnedOn) },
                        { text: qsTr("Privacy settings"), action: () => Computer.openSettings("privacy") }]), mapToItem(null, width / 2, 0).x)
                }
                onTapped: selection()
                onRightClick: selection()
                Character { anchors.centerIn: parent; name: window.microphone && window.microphone.turnedOn ? "microphone" : "noMicrophone" }
            }
            PushButton {
                id: flashDrive
                visible: Drives.list.length > 0
                width: visible ? 40 : 0; height: parent.height
                overhangBottom: window.margin; corner: 0
                hintLabel: qsTr("Connected drives")
                function selection() {
                    const v = [], seen = []
                    for (const d of Drives.list) v.push({ text: qsTr("Open %1").arg(d.label), is_off: d.working, action: () => Drives.open_up(d.id) })
                    v.push({ pathLine: true })
                    // Eject the whole disk even with multiple partitions
                    for (const d of Drives.list) if (!seen.includes(d.disk)) { seen.push(d.disk); v.push({ text: qsTr("Eject %1").arg(d.label), is_off: d.working, action: () => Drives.eject(d.id) }) }
                    window.menu.reveal(v, mapToItem(null, width / 2, 0).x)
                }
                onTapped: selection()
                onRightClick: selection()
                Character { anchors.centerIn: parent; name: "flashDrive" }
            }
            PushButton {
                width: stash.width + 2 * Tokens.space3; height: parent.height
                overhangBottom: window.margin; corner: 0
                chosen: window.here && Computer.opened === "sidebar" && Computer.sidebarPart === 2; backdrop: receiving.containsDrag ? Tokens.is_active : "transparent"
                hintLabel: qsTr("Shelf") + (Stashed.count ? ", " + qsTr("%n item(s)", "", Stashed.count) : "")
                onTapped: Computer.toggleSidebar(2)
                Row {
                    id: stash
                    anchors.centerIn: parent; spacing: Tokens.space1
                    Character { anchors.verticalCenter: parent.verticalCenter; name: "stash" }
                    TextLabel { visible: Stashed.count > 0; anchors.verticalCenter: parent.verticalCenter; text: Stashed.count; font.features: ({ "tnum": 1 }) }
                }
                DropArea {
                    id: receiving
                    anchors.fill: parent
                    onContainsDragChanged: { Computer.isDragging = containsDrag; if (containsDrag) hold.restart(); else hold.stop() }
                    onDropped: d => { if (d.hasUrls) Stashed.addFiles(d.urls); else if (d.hasText) Stashed.addText(d.text); d.accept(Qt.CopyAction) }
                    Timer { id: hold; interval: 400; onTriggered: receiving.openHere() }
                    // A drag does not move KWin's active screen, so the panel names its own
                    function openHere() {
                        Frame.aim(window.screen.name)
                        if (Computer.opened === "sidebar" && !window.here) Computer.closeUp()
                        if (Computer.opened !== "sidebar" || Computer.sidebarPart !== 2) Computer.toggleSidebar(2)
                        Frame.aim("")
                    }
                }
            }
            PushButton {
                width: chars.width + 2 * Tokens.space4; height: parent.height
                overhangBottom: window.margin; corner: 0
                chosen: window.here && Computer.quickSettingsOpen
                hintLabel: qsTr("Quick settings")
                onTapped: Computer.toggleQuickSettings()
                onWheelTurn: o => { if (window.sound) window.sound.add(o * 5) }
                Row {
                    id: chars
                    anchors.centerIn: parent; spacing: Tokens.space3
                    Character { visible: window.status.wifi.isAvailable; name: window.status.wifi.value ? "wifi" : "wifiOff" }
                    Character { visible: window.sound !== null && window.sound.output !== null; name: window.sound ? window.sound.character : "sound" }
                    Row {
                        visible: window.status.battery >= 0; spacing: Tokens.space1
                        Character { name: window.status.charging ? "charging" : "battery" }
                        TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "male"; color: Tokens.text; text: qsTr("%1 %").arg(window.status.battery) }
                    }
                    Character { visible: !window.status.wifi.isAvailable && window.status.battery < 0 && !(window.sound && window.sound.output); name: "advanced" }
                }
            }
            PushButton {
                readonly property int newCount: window.management ? window.management.history.unreadNotificationsCount : 0
                width: clock.width + 2 * Tokens.space3 + 2 + (newCount ? 24 : 0); height: parent.height
                overhangBottom: window.margin; corner: 0; rightRadius: window.corner
                chosen: window.here && Computer.opened === "sidebar" && Computer.sidebarPart === 0
                hintLabel: time.text + " " + dayDate.text + ", " + qsTr("calendar and notifications") + (newCount ? ", " + qsTr("%n new", "", newCount) : "")
                onTapped: Computer.toggleSidebar(0)
                Rectangle {
                    visible: parent.parent.newCount > 0
                    anchors { right: parent.right; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter }
                    width: Math.max(18, count.width + 8); height: 18; radius: Tokens.radiusM; color: Settings.doNotDisturb ? Tokens.is_active : Tokens.fill
                    TextLabel { id: count; anchors.centerIn: parent; styleName: "male"; color: Settings.doNotDisturb ? Tokens.text : Tokens.fillText; text: Math.min(99, parent.parent.parent.newCount) }
                }
                Column {
                    id: clock
                    x: Tokens.space3 + 1; anchors.verticalCenter: parent.verticalCenter
                    readonly property date ted: Minutes.ted
                    TextLabel { id: time; anchors.right: parent.right; styleName: "emphasis"; text: clock.ted.toLocaleTimeString(Qt.locale(), Settings.clock12h ? (Settings.clockSeconds ? "h:mm:ss AP" : "h:mm AP") : (Settings.clockSeconds ? "H:mm:ss" : "H:mm")); font.features: ({ "tnum": 1 }) }
                    TextLabel { id: dayDate; visible: Settings.clockDate; anchors.right: parent.right; styleName: "male"; text: clock.ted.toLocaleDateString(Qt.locale(), qsTr("ddd M/d")); font.features: ({ "tnum": 1 }) }
                }
            }
        }
    }
}
