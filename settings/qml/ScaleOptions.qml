// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import SettingsApp.Core

// Text and control size of one screen, the preview letter grows like the real one
Row {
    id: options
    // One item of Obrazovky.seznam
    required property var details
    property int queued: 6
    property int previewHeight: 64
    spacing: Tokens.space2
    Repeater {
        model: options.details.options
        delegate: Choice {
            id: option
            required property var modelData
            width: (options.width - (options.queued - 1) * options.spacing) / options.queued; previewHeight: options.previewHeight
            text: qsTr("%1 %").arg(modelData)
            chosen: options.details.scaleFactor === modelData
            onTapped: Screens.setScaleFactor(options.details.id, modelData)
            Rectangle { anchors.fill: parent; color: Tokens.lowered }
            TextLabel { anchors.centerIn: parent; text: qsTr("Aa"); font.pixelSize: Math.round(Tokens.fontText * option.modelData / 100) }
        }
    }
}
