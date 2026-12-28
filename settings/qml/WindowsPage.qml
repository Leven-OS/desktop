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
                label: qsTr("Layouts while dragging"); description: qsTr("A strip with layouts appears at the top of the screen.")
                is_on: Settings.tilingBar; onChange: yes => Settings.apply("tilingBar", yes)
            }
        }
        Group {
            visible: kdeMore.shown.length > 0
            CardRow {
                label: qsTr("More options"); description: qsTr("Window behavior, rules and virtual desktops"); further: true
                value: qsTr("Default")
                onTapped: page.cast = "more"
            }
        }
    }
    Column {
        visible: page.cast === "more"; width: parent.width
        KdeLinks {
            id: kdeMore
            first: true
            links: [
                { id: "kcm_kwinoptions", label: qsTr("Window behavior"), description: qsTr("Focus, placement and titlebar actions.") },
                { id: "kcm_kwinrules", label: qsTr("Window rules"), description: qsTr("Special size or position rules for individual apps.") },
                { id: "kcm_kwin_virtualdesktops", label: qsTr("Virtual desktops"), description: qsTr("Names and arrangement of virtual desktops.") },
                { id: "kcm_kwinxwayland", label: qsTr("Legacy X11 apps"), description: qsTr("Scaling and keyboard access for older X11 apps.") },
            ]
        }
    }
}
