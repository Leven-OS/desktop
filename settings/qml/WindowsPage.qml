// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core
import SettingsApp.Core

SettingsPage {
    id: page
    canRestoreLook: true
    parts: ({ more: qsTr("More options") })
    whereToSearch: ({
        [qsTr("Window focus")]: "more", [qsTr("Raise window on hover")]: "more",
        [qsTr("Double-click on title bar")]: "more", [qsTr("Middle-click on title bar")]: "more",
        [qsTr("Move window with Super + drag")]: "more", [qsTr("Alt + Tab shows")]: "more",
    })

    Column {
        visible: page.cast === ""; width: parent.width
        Group {
            first: true; label: qsTr("Spacing")
            vacant: true
            Row {
                spacing: Tokens.space4
                Choice { width: (page.contentBreadth - 2 * Tokens.space4) / 3; text: qsTr("With gaps"); chosen: Settings.spaces; onTapped: Settings.apply("spaces", true); Preview { anchors.fill: parent; spaces: true; wholeWindow: true } }
                Choice { width: (page.contentBreadth - 2 * Tokens.space4) / 3; text: qsTr("Without gaps"); chosen: !Settings.spaces; onTapped: Settings.apply("spaces", false); Preview { anchors.fill: parent; spaces: false; wholeWindow: true } }
            }
        }
        Group {
            label: qsTr("Shape and motion")
            SliderRow {
                width: page.contentBreadth
                label: qsTr("Rounded corners")
                description: qsTr("Applies to windows, the panel and menu.")
                valueText: Settings.corners === 0 ? qsTr("Square") : qsTr("%1 px").arg(Settings.corners)
                sliderBar { least: 0; most: 16; defaults: 8; value: Settings.corners }
                onChange: h => Settings.apply("corners", h)
            }
            SwitcherRow {
                width: page.contentBreadth
                label: qsTr("Reduce motion"); description: qsTr("Shorter animations, nothing slides.")
                is_on: Settings.reduceMotion; onChange: yes => Settings.apply("reduceMotion", yes)
            }
        }
        Group {
            label: qsTr("Arranging windows")
            SwitcherRow {
                width: page.contentBreadth
                label: qsTr("Snap to edges"); description: qsTr("Drag a window to an edge or corner to fill that part of the screen.")
                is_on: Settings.snapping; onChange: yes => Settings.apply("snapping", yes)
            }
            SwitcherRow {
                width: page.contentBreadth
                label: qsTr("Offer other windows"); description: qsTr("After snapping a window, pick another one for the free space.")
                is_on: Settings.snapAssist; onChange: yes => Settings.apply("snapAssist", yes)
            }
            SwitcherRow {
                width: page.contentBreadth
                label: qsTr("Layouts while dragging"); description: qsTr("A strip with layouts appears at the top of the screen.")
                is_on: Settings.tilingBar; onChange: yes => Settings.apply("tilingBar", yes)
            }
        }

        Group {
            CardRow {
                label: qsTr("More options"); description: qsTr("Focus, title bar clicks and Alt + Tab"); further: true
                value: WindowBehavior.changedCount ? qsTr("Changed: %1").arg(WindowBehavior.changedCount) : qsTr("Default")
                onTapped: page.cast = "more"
            }
        }
    }
    Column {
        visible: page.cast === "more"; width: parent.width
        Notice { text: WindowBehavior.error; onClosed: WindowBehavior.closeError() }
        Group {
            first: true; label: qsTr("Focus and clicks")
            SelectionRow {
                width: page.contentBreadth
                label: qsTr("Window focus"); description: qsTr("How a window becomes active.")
                picked: WindowBehavior.options.focusPolicy ?? "ClickToFocus"
                entries: [{ id: "ClickToFocus", label: qsTr("Click to focus") }, { id: "FocusFollowsMouse", label: qsTr("Focus follows mouse") }]
                onChosenCount: id => WindowBehavior.apply("focusPolicy", id)
            }
            SwitcherRow {
                width: page.contentBreadth
                enabled: (WindowBehavior.options.focusPolicy ?? "ClickToFocus") !== "ClickToFocus"
                opacity: enabled ? 1 : 0.45
                label: qsTr("Raise window on hover"); description: qsTr("Brings the window under the pointer to the front after a moment.")
                is_on: !!WindowBehavior.options.autoRaise
                onChange: yes => WindowBehavior.apply("autoRaise", yes)
            }
            SelectionRow {
                width: page.contentBreadth
                label: qsTr("Double-click on title bar")
                picked: WindowBehavior.options.doubleClick ?? "Maximize"
                entries: [{ id: "Maximize", label: qsTr("Maximize") }, { id: "Minimize", label: qsTr("Minimize") }, { id: "Nothing", label: qsTr("Do nothing") }]
                onChosenCount: id => WindowBehavior.apply("doubleClick", id)
            }
            SelectionRow {
                width: page.contentBreadth
                label: qsTr("Middle-click on title bar")
                picked: WindowBehavior.options.middleClick ?? "Lower"
                entries: [{ id: "Lower", label: qsTr("Send to back") }, { id: "Minimize", label: qsTr("Minimize") }, { id: "Maximize", label: qsTr("Maximize") }, { id: "Close", label: qsTr("Close") }, { id: "Nothing", label: qsTr("Do nothing") }]
                onChosenCount: id => WindowBehavior.apply("middleClick", id)
            }
            SwitcherRow {
                width: page.contentBreadth
                label: qsTr("Move window with Super + drag"); description: qsTr("Hold Super and drag anywhere inside a window to move it.")
                is_on: WindowBehavior.options.superDrag !== false
                onChange: yes => WindowBehavior.apply("superDrag", yes)
            }
        }
        Group {
            label: qsTr("Switching windows")
            SelectionRow {
                width: page.contentBreadth
                label: qsTr("Alt + Tab shows"); description: qsTr("Which windows appear when you switch with Alt + Tab.")
                picked: WindowBehavior.options.altTabScope ?? "all"
                entries: [{ id: "all", label: qsTr("All windows") }, { id: "desktop", label: qsTr("Only current desktop") }, { id: "screen", label: qsTr("Only current display") }]
                onChosenCount: id => WindowBehavior.apply("altTabScope", id)
            }
        }
        Item {
            visible: WindowBehavior.changedCount > 0; width: parent.width; height: restoreWinButton.height + Tokens.space3
            TextButton { id: restoreWinButton; anchors.bottom: parent.bottom; character: "back"; text: qsTr("Restore defaults"); onTapped: WindowBehavior.restore() }
        }
        KdeLinks {
            links: [
                { id: "kcm_kwinoptions", label: qsTr("Window behavior"), description: qsTr("Focus, placement and titlebar actions.") },
                { id: "kcm_kwinrules", label: qsTr("Window rules"), description: qsTr("Special size or position rules for individual apps.") },
                { id: "kcm_kwin_virtualdesktops", label: qsTr("Virtual desktops"), description: qsTr("Names and arrangement of virtual desktops.") },
                { id: "kcm_kwinxwayland", label: qsTr("Legacy X11 apps"), description: qsTr("Scaling and keyboard access for older X11 apps.") },
            ]
        }
    }
}
