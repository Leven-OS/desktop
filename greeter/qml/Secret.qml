// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Greeter.Core

Item {
    id: h
    property var o
    height: o.driver
    SignInField {
        id: pole
        visible: !h.o.withoutPassword
        anchors.fill: parent; textFont: h.o.textFont
        hint: h.o.hint; message: h.o.messageText; error: h.o.error; verifying: h.o.verifying || h.o.prepared !== ""; success: h.o.success; caps: h.o.caps
        secret: (h.o.person.id !== "" || h.o.manualName !== "") && Greetd.isSecret
        onConfirmed: t => h.o.send(t)
        otherWay: Greetd.status === Greetd.Asking && Greetd.pin ? qsTr("Use password") : ""
        onOtherWayChosen: h.o.send("")
        onWriter: { h.o.message = ""; h.o.error = false }
        onCancelled: text = ""
        Component.onCompleted: takeFocus()
    }
    Connections { target: h.o; function onReject() { pole.reject() } function onTakeFocus() { if (h.o.withoutPassword) button.forceActiveFocus(); else pole.takeFocus() } function onChosenOneChanged() { pole.text = "" } }
    PushButton { id: button; visible: h.o.withoutPassword; anchors.fill: parent; main: true; onVisibleChanged: if (visible) forceActiveFocus(); hintLabel: qsTr("Sign in"); onTapped: h.o.input(); TextLabel { anchors.centerIn: parent; styleName: "emphasis"; font.pixelSize: h.o.textFont; color: Tokens.fillText; text: button.hintLabel } }
}
