// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import "qrc:/Design/components/searching.js" as Searching

// Search index of Settings; names use each page's translation context
QtObject {
    id: textLookup
    readonly property var partitions: [
        { id: "overview", label: qsTranslate("Main", "Overview"), character: "home", pages: [["overview", qsTranslate("Main", "Overview")]] },
        { id: "internet", label: qsTranslate("Main", "Internet"), character: "wifi", pages: [["internet", qsTranslate("Main", "Internet")]] },
        { id: "devices", label: qsTranslate("Main", "Devices"), character: "bluetooth", pages: [["bluetooth", qsTranslate("Main", "Bluetooth")], ["phone", qsTranslate("Main", "Phone")], ["mouse", qsTranslate("Main", "Mouse and touchpad")], ["power", qsTranslate("Main", "Power")], ["printers", qsTranslate("Main", "Printers")]] },
        { id: "screen", label: qsTranslate("Main", "Display and sound"), character: "screen", pages: [["screen", qsTranslate("Main", "Display")], ["sound", qsTranslate("Main", "Sound")]] },
        { id: "design", label: qsTranslate("Main", "Look"), character: "design", subordinate: true, pages: [["design", qsTranslate("Main", "Look")], ["windows", qsTranslate("Main", "Windows and gaps")], ["panel", qsTranslate("Main", "Panel and menu")]] },
        { id: "app", label: qsTranslate("Main", "Apps"), character: "grid", pages: [["app", qsTranslate("Main", "Apps")], ["notification", qsTranslate("Main", "Notifications")]] },
        { id: "account", label: qsTranslate("Main", "People and accounts"), character: "person", pages: [["account", qsTranslate("Main", "People and accounts")]] },
        { id: "time", label: qsTranslate("Main", "Time and language"), character: "clock", pages: [["time", qsTranslate("Main", "Time")], ["language", qsTranslate("Main", "Language and keyboard")]] },
        { id: "accessibility", label: qsTranslate("Main", "Accessibility"), character: "accessibility", pages: [["accessibility", qsTranslate("Main", "Accessibility")]] },
        { id: "ports", label: qsTranslate("Main", "Protection"), character: "shield", pages: [["ports", qsTranslate("Main", "Protection")], ["privacy", qsTranslate("Main", "Privacy")], ["backup", qsTranslate("Main", "Backups")]] },
        { id: "computer", label: qsTranslate("Main", "About this computer"), character: "info", pages: [["computer", qsTranslate("Main", "About this computer")], ["updates", qsTranslate("Main", "Updates")]] }]
    readonly property var pages: partitions.reduce((v, o) => v.concat(o.pages.map(p => ({ page: p[0], label: p[1] }))), [])
    function pageLabel(id) { return pages.find(s => s.page === id).label }
    // For menu search, printed by leven-settings --textLookup
    function listing() { return JSON.stringify(pages.concat(options).map(v => ({ page: v.page, label: v.label, words: v.words || "", kde: pageLabel(v.page) }))) }
    // Words people search for even though they are not on the page
    readonly property var options: [
        { page: "design", label: qsTranslate("ThemeOptions", "Dark"), words: qsTr("dark light night mode") },
        { page: "design", label: qsTranslate("ThemeOptions", "By time of day"), words: "" },
        { page: "design", label: qsTranslate("ColorSelection", "Color"), words: qsTr("accent colour") },
        { page: "design", label: qsTranslate("DesignPage", "Transparency"), words: "" },
        { page: "design", label: qsTranslate("DesignPage", "Blur"), words: "" },
        { page: "design", label: qsTranslate("DesignPage", "Wallpaper"), words: qsTr("background desktop picture") },
        { page: "design", label: qsTranslate("DesignPage", "Sign-in screen"), words: qsTr("login screen lock greeter password startup") },
        { page: "windows", label: qsTranslate("WindowsPage", "Spacing"), words: qsTr("gaps") },
        { page: "windows", label: qsTranslate("WindowsPage", "Rounded corners"), words: "" },
        { page: "windows", label: qsTranslate("WindowsPage", "Reduce motion"), words: qsTr("animations") },
        { page: "windows", label: qsTranslate("WindowsPage", "Snap to edges"), words: "" },
        { page: "windows", label: qsTranslate("WindowsPage", "Layouts while dragging"), words: "" },
        { page: "panel", label: qsTranslate("PanelPage", "Panel shape"), words: qsTr("dock taskbar") },
        { page: "panel", label: qsTranslate("PanelPage", "Hide automatically"), words: "" },
        { page: "panel", label: qsTranslate("PanelPage", "Show seconds"), words: qsTr("clock") },
        { page: "panel", label: qsTranslate("PanelPage", "Most used apps"), words: "" },
        { page: "screen", label: qsTranslate("ScreenPage", "Size of text and controls"), words: qsTr("scale zoom resolution monitor font") },
        { page: "notification", label: qsTranslate("NotificationPage", "Only a thin strip"), words: qsTr("island notch quiet progress popup") },
        { page: "screen", label: qsTranslate("ScreenPage", "Resolution"), words: qsTr("sharp blurry monitor picture") },
        { page: "screen", label: qsTranslate("ScreenPage", "Refresh rate"), words: qsTr("hz hertz smooth monitor") },
        { page: "screen", label: qsTranslate("ScreenPage", "Main display"), words: qsTr("second monitor two displays") },
        { page: "screen", label: qsTranslate("ScreenPage", "Night light"), words: qsTr("blue light evening") },
        { page: "sound", label: qsTranslate("SoundPage", "Volume"), words: qsTr("loudness") },
        { page: "sound", label: qsTranslate("SoundPage", "Sound output"), words: qsTr("headphones speakers") },
        { page: "internet", label: qsTranslate("Wifi", "Wi-Fi"), words: qsTr("wireless network connect") },
        { page: "internet", label: qsTranslate("InternetPage", "Hidden network"), words: "ssid" },
        { page: "internet", label: qsTranslate("InternetPage", "Other connections"), words: qsTr("ethernet lan ip address dns metered") },
        { page: "internet", label: qsTranslate("InternetPage", "Add a VPN"), words: "wireguard openvpn" },
        { page: "internet", label: qsTranslate("ProxySettings", "Proxy server"), words: "" },
        { page: "ports", label: qsTranslate("PortsPage", "Who can get in"), words: qsTr("firewall sharing samba ssh remote desktop") },
        { page: "ports", label: qsTranslate("PortsPage", "Open a port"), words: qsTr("tcp udp server game minecraft forwarding") },
        { page: "backup", label: qsTranslate("BackupPage", "What is backed up"), words: qsTr("backup external drive copy") },
        { page: "backup", label: qsTranslate("BackupPage", "Take over files from Windows"), words: qsTr("windows import transfer migrate") },
        { page: "backup", label: qsTranslate("BackupPage", "Get files back"), words: qsTr("restore recover lost deleted") },
        { page: "privacy", label: qsTranslate("PrivacyPage", "Microphone"), words: qsTr("mute listening spying") },
        { page: "privacy", label: qsTranslate("PrivacyPage", "Camera"), words: qsTr("webcam spying permission") },
        { page: "privacy", label: qsTranslate("PrivacyPage", "List of opened files"), words: qsTr("recent history clear") },
        { page: "privacy", label: qsTranslate("PrivacyPage", "Search inside documents"), words: qsTr("index content find files") },
        { page: "updates", label: qsTranslate("UpdatesPage", "Update on their own"), words: qsTr("update upgrade automatic new version") },
        { page: "updates", label: qsTranslate("UpdatesPage", "Update the system on its own"), words: qsTr("update upgrade automatic new version") },
        { page: "updates", label: qsTranslate("UpdatesPage", "Recently updated"), words: qsTr("roll back previous version broken") },
        { page: "bluetooth", label: qsTranslate("BluetoothPage", "Add a device"), words: qsTr("headphones mouse phone pair") },
        { page: "phone", label: qsTranslate("PhonePage", "Add a phone"), words: qsTr("android photos transfer share connect zima") },
        { page: "mouse", label: qsTranslate("MousePage", "Pointer speed"), words: qsTr("cursor fast slow") },
        { page: "mouse", label: qsTranslate("MousePage", "Left-handed mouse"), words: qsTr("swap buttons") },
        { page: "mouse", label: qsTranslate("MousePage", "Reverse wheel direction"), words: qsTr("scrolling") },
        { page: "mouse", label: qsTranslate("MousePage", "Tap to click"), words: "" },
        { page: "mouse", label: qsTranslate("MousePage", "Scrolling speed"), words: qsTr("wheel scroll faster slower") },
        { page: "power", label: qsTranslate("PowerPage", "Turn off the display"), words: qsTr("screen black") },
        { page: "power", label: qsTranslate("PowerPage", "Put the computer to sleep"), words: qsTr("suspend standby") },
        { page: "power", label: qsTranslate("PowerPage", "Power button"), words: qsTr("shutdown lid notebook") },
        { page: "power", label: qsTranslate("PowerPage", "Lock the screen when not in use"), words: qsTr("password automatic lock timeout") },
        { page: "power", label: qsTranslate("PowerPage", "Performance"), words: qsTr("battery saving fast quiet fan") },
        { page: "printers", label: qsTranslate("PrintersPage", "Print on"), words: qsTr("default printer paper") },
        { page: "printers", label: qsTranslate("PrintersPage", "Print a test page"), words: "" },
        { page: "notification", label: qsTranslate("NotificationPage", "Do not disturb"), words: qsTr("quiet silence popups") },
        { page: "notification", label: qsTranslate("NotificationPage", "Who may send notifications"), words: qsTr("block messages") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Magnifier"), words: qsTr("zoom enlarge lens") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Color filter"), words: qsTr("color blind") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Pointer size"), words: qsTr("cursor big") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Shake to find the pointer"), words: qsTr("lost cursor") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Move the pointer with the keyboard"), words: "" },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Press shortcuts one key at a time"), words: qsTr("sticky keys") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Ignore short presses"), words: qsTr("slow keys shaking hands") },
        { page: "accessibility", label: qsTranslate("AccessibilityPage", "Ignore repeated presses"), words: "" },
        { page: "account", label: qsTranslate("AccountPage", "Password"), words: "" },
        { page: "account", label: qsTranslate("AccountPage", "Name"), words: qsTr("user picture avatar profile") },
        { page: "account", label: qsTranslate("AccountPage", "Sign in without a password"), words: qsTr("automatic login") },
        { page: "account", label: qsTranslate("AccountPage", "Add a person"), words: qsTr("user family child administrator") },
        { page: "language", label: qsTranslate("LanguagePage", "Language of the system"), words: qsTr("translation") },
        { page: "language", label: qsTranslate("LanguagePage", "Dates, numbers and currency"), words: qsTr("format region") },
        { page: "language", label: qsTranslate("LanguagePage", "Add a layout"), words: "qwerty qwertz" },
        { page: "language", label: qsTranslate("LanguagePage", "Shortcut for switching"), words: "" },
        { page: "time", label: qsTranslate("TimePage", "Time zone"), words: "" },
        { page: "time", label: qsTranslate("TimePage", "Set the time automatically"), words: qsTr("clock ntp") },
        { page: "app", label: qsTranslate("AppPage", "What opens what"), words: qsTr("browser mail music video pictures pdf") },
        { page: "app", label: qsTranslate("AppPage", "What apps may do"), words: qsTr("permissions access internet files folders camera microphone block") },
        { page: "app", label: qsTranslate("AppPage", "Programs from Windows"), words: qsTr("word excel office photoshop install replacement") },
        { page: "app", label: qsTranslate("AppPage", "Start an app automatically"), words: qsTr("autostart startup") },
        { page: "computer", label: qsTranslate("ComputerPage", "Hardware"), words: qsTr("processor memory ram graphics") },
        { page: "computer", label: qsTranslate("DiskSpace", "Can be cleaned up"), words: qsTr("clean cache trash space delete") },
        { page: "computer", label: qsTranslate("ComputerPage", "Report for a helper"), words: qsTr("help error problem log crash") },
        { page: "computer", label: qsTranslate("ComputerPage", "Disk space"), words: qsTr("free full") },
        { page: "computer", label: qsTranslate("ComputerPage", "Versions"), words: "linux kernel qt" }]

    function find(query) {
        const everything = pages.concat(options), order = v => Searching.matches(v.label, query) ? 0 : 1
        return everything.filter(v => Searching.matches(v.label + " " + (v.words || "") + " " + pageLabel(v.page), query)).sort((a, b) => order(a) - order(b))
    }
}
