// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import org.kde.kwin as KWin
import org.kde.kirigami as Kirigami

// Alt+Tab switcher inside KWin; colors from decoration/color-switcher.h, KDE colors as fallback
KWin.TabBoxSwitcher {
    id: switcher
    readonly property var nas: { try { return Qt.createQmlObject("import QtQml; import Environment.WindowFrame; QtObject { readonly property var b: ColorSwitcher }", switcher).b } catch (e) { return null } }
    readonly property color text: nas ? nas.text : Kirigami.Theme.textColor
    readonly property int corner: nas ? nas.corner : 8
    Instantiator {
        active: switcher.visible
        delegate: Window {
            id: window
            readonly property rect area: switcher.screenGeometry
            readonly property int previewHeight: 210
            Kirigami.Theme.inherit: false
            Kirigami.Theme.colorSet: Kirigami.Theme.Window
            flags: Qt.Popup | Qt.FramelessWindowHint | Qt.X11BypassWindowManagerHint
            color: "transparent"
            visible: true
            width: card.width; height: card.height
            x: area.x + Math.round((area.width - width) / 2); y: area.y + Math.round((area.height - height) / 2)
            Rectangle {
                id: card
                width: Math.min(tok.implicitWidth, tok.width) + 32; height: Math.min(tok.height + 32, window.area.height * 0.8)
                radius: switcher.corner; clip: true; focus: true
                color: switcher.nas ? switcher.nas.area : Kirigami.Theme.backgroundColor
                function offset(o) { if (windows.count) switcher.currentIndex = (switcher.currentIndex + o + windows.count) % windows.count }
                Keys.onLeftPressed: offset(-1)
                Keys.onRightPressed: offset(1)
                Flow {
                    id: tok
                    readonly property int most: Math.round(window.area.width * 0.8)
                    readonly property int queued: { let s = 0; for (let i = 0; i < windows.count; ++i) { const p = windows.itemAt(i); if (p) s += p.width + spacing } return s - spacing }
                    x: 16; y: 16; spacing: 8
                    width: Math.max(200, Math.min(most, queued))
                    Repeater {
                        id: windows
                        model: switcher.model
                        delegate: Rectangle {
                            id: entry
                            required property int index
                            required property string caption
                            required property var windowId
                            required property var icon
                            required property bool minimized
                            readonly property bool chosenItem: index === switcher.currentIndex
                            readonly property real ratio: preview.client && preview.client.height > 0 ? preview.client.width / preview.client.height : 1.6
                            width: Math.round(Math.max(200, Math.min(400, window.previewHeight * ratio))) + 16
                            height: window.previewHeight + 44; radius: switcher.corner
                            color: chosenItem ? (switcher.nas ? switcher.nas.chosenCount : Kirigami.Theme.highlightColor) : mouse.containsMouse ? (switcher.nas ? switcher.nas.hover : Qt.alpha(switcher.text, 0.08)) : "transparent"
                            Accessible.role: Accessible.ListItem
                            Accessible.name: caption
                            Kirigami.Icon { id: icon; x: 8; y: 8; width: 22; height: 22; source: entry.icon; fallback: "application-x-executable" }
                            Text {
                                anchors { left: icon.right; leftMargin: 8; right: parent.right; rightMargin: 8; verticalCenter: icon.verticalCenter }
                                text: entry.caption; elide: Text.ElideRight; textFormat: Text.PlainText
                                color: entry.chosenItem && !switcher.nas ? Kirigami.Theme.highlightedTextColor : switcher.text
                                font { family: switcher.nas ? switcher.nas.textFont : ""; pixelSize: 14; weight: entry.chosenItem ? 650 : 500 }
                            }
                            KWin.WindowThumbnail { id: preview; x: 8; y: 36; width: parent.width - 16; height: window.previewHeight; wId: entry.windowId; opacity: entry.minimized ? 0.6 : 1 }
                            MouseArea { id: mouse; anchors.fill: parent; hoverEnabled: true; onClicked: switcher.model.activate(entry.index) }
                        }
                    }
                }
            }
        }
    }
}
