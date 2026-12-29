// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Shell.Core

// Question about a file or message from a device that is not ours
Window {
    id: window
    property var offer: ({})
    property bool offerStop: false
    signal answered(bool yes)
    // Someone who is clicking or typing must not answer by accident
    property bool ready: false
    property bool done: false
    readonly property var files: offer.files ?? []
    function size(n) { return Qt.locale().formattedDataSize(n, n < 1e6 ? 0 : 1, Locale.DataSizeSIFormat) }
    function respond(yes) {
        if (!ready || done) return
        done = true
        Sharing.answer(offer.id, yes)
        answered(yes)
    }
    readonly property string offerId: offer.id ?? ""
    onOfferIdChanged: { ready = false; done = false; delay.restart() }
    color: "transparent"
    title: sheetColor.headline
    // The keyboard stays where it was until the person moves here
    Component.onCompleted: { Frame.enqueue(window, Frame.OverlayLayer); Frame.keyboard(window, false); Frame.onActivation(window); visible = true; delay.restart() }
    Timer { id: delay; interval: 500; onTriggered: window.ready = true }

    Item {
        anchors.fill: parent
        HoverHandler { onHoveredChanged: if (hovered) Frame.keyboard(window, true) }
        QuestionSheet {
            id: sheetColor
            anchors.fill: parent
            opacity: 0
            NumberAnimation on opacity { to: 1; duration: Tokens.durationMedium }
            headline: window.offer.is_text ? qsTr("%1 wants to send you a message").arg(window.offer.name) : qsTr("%1 wants to send you %n file(s)", "", window.files.length).arg(window.offer.name)
            text: window.offer.is_text ? qsTr("It is not one of your devices. You will see the message after you accept it.")
                : qsTr("It is not one of your devices. Accept only what you are expecting. %1 will be saved to Downloads.").arg(window.size(window.offer.size ?? 0))
            Item { width: 1; height: 1; focus: true; Keys.onEscapePressed: window.respond(false) }
            Repeater {
                model: window.offer.is_text ? 0 : Math.min(4, window.files.length)
                delegate: TextLabel {
                    required property int index
                    x: Tokens.space5; width: parent ? parent.width - 2 * x : 0; elide: Text.ElideMiddle
                    text: window.files[index]?.name ?? ""
                }
            }
            TextLabel { visible: !window.offer.is_text && window.files.length > 4; x: Tokens.space5; color: Tokens.text2; text: qsTr("and %n more", "", window.files.length - 4) }
            buttonList: [
                TextButton { visible: window.offerStop; text: qsTr("Turn off sharing"); onTapped: { window.respond(false); Sharing.setMode("mine") } },
                TextButton { text: qsTr("Reject"); onTapped: window.respond(false) },
                TextButton { main: true; text: qsTr("Accept"); onTapped: window.respond(true) }
            ]
        }
    }
}
