// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// KWin script run once per shell task, then removed
const todo = %TODO%;

function find(id) { return workspace.stackingOrder.find(w => String(w.internalId) === id); }

function reveal() {
    const w = workspace.activeWindow;
    if (!w || !w.normalWindow || !w.resizeable) return;
    const g = w.frameGeometry, o = w.output.geometry;
    callDBus("%SHELL%", "/Shell", "%SHELL%", "showTiling", JSON.stringify({
        id: String(w.internalId), x: g.x - o.x, y: g.y - o.y, breadth: g.width, tallness: g.height,
        screen: w.output.name, fixed: !!w.tile || w.maximizeMode > 0
    }));
}

// Puts a window picked in the snap offer into the free part
function fill(w, zone, space) {
    const o = workspace.screens.find(s => s.name === zone.screen) || w.output;
    w.minimized = false;
    if (w.maximizeMode) w.setMaximize(false, false);
    w.tile = null;
    if (w.output !== o) workspace.sendClientToScreen(w, o);
    workspace.activeWindow = w;
    if (zone.mode) { workspace["slotWindowQuickTile" + zone.mode](); return; }
    const leaves = [], walk = t => t.tiles.length ? t.tiles.forEach(walk) : leaves.push(t);
    walk(workspace.rootTile(o, workspace.currentDesktop));
    const cx = o.geometry.x + zone.x + zone.width / 2, cy = o.geometry.y + zone.y + zone.height / 2;
    const d = leaves.find(t => { const g = t.absoluteGeometry; return cx >= g.x && cx < g.x + g.width && cy >= g.y && cy < g.y + g.height; });
    if (!d) return;
    d.padding = space;
    w.tile = d;
}

// Only a window demanding attention just now, or the only one already demanding it
function ahead() {
    let done = false;
    const release = w => { if (!done && w.demandsAttention) { done = true; w.minimized = false; workspace.activeWindow = w; } };
    const watch = w => w.demandsAttentionChanged.connect(() => release(w));
    workspace.stackingOrder.forEach(watch);
    workspace.windowAdded.connect(w => { watch(w); release(w); });
    const laterTimer = new QTimer();
    laterTimer.singleShot = true; laterTimer.interval = 900;
    laterTimer.timeout.connect(() => { const z = workspace.stackingOrder.filter(w => w.demandsAttention); if (z.length === 1) release(z[0]); });
    laterTimer.start();
}

if (todo.co === "ahead") ahead();
else if (todo.co === "reveal") reveal();
else {
    const w = find(todo.window);
    if (w) {
        if (todo.co === "fill") fill(w, todo.zone, todo.space);
        else if (todo.co === "place") place(w, todo.tiling, todo.cast, todo.space);
        else if (todo.co === "vacant") { w.tile = null; w.setMaximize(false, false); }
        else if (todo.co === "hideWindow") w.minimized = true;
        if (todo.co !== "hideWindow" && todo.co !== "fill") workspace.activeWindow = w;
    }
}
