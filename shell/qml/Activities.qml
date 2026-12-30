// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQml
import Design
import Design.Core
import Shell.Core

// Island items sorted by priority: alarm, notification, finished job, job, timer
QtObject {
    id: everything
    property var management: null
    property var list: []
    readonly property int count: list.length
    function build() {
        const v = []
        for (const z of [notification, work, app])
            for (let i = 0; i < z.count; i++) { const c = z.objectAt(i); if (c && c.isValid) v.push(c) }
        if (alarm.isValid) v.push(alarm)
        if (countdown.isValid) v.push(countdown)
        v.sort((a, b) => b.fontWeight - a.fontWeight || a.od - b.od)
        const latest = {}, following = []
        for (const c of v) if (c.group) { const p = latest[c.group]; if (p) p.push(c); else latest[c.group] = [c] }
        for (const c of v) { const p = c.group ? latest[c.group] : [c]; if (p[p.length - 1] === c) { if (c.group) c.older = p.slice(0, -1); following.push(c) } }
        list = following
    }
    function size(n) { return Qt.locale().formattedDataSize(n, n < 1e9 ? 0 : 1, Locale.DataSizeSIFormat) }
    function timeLeft(s) { return s >= 5400 ? qsTr("about %n h left", "", Math.round(s / 3600)) : s >= 90 ? qsTr("about %n min left", "", Math.round(s / 60)) : qsTr("about %n s left", "", Math.max(1, Math.round(s))) }
    function percent(r) { return qsTr("%1 %").arg(Math.round(r * 100)) }
    function schedule() { Qt.callLater(build) }
    function gone(c) { list = list.filter(x => x && x !== c); schedule() }

    readonly property Activity alarm: Activity {
        readonly property var timestamps: Ringing.ringing.filter(z => z !== "")
        isValid: Ringing.ringing.length > 0; fontWeight: 100; isLarge: true
        character: "clock"; headline: timestamps.length ? qsTr("Alarm") : qsTr("Timer"); text: timestamps.length ? timestamps.join(", ") : qsTr("Time's up")
        buttonList: [{ text: qsTr("Snooze"), description: qsTr("Snooze for 10 minutes"), action: () => Ringing.stash() }, { text: qsTr("Turn off"), main: true, action: () => Ringing.turnOff() }]
        onChange: everything.build()
    }
    readonly property Activity countdown: Activity {
        property int remaining: 0
        readonly property bool is_running: !isNaN(Ringing.timerEnd)
        function recompute() { remaining = is_running ? Math.max(0, Math.ceil((Ringing.timerEnd - Date.now()) / 1000)) : 0 }
        onIs_runningChanged: { recompute(); if (is_running) od = Date.now() }
        isValid: is_running && remaining > 0
        fontWeight: remaining <= 60 ? 75 : 30
        character: "clock"; headline: remaining > 60 ? qsTr("%n min", "", Math.ceil(remaining / 60)) : qsTr("%n s", "", remaining)
        text: qsTr("Timer rings at %1").arg(Qt.formatTime(Ringing.timerEnd, "H:mm"))
        buttonList: [{ text: qsTr("Cancel"), action: () => Ringing.cancelTimer() }]
        onChange: everything.schedule()
        // Ticks once a minute, every second in the last minute
        readonly property Timer tick: Timer { running: countdown.is_running; repeat: true; interval: countdown.remaining > 61 ? Math.max(1000, ((countdown.remaining - 1) % 60 + 1) * 1000) : 1000; onTriggered: countdown.recompute() }
        readonly property Connections changes: Connections { target: Ringing; function onChanged() { countdown.recompute() } }
        Component.onCompleted: recompute()
    }
    readonly property Instantiator notification: Instantiator {
        model: everything.management ? everything.management.newer : null
        onObjectAdded: (i, c) => { c.change.connect(everything.schedule); everything.schedule() }
        onObjectRemoved: (i, c) => everything.gone(c)
        delegate: Activity {
            id: o
            required property var model
            required property int index
            readonly property var kde: everything.management.newer.index(index, 0)
            readonly property bool urgent: model.urgency === 4
            // Only calendar reminders may stay until dismissed
            readonly property bool persistent: model.timeout === 0 && model.desktopEntry === Reminders.app
            readonly property bool waiting: urgent || persistent
            readonly property string group: waiting ? "" : model.desktopEntry || model.applicationName || ""
            property var older: []
            property bool prior: false
            property bool seen: false
            readonly property bool quiet: (Settings.doNotDisturb || Picture.who.length > 0) && !urgent
            isValid: !prior && !quiet
            fontWeight: seen ? 60 : 80; isLarge: !seen; forTime: seen ? 0 : Settings.notificationTimeout * 1000
            icon: model.image || model.iconName || model.applicationIconName || "preferences-desktop-notification"
            headline: model.summary || model.applicationName || ""
            text: { const t = String(model.body || "").replace(/<br\s*\/?>/gi, " ").replace(/<[^>]*>/g, "").replace(/&lt;/g, "<").replace(/&gt;/g, ">").replace(/&quot;/g, "\"").replace(/&amp;/g, "&").replace(/\s+/g, " ").trim(); return older.length ? qsTr("%n more", "", older.length) + " · " + t : t }
            canOpen: model.hasDefaultAction === true
            buttonList: (model.actionNames || []).map((a, i) => ({ text: model.actionLabels[i] || "", action: () => { const m = everything.management.newer, k = o.kde; m.invokeAction(k, a); o.end() } }))
            function end() { const m = everything.management.newer; model.transient ? m.close(kde) : m.expire(kde) }
            function open_up() { if (canOpen) everything.management.newer.invokeDefaultAction(kde); end() }
            function ranOut() { if (waiting) { seen = true; return } const s = older.slice(); end(); for (const c of s) if (c) c.end() }
            onPriorChanged: if (prior) Qt.callLater(end)
            onQuietChanged: if (quiet) Qt.callLater(end)
            Component.onCompleted: {
                everything.management.recognize(model.desktopEntry)
                const when = model.updated && !isNaN(model.updated) ? model.updated : model.created
                od = Number(when)
                if (Date.now() - when > 10000 || od < everything.management.mutedChange) prior = true
                else if (quiet) Qt.callLater(end)
            }
        }
    }
    readonly property Instantiator work: Instantiator {
        model: everything.management ? everything.management.work : null
        onObjectAdded: (i, c) => { c.change.connect(everything.schedule); everything.schedule() }
        onObjectRemoved: (i, c) => everything.gone(c)
        delegate: Activity {
            id: p
            required property var model
            required property int index
            readonly property var kde: everything.management.work.index(index, 0)
            readonly property string app: model.desktopEntry || ""
            readonly property bool done: model.jobState === 0
            readonly property bool error: done && model.jobError > 1
            property bool lasts: false
            isValid: lasts
            fontWeight: done ? 70 : 50; isLarge: error; forTime: done ? (error ? 6000 : 4000) : 0
            character: done && !error ? "checkmark" : ""
            icon: model.iconName || model.applicationIconName || "folder"
            headline: done && !error ? qsTr("Done") : model.summary || model.applicationName || ""
            text: model.body || ""
            ratio: done ? -1 : (model.percentage || 0) / 100
            readonly property var details: model.jobDetails
            readonly property bool paused: model.jobState === 2
            what: details && !done ? details.descriptionValue1 || "" : ""
            facts: {
                if (!details || done) return []
                const d = details, lines = []
                if (d.totalBytes > 0) lines.push(qsTr("%1 of %2").arg(everything.size(d.processedBytes)).arg(everything.size(d.totalBytes)) + (d.speed > 0 && !paused ? " · " + everything.size(d.speed) + "/s" : ""))
                else if (d.totalFiles > 1) lines.push(qsTr("%1 of %2").arg(d.processedFiles).arg(qsTr("%n file(s)", "", d.totalFiles)))
                const rest = paused ? qsTr("Paused") : d.speed > 0 && d.totalBytes > d.processedBytes ? everything.timeLeft((d.totalBytes - d.processedBytes) / d.speed) : ""
                lines.push(everything.percent(ratio) + (rest ? " · " + rest : ""))
                return lines
            }
            buttonList: !done && model.killable ? [{ text: qsTr("Cancel"), action: () => everything.management.work.killJob(p.kde) }] : []
            moreButtons: {
                const more = [], url = details ? String(details.effectiveDestUrl || "") : ""
                if (url) more.push({ text: qsTr("Open folder"), action: () => Qt.openUrlExternally(url) })
                if (!done && model.suspendable) more.push(paused ? { text: qsTr("Resume"), action: () => everything.management.work.resumeJob(p.kde) } : { text: qsTr("Pause"), action: () => everything.management.work.suspendJob(p.kde) })
                return more
            }
            function ranOut() { error ? everything.management.work.expire(kde) : everything.management.work.close(kde) }
            onDoneChanged: if (done && (!lasts && !error || model.jobError === 1)) Qt.callLater(ranOut); else if (error) lasts = true
            readonly property Timer shortWait: Timer { interval: 2000; running: !p.done; onTriggered: p.lasts = true }
        }
    }
    // Apps that can only report progress fraction
    readonly property var ratios: Object.keys(Progresses.ratios)
    readonly property Instantiator app: Instantiator {
        model: everything.ratios.length
        onObjectAdded: (i, c) => { c.change.connect(everything.schedule); everything.schedule() }
        onObjectRemoved: (i, c) => everything.gone(c)
        delegate: Activity {
            id: a
            required property int index
            readonly property string who: everything.ratios[index] || ""
            property bool lasts: false
            isValid: lasts && who !== "" && !everything.jobReports(who)
            fontWeight: 45; icon: who; headline: Computer.appName(who, who); ratio: Progresses.ratios[who] ?? 0
            text: everything.percent(ratio)
            // Time left is estimated from the pace since the island noticed
            property double since: 0
            property real first: 0
            what: qsTr("In progress")
            moreButtons: [{ text: qsTr("Open"), action: () => Computer.launch(who) }]
            facts: {
                const passed = (Date.now() - since) / 1000, gained = ratio - first
                return [everything.percent(ratio) + (since && passed > 5 && gained > 0.02 ? " · " + everything.timeLeft((1 - ratio) * passed / gained) : "")]
            }
            onWhoChanged: since = 0
            onRatioChanged: if (!since) { since = Date.now(); first = ratio }
            readonly property Timer shortWait: Timer { interval: 2000; running: true; onTriggered: a.lasts = true }
        }
    }
    function jobReports(who) {
        for (let i = 0; i < work.count; i++) { const c = work.objectAt(i); if (c && c.app === who) return true }
        return false
    }
}
