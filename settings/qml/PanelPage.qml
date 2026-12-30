// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import Design.Core

SettingsPage {
    id: page
    canRestoreLook: true
    Group {
        first: true; label: qsTr("Panel shape")
        vacant: true
        Row {
            spacing: Tokens.space4
            Choice { width: (page.contentBreadth - 2 * Tokens.space4) / 3; text: qsTr("Full width"); chosen: !Settings.panelDock; onTapped: Settings.apply("panelDock", false); Preview { anchors.fill: parent; dock: false } }
            Choice { width: (page.contentBreadth - 2 * Tokens.space4) / 3; text: qsTr("Dock"); chosen: Settings.panelDock; onTapped: Settings.apply("panelDock", true); Preview { anchors.fill: parent; dock: true } }
        }
    }
    Group {
        SliderRow {
            width: page.contentBreadth
            label: qsTr("Size"); description: qsTr("Icons grow with the panel.")
            valueText: qsTr("%1 px").arg(Settings.panelSize)
            sliderBar { least: 40; most: 64; step: 4; defaults: 52; value: Settings.panelSize }
            onChange: h => Settings.apply("panelSize", h)
        }
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Hide automatically"); description: qsTr("Move the pointer to the bottom edge to show the panel.")
            is_on: Settings.panelAutohide; onChange: yes => Settings.apply("panelAutohide", yes)
        }
    }
    Group {
        label: qsTr("Clock")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Show date"); description: qsTr("Day and date under the time.")
            is_on: Settings.clockDate; onChange: yes => Settings.apply("clockDate", yes)
        }
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Show seconds"); description: qsTr("Uses slightly more battery.")
            is_on: Settings.clockSeconds; onChange: yes => Settings.apply("clockSeconds", yes)
        }
    }
    Group {
        label: qsTr("Shelf")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Keep the Shelf open"); description: qsTr("It stays open when you switch to another window.")
            is_on: Settings.shelfStays; onChange: yes => Settings.apply("shelfStays", yes)
        }
    }
    Group {
        label: qsTr("Menu")
        SwitcherRow {
            width: page.contentBreadth
            label: qsTr("Most used apps"); description: qsTr("Shows five apps you open most, above the alphabetical list.")
            is_on: Settings.menuFrequent; onChange: yes => Settings.apply("menuFrequent", yes)
        }
    }
}
