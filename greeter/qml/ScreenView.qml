// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Design
import Design.Core
import Greeter.Core

Item {
    id: o
    property bool main: true
    property bool too_large: false
    // One design unit; scales with the screen, fonts and buttons have their own minimum
    readonly property real u: Math.min(1.8, Math.max(0.8, Math.min(height / 1080, width / 1280))) * (too_large ? 1.3 : 1)
    readonly property int textFont: Math.max(Tokens.fontText, Math.round(15 * u))
    readonly property int driver: Math.max(Tokens.sizeTargetTouch, Math.round(46 * u))
    readonly property int margin: Math.round(Math.min(36, Math.max(12, Math.min(width, height) * 0.022)))
    readonly property bool isLow: width > height && height / (too_large ? 1.3 : 1) < 640
    readonly property bool isPortrait: height > width
    readonly property bool household: Environment.look.arrangement === "household" && People.list.length > 1
    readonly property alias blurred: blurred
    property int chosenOne: 0
    readonly property var person: People.list[chosenOne] || { id: "", name: qsTr("Sign in"), picture: "" }
    property string manualName
    property string message
    property bool error: false
    property int is_bad: 0
    readonly property bool verifying: Greetd.status === Greetd.Verifying
    readonly property bool success: Greetd.status === Greetd.Allowed || Greetd.status === Greetd.Launches
    readonly property bool withoutPassword: Greetd.status === Greetd.WithoutPassword
    readonly property bool caps: capsStatus.item !== null && capsStatus.item.locked
    readonly property string hint: !person.id && !manualName ? qsTr("User name") : Greetd.status === Greetd.Asking && Greetd.pin ? qsTr("PIN") : Greetd.status === Greetd.Asking && Greetd.question ? Greetd.question : qsTr("Password")
    readonly property string messageText: Greetd.status === Greetd.Unreachable ? qsTr("Sign-in is starting…") : message || pinWords.say(Greetd.message)
    PinWords { id: pinWords }
    // A password typed before being asked waits
    property string prepared
    signal reject()
    signal takeFocus()
    function selection(i) { if (success || i === chosenOne) return; chosenOne = i; begin() }
    // The look's image applies to all, else each user's wallpaper
    readonly property url background_mode: Environment.look.background_mode || People.design.background_mode || ""
    function applyTheme() {
        People.showDesign(person.id)
        const v = People.design
        Settings.apply("tint", Tokens.palettes[v.tint] ? v.tint : "mint")
        Settings.apply("textFont", Tokens.fonts.some(p => p.id === v.textFont) ? v.textFont : Tokens.fonts[0].id)
        Settings.apply("contrast", v.contrast === true)
        Settings.apply("reduceMotion", v.reduceMotion === true)
    }
    function begin() { applyTheme(); message = ""; error = false; is_bad = 0; prepared = ""; Greetd.begin(person.id || manualName); Qt.callLater(takeFocus) }
    function send(text) {
        if (!person.id && !manualName) { manualName = text; reject(); begin(); return }
        message = ""; error = false
        if (Greetd.status === Greetd.Asking) Greetd.respond(text); else prepared = text
    }
    function input() { if (withoutPassword) launcherAction.start() }
    onSuccessChanged: if (success && main) { People.remember(person.id); Environment.remember(); launcherAction.start() }
    Component.onCompleted: { if (main) begin(); entrance.start() }
    Connections {
        target: Greetd
        enabled: o.main
        function onChanged() {
            if (Greetd.status !== Greetd.Asking || !o.prepared) return
            const h = o.prepared; o.prepared = ""
            // Typed ahead it was meant as a password, never hand it over as a PIN
            if (Greetd.pin) o.reject(); else Greetd.respond(h)
        }
        function onRejected() {
            o.is_bad++; o.prepared = ""; o.error = true
            o.message = Greetd.pin ? qsTr("Wrong PIN, try again") : o.caps ? qsTr("Wrong password, Caps Lock is on") : o.is_bad > 2 ? qsTr("Check the keyboard language") : qsTr("Wrong password, try again")
            if (!o.person.id) { o.manualName = ""; o.message = qsTr("Wrong name or password") }
            // The PIN module says more, such as how long the PIN is locked
            if (Greetd.pin && Greetd.message) o.message = ""
            o.reject()
        }
        function onNotLaunched() { leaving.stop(); contents.opacity = 1; dark.opacity = 0; o.error = true; o.message = qsTr("The desktop did not start"); Greetd.begin(o.person.id || o.manualName) }
    }
    // The check mark draws first, then the screen hands over
    Timer { id: launcherAction; interval: Tokens.reduceMotion ? 0 : 420; onTriggered: leaving.start() }
    SequentialAnimation {
        id: leaving
        ParallelAnimation {
            NumberAnimation { target: contents; property: "opacity"; to: 0; duration: Tokens.durationLarge }
            NumberAnimation { target: scene; property: "scale"; to: Tokens.reduceMotion ? 1 : 1.05; duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve }
            NumberAnimation { target: dark; property: "opacity"; to: 0.35; duration: Tokens.durationLarge }
        }
        ScriptAction { script: Greetd.launch(Environment.command(), Environment.variables()) }
    }
    ParallelAnimation {
        id: entrance
        NumberAnimation { target: contents; property: "opacity"; from: 0; to: 1; duration: Tokens.durationLarge }
        NumberAnimation { target: lift; property: "y"; from: Tokens.entranceOffset * 2; to: 0; duration: Tokens.durationLarge * 2; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve }
    }

    Rectangle { anchors.fill: parent; color: Tokens.underWallpaper }
    Item {
        id: scene
        anchors.fill: parent; clip: true
        readonly property bool ours: custom.status !== Image.Ready
        // Crop to the calm dark side of our wallpapers so text is readable
        readonly property bool cutout: !o.household
        Image { id: custom; anchors.fill: parent; source: o.background_mode; fillMode: Image.PreserveAspectCrop; sourceSize.width: Math.min(3840, Math.ceil(o.width * Screen.devicePixelRatio)); asynchronous: true; retainWhileLoading: true; z: 1; opacity: status === Image.Ready ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Tokens.durationLarge } } }
        Image {
            source: Tokens.wallpaper; fillMode: Image.PreserveAspectCrop; asynchronous: true
            readonly property real magnification: scene.cutout ? 1.78 : 1
            width: Math.max(scene.width, scene.height * 1.5) * magnification; height: Math.max(scene.height, scene.width / 1.7778) * magnification
            x: (scene.width - width) * (scene.cutout ? 0.63 : 0.5); y: (scene.height - height) * (scene.cutout ? 0.34 : 0.5)
        }
        Rectangle { anchors.fill: parent; visible: !scene.ours; z: 1; color: Tokens.shadow; opacity: Environment.look.background_mode ? Environment.look.darkening / 100 : 0.28 }
        Item {
            id: blurred
            anchors.fill: parent; clip: true; visible: o.household; z: 1
            ShaderEffectSource { id: small; anchors.fill: parent; sourceItem: backdrop; textureSize: Qt.size(480, 270); visible: false }
            MultiEffect { anchors { fill: parent; margins: -72 } source: small; autoPaddingEnabled: false; blurEnabled: true; blur: 1; blurMax: 64; blurMultiplier: 1; saturation: 0.12 }
        }
        Rectangle { anchors.fill: parent; visible: o.household; z: 1; color: Tokens.shadow; opacity: Environment.look.background_mode ? Math.max(0.3, Environment.look.darkening / 100) : 0.46 }
    }
    // Blur source: the same wallpaper, small
    Item {
        id: backdrop
        width: o.width; height: o.height; visible: false
        Image { anchors.fill: parent; source: scene.ours ? Tokens.wallpaper : o.background_mode; fillMode: Image.PreserveAspectCrop; sourceSize.width: 480; asynchronous: true; scale: scene.cutout && scene.ours ? 1.78 : 1; transformOrigin: Item.Center }
    }
    Loader { id: capsStatus; source: "qrc:/Design/components/CapsLock.qml" }
    Item {
        id: contents
        anchors.fill: parent; visible: o.main
        transform: Translate { id: lift }
        MouseArea { anchors.fill: parent; onClicked: { corners.expanded = ""; o.takeFocus() } }
        Loader {
            id: arrangement
            anchors { fill: parent; margins: o.margin; bottomMargin: 0 }
            active: o.main; focus: true
            sourceComponent: o.household ? household : centered
            Component { id: centered; Centered { o: arrangement.parent.parent } }
            Component { id: household; Household { o: arrangement.parent.parent } }
        }
        Corners { id: corners; anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: o.margin } greeter: o; tallness: o.driver }
    }
    Rectangle { id: dark; anchors.fill: parent; color: Tokens.shadow; opacity: 0 }
}
