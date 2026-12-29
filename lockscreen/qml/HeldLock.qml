// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Environment.HeldLock
import Design
import Design.Core

// Lock screen: clock when idle, password card on input; KDE verifies the password
Item {
    id: lockscreen
    property bool canSuspend: false
    signal suspend()
    property string message
    // System message such as lockout duration, may be long
    property string telling
    // Password typed before the system is ready again after an error
    property string prepared
    property bool waiting: false
    readonly property bool pin: pinWords.asks(authenticator.promptForSecret)
    // What the last answer was, the question may be gone by the time it fails
    property bool pinTried: false
    PinWords { id: pinWords }
    // Card visible; the field always has the keyboard so no first letter is lost
    property bool uncovered: false
    property bool hint: false
    // Open corner menu: accessibility, power or none
    property string expanded
    property bool too_large: false
    property bool contrast: false
    readonly property real measure: too_large ? 1.3 : 1
    readonly property date od: new Date()
    readonly property color sheetColor: Tokens.lockscreen
    function reveal() { uncovered = true; secret.takeFocus() }
    function conceal() { erase(); hint = false; expanded = ""; message = ""; telling = ""; secret.revealed = false; uncovered = false; secret.takeFocus() }
    property date ted: new Date()
    readonly property string name: typeof kscreenlocker_userName === "undefined" ? "" : kscreenlocker_userName
    readonly property string picture: typeof kscreenlocker_userImage === "undefined" || !kscreenlocker_userImage ? "" : "file://" + kscreenlocker_userImage.split("/").map(encodeURIComponent).join("/")
    function erase() { secret.text = ""; prepared = ""; waiting = false }
    function unlock() { if (waiting) return; waiting = true; message = ""; if (again.running) prepared = secret.text; else { pinTried = pin; authenticator.respond(secret.text) } }
    function usePassword() { pinTried = false; message = ""; authenticator.respond("") }
    Component.onCompleted: { authenticator.startAuthenticating(); secret.takeFocus() }

    Connections {
        target: authenticator
        function onFailed(kind) {
            // Nonzero kind is a fingerprint reader etc. with its own attempts
            if (kind !== 0) return
            lockscreen.erase(); lockscreen.reveal(); lockscreen.message = lockscreen.pinTried ? qsTr("Wrong PIN. Try again.") : qsTr("Wrong password. Try again."); secret.reject(); again.restart()
        }
        function onSucceeded() { Qt.quit() }
        function onPromptForSecretChanged() { secret.takeFocus(); if (lockscreen.prepared) { const h = lockscreen.prepared; lockscreen.prepared = ""; if (lockscreen.pin) { lockscreen.waiting = false; secret.reject() } else authenticator.respond(h) } }
        function onInfoMessageChanged() { if (authenticator.infoMessage) lockscreen.telling = pinWords.say(authenticator.infoMessage) }
        function onErrorMessageChanged() { if (authenticator.errorMessage) lockscreen.telling = pinWords.say(authenticator.errorMessage) }
    }
    // The system waits after an error to block brute force
    Timer { id: again; interval: 3000; onTriggered: { authenticator.startAuthenticating(); secret.takeFocus() } }
    Timer { interval: 1000; repeat: true; running: lockscreen.visible; onTriggered: { const t = new Date(); if (t.getMinutes() !== lockscreen.ted.getMinutes()) lockscreen.ted = t } }

    Item {
        id: scene
        anchors.fill: parent
        scale: lockscreen.uncovered && !Tokens.reduceMotion ? 1.05 : 1
        Behavior on scale { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
        readonly property bool ours: custom.status !== Image.Ready
        Image { id: custom; anchors.fill: parent; source: Settings.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize.width: 3840; asynchronous: true }
        Image { id: defaults; anchors.fill: parent; visible: scene.ours; source: Tokens.wallpaper; fillMode: Image.PreserveAspectCrop; asynchronous: true }
        // A custom photo needs dimming for white text, ours do not
        Rectangle { anchors.fill: parent; visible: !scene.ours; color: Tokens.shadow; opacity: 0.28 }

        Column {
            id: time
            anchors.horizontalCenter: parent.horizontalCenter
            readonly property int digit: Math.round(lockscreen.height * 0.235)
            y: Math.round(lockscreen.height * 0.27) - (lockscreen.uncovered && !Tokens.reduceMotion ? 48 : 0)
            opacity: lockscreen.uncovered ? 0 : 1; visible: opacity > 0
            Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } }
            Behavior on y { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
            layer.enabled: true
            layer.effect: MultiEffect { autoPaddingEnabled: true; shadowEnabled: true; shadowColor: Tokens.shadow; shadowOpacity: 0.22; shadowBlur: 1; shadowVerticalOffset: 4 }
            Text {
                anchors.horizontalCenter: parent.horizontalCenter
                height: Math.round(time.digit * 1.02); verticalAlignment: Text.AlignVCenter
                text: lockscreen.ted.toLocaleTimeString(Qt.locale(), "H:mm"); color: Tokens.fillText
                font { family: Tokens.strongFont; pixelSize: time.digit; weight: Tokens.weightClock; letterSpacing: -time.digit * 0.04 }
            }
            Text { anchors.horizontalCenter: parent.horizontalCenter; topPadding: Math.round(lockscreen.height * 0.022); readonly property string den: lockscreen.ted.toLocaleDateString(Qt.locale(), qsTr("dddd, MMMM d")); text: den.charAt(0).toUpperCase() + den.slice(1); color: Tokens.fillText; font { family: Tokens.strongFont; pixelSize: Math.round(lockscreen.height * 0.0315); weight: Tokens.weightStrong } }
        }
    }
    // Blur a downscaled image, cheap at any screen size
    Item {
        anchors.fill: parent; clip: true
        opacity: lockscreen.uncovered ? 1 : 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
        Image { id: small; anchors.fill: parent; visible: false; source: scene.ours ? Tokens.wallpaper : Settings.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize.width: 480; asynchronous: true }
        MultiEffect { anchors { fill: parent; margins: -72 } source: small; autoPaddingEnabled: false; blurEnabled: true; blur: 1; blurMax: 64; blurMultiplier: 1; saturation: 0.12 }
        Rectangle { anchors.fill: parent; color: Tokens.shadow; opacity: 0.18 }
    }
    MouseArea { anchors.fill: parent; cursorShape: Qt.ArrowCursor; onClicked: { if (lockscreen.expanded) lockscreen.expanded = ""; else lockscreen.reveal() } }
    // A typed password does not stay on screen when the user leaves
    Timer { id: idleTime; interval: 30000; running: lockscreen.uncovered && !lockscreen.waiting; onTriggered: lockscreen.conceal() }

    // Prompt at top center, backed for light wallpapers
    Rectangle { anchors { fill: prompt; margins: -Tokens.space3; leftMargin: -Tokens.space4; rightMargin: -Tokens.space4 } radius: Tokens.radiusM; color: lockscreen.sheetColor; opacity: prompt.opacity }
    Row {
        id: prompt
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 44 }
        spacing: Tokens.space3
        opacity: lockscreen.uncovered || alarm.ringing.length ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } }
        Character { anchors.verticalCenter: parent.verticalCenter; name: "lockscreen"; tint: Tokens.text }
        TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; color: Tokens.text; text: qsTr("Unlock with the space bar") }
    }

    Item {
        id: card
        width: 500; height: contents.height
        scale: lockscreen.measure * (lockscreen.uncovered || Tokens.reduceMotion ? 1 : 0.96)
        anchors { centerIn: parent; verticalCenterOffset: lockscreen.uncovered ? 0 : Tokens.entranceOffset * 2 }
        opacity: lockscreen.uncovered ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } }
        Behavior on scale { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
        Behavior on anchors.verticalCenterOffset { NumberAnimation { duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
        RectangularShadow { anchors.fill: parent; radius: Tokens.radiusL; offset.y: 24; blur: 64; spread: -8; color: Qt.alpha(Tokens.shadow, 0.6) }
        Rectangle { anchors.fill: parent; radius: Tokens.radiusL; color: lockscreen.sheetColor }
        // Hidden card must not catch clicks; not enabled, the field must keep the keyboard
        MouseArea { anchors.fill: parent; z: lockscreen.uncovered ? -1 : 1; onClicked: lockscreen.reveal() }
        Column {
            id: contents
            width: parent.width
            Item {
                width: parent.width; height: 98
                Avatar { id: portrait; x: 22; anchors.verticalCenter: parent.verticalCenter; extent: 58; picture: lockscreen.picture; name: lockscreen.name }
                Column {
                    anchors { left: portrait.right; right: toggleButton.visible ? toggleButton.left : parent.right; leftMargin: Tokens.space4; rightMargin: Tokens.space2; verticalCenter: parent.verticalCenter }
                    TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "headline"; text: lockscreen.name }
                    TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "male"; color: Tokens.text2; text: qsTr("Locked since %1").arg(lockscreen.od.toLocaleTimeString(Qt.locale(), "H:mm")) }
                }
                PushButton {
                    id: toggleButton
                    visible: computer.trial || (people.item !== null && people.item.supported)
                    anchors { right: parent.right; rightMargin: 22; verticalCenter: parent.verticalCenter }
                    width: differs.width + 2 * Tokens.space3; height: 36; backdrop: Tokens.button; hintLabel: qsTr("Switch user"); activeFocusOnTab: lockscreen.uncovered
                    onTapped: { lockscreen.conceal(); if (!computer.trial) people.item.toggle() }
                    Row { id: differs; anchors.centerIn: parent; spacing: Tokens.space2; Character { anchors.verticalCenter: parent.verticalCenter; name: "person"; extent: 16 } TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; font.pixelSize: Tokens.fontButton; text: qsTr("Switch user") } }
                }
            }
            Item {
                x: 22; width: parent.width - 2 * x; height: 52
                SignInField {
                    id: secret
                    anchors.fill: parent; textFont: Tokens.fontText
                    hint: lockscreen.pin ? qsTr("PIN") : qsTr("Password"); hintLabel: qsTr("Unlock"); canReveal: true
                    otherWay: lockscreen.pin ? qsTr("Use password") : ""; onOtherWayChosen: lockscreen.usePassword()
                    message: lockscreen.message; error: lockscreen.message !== ""; verifying: lockscreen.waiting
                    caps: capsStatus.item !== null && capsStatus.item.locked
                    // Space only wakes the screen, not part of the password
                    onWriter: { if (!lockscreen.uncovered) { if (text === " ") text = ""; lockscreen.uncovered = true } else lockscreen.message = ""; if (idleTime.running) idleTime.restart() }
                    onConfirmed: if (!lockscreen.uncovered) lockscreen.reveal(); else lockscreen.unlock()
                    onGeneric: if (!lockscreen.uncovered) lockscreen.reveal()
                    onCancelled: lockscreen.conceal()
                }
            }
            Item {
                x: 22; width: parent.width - 2 * x; height: visible ? messageText.height + Tokens.space3 : 0; visible: messageText.text !== ""
                TextLabel { id: messageText; width: parent.width; anchors.bottom: parent.bottom; wrapMode: Text.Wrap; textFormat: Text.PlainText; color: Tokens.warning; text: lockscreen.telling }
            }
            Item {
                visible: lockscreen.hint
                x: 22; width: parent.width - 2 * x; height: visible ? keyRows.height + Tokens.space3 : 0
                TextLabel { id: keyRows; width: parent.width; anchors.bottom: parent.bottom; wrapMode: Text.Wrap; color: Tokens.text2; text: qsTr("Check Caps Lock and the keyboard language: on a Czech keyboard, Y and Z are swapped and numbers need Shift. If you forgot the password, another administrator of this computer can set a new one in Settings, Account.") }
            }
            Item {
                width: parent.width; height: 56
                Loader { id: keyboard; anchors { left: parent.left; leftMargin: Tokens.space4; verticalCenter: parent.verticalCenter } source: "qrc:/Design/components/KeyboardLayout.qml" }
                PushButton {
                    anchors.centerIn: parent
                    width: unavailable.width + 2 * Tokens.space2; height: 36; hintLabel: qsTr("Can't sign in?"); activeFocusOnTab: lockscreen.uncovered
                    onTapped: { lockscreen.hint = !lockscreen.hint; secret.takeFocus() }
                    TextLabel { id: unavailable; anchors.centerIn: parent; styleName: "emphasis"; font.pixelSize: Tokens.fontButton; text: qsTr("Can't sign in?") }
                }
            }
        }
    }
    Loader { id: capsStatus; source: "qrc:/Design/components/CapsLock.qml" }
    Loader { id: media; source: "Media.qml" }
    Loader { id: people; source: "People.qml" }
    Computer { id: computer }
    Music {
        media: media.item; color: lockscreen.sheetColor
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 36 }
        opacity: lockscreen.uncovered ? 0 : 1; enabled: !lockscreen.uncovered
        Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } }
    }

    PropertyValue { id: wifi; service: "org.freedesktop.NetworkManager"; path: "/org/freedesktop/NetworkManager"; iface: "org.freedesktop.NetworkManager"; name: "WirelessEnabled"; onlyWhen: "RadioFlags" }
    PropertyValue { id: charge; service: "org.freedesktop.UPower"; path: "/org/freedesktop/UPower/devices/DisplayDevice"; iface: "org.freedesktop.UPower.Device"; name: "Percentage"; onlyWhen: "IsPresent" }
    PropertyValue { id: power; service: "org.freedesktop.UPower"; path: "/org/freedesktop/UPower/devices/DisplayDevice"; iface: "org.freedesktop.UPower.Device"; name: "State"; onlyWhen: "IsPresent" }
    Rectangle {
        visible: wifi.isAvailable || charge.isAvailable
        anchors.horizontalCenter: parent.horizontalCenter; y: Math.round(lockscreen.height * 0.646)
        width: status.width + 2 * Tokens.space4; height: 46; radius: Tokens.radiusM; color: lockscreen.sheetColor
        opacity: lockscreen.uncovered ? 0 : 1
        Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } }
        Row {
            id: status
            anchors.centerIn: parent; spacing: 22
            Character { visible: wifi.isAvailable; anchors.verticalCenter: parent.verticalCenter; name: wifi.value ? "wifi" : "wifiOff" }
            Row {
                visible: charge.isAvailable; anchors.verticalCenter: parent.verticalCenter; spacing: Tokens.space2
                Character { anchors.verticalCenter: parent.verticalCenter; name: power.value === 1 || power.value === 4 ? "charging" : "battery" }
                TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "emphasis"; text: qsTr("%1 %").arg(Math.round(charge.value || 0)) }
            }
        }
    }
    Pill { id: accessibility; anchors { left: parent.left; bottom: parent.bottom; leftMargin: 40; bottomMargin: 36 } character: "accessibility"; arrow: true; backdrop: lockscreen.sheetColor; hintLabel: qsTr("Accessibility"); expanded: lockscreen.expanded === "accessibility"; onTapped: lockscreen.expanded = expanded ? "" : "accessibility" }
    Pill { id: shutdown; anchors { right: parent.right; bottom: parent.bottom; rightMargin: 40; bottomMargin: 36 } visible: lockscreen.canSuspend || computer.canPowerOff || computer.canRestart; character: "turnOff"; arrow: true; backdrop: lockscreen.sheetColor; hintLabel: qsTr("Turn off"); expanded: lockscreen.expanded === "shutdown"; onTapped: lockscreen.expanded = expanded ? "" : "shutdown" }
    Options {
        visible: lockscreen.expanded !== ""
        x: lockscreen.expanded === "shutdown" ? parent.width - width - 40 : 40; anchors { bottom: accessibility.top; bottomMargin: Tokens.space2 }
        color: lockscreen.sheetColor
        onChosenCount: lockscreen.expanded = ""
        entries: lockscreen.expanded === "accessibility" ? [
            { text: qsTr("Larger sign-in"), description: qsTr("Bigger letters and buttons"), character: "searchField", is_on: lockscreen.too_large, action: () => { lockscreen.too_large = !lockscreen.too_large; lockscreen.reveal() } },
            { text: qsTr("Higher contrast"), description: qsTr("Solid background behind text"), character: "design", is_on: lockscreen.contrast, action: () => { lockscreen.contrast = !lockscreen.contrast; lockscreen.reveal() } }
        ] : lockscreen.expanded === "shutdown" ? [
            lockscreen.canSuspend || computer.trial ? { text: qsTr("Sleep"), description: qsTr("Your work stays open"), character: "month", action: () => { if (!computer.trial) lockscreen.suspend() } } : null,
            computer.canRestart ? { text: qsTr("Restart"), description: qsTr("Unsaved work will be lost"), character: "redo", action: () => computer.reboot() } : null,
            computer.canPowerOff ? { text: qsTr("Turn off"), description: qsTr("Unsaved work will be lost"), character: "turnOff", action: () => computer.turnOff() } : null
        ].filter(Boolean) : []
    }
    Alarm { id: alarm }
    RingingCard { visible: alarm.ringing.length > 0; anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 44 } ringing: alarm.ringing; onTurnOff: { alarm.turnOff(); secret.takeFocus() } onPostpone: { alarm.stash(); secret.takeFocus() } }
}
