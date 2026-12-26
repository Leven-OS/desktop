// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Effects
import Design

// Translucent panel over a shared blurred wallpaper, each takes its own crop
Item {
    id: glass
    property Item background_mode
    property color tint: Tokens.panel
    property bool shadow: false
    function align() { if (background_mode) { const b = mapToItem(background_mode, 0, 0); cutout.sourceRect = Qt.rect(b.x, b.y, width, height) } }
    onXChanged: Qt.callLater(align)
    onYChanged: Qt.callLater(align)
    onWidthChanged: Qt.callLater(align)
    onHeightChanged: Qt.callLater(align)
    onBackground_modeChanged: Qt.callLater(align)
    Component.onCompleted: Qt.callLater(align)
    Connections { target: glass.parent; function onXChanged() { Qt.callLater(glass.align) } function onYChanged() { Qt.callLater(glass.align) } }
    Connections { target: glass.background_mode; function onWidthChanged() { Qt.callLater(glass.align) } function onHeightChanged() { Qt.callLater(glass.align) } }
    // Fully covered by the image, so the shadow does not show through
    RectangularShadow { visible: glass.shadow; anchors.fill: parent; radius: Tokens.radiusL; offset.y: 24; blur: 60; spread: -14; color: Qt.alpha(Tokens.shadow, 0.7) }
    Cutout { anchors.fill: parent; ShaderEffectSource { id: cutout; anchors.fill: parent; sourceItem: glass.background_mode } }
    Rectangle { anchors.fill: parent; radius: Tokens.radiusL; color: glass.tint; border { width: Tokens.frame; color: Tokens.margin } }
}
