// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// KWin script: after a window snaps, tells the shell which parts of the screen stay free
let offeredFor = null;

function sendOffer(o) { callDBus("%SHELL%", "/Shell", "%SHELL%", "snapped", o ? JSON.stringify(o) : ""); }

function withdraw() {
    if (!offeredFor) return;
    offeredFor = null;
    sendOffer(null);
}

// Halves and quarters around a window snapped by KWin itself
function gridZones(w) {
    const p = workspace.clientArea(KWin.MaximizeArea, w), f = w.frameGeometry;
    const narrow = f.width < p.width * 0.6, low = f.height < p.height * 0.6;
    if (!narrow && !low) return [];
    const col = f.x + f.width / 2 > p.x + p.width / 2 ? 1 : 0, row = f.y + f.height / 2 > p.y + p.height / 2 ? 1 : 0;
    const width = (p.width - 3 * space) / 2, height = (p.height - 3 * space) / 2;
    const zone = (c, r, mode) => ({
        mode: mode,
        x: c === null ? p.x + space : p.x + space + c * (width + space), width: c === null ? p.width - 2 * space : width,
        y: r === null ? p.y + space : p.y + space + r * (height + space), height: r === null ? p.height - 2 * space : height
    });
    if (narrow && !low) return [zone(1 - col, null, col ? "Left" : "Right")];
    if (low && !narrow) return [zone(null, 1 - row, row ? "Top" : "Bottom")];
    const name = (c, r) => (r ? "Bottom" : "Top") + (c ? "Right" : "Left");
    return [[1 - col, row], [1 - col, 1 - row], [col, 1 - row]].map(([c, r]) => zone(c, r, name(c, r)));
}

function freeZones(w) {
    const leaves = [], walk = t => t.tiles.length ? t.tiles.forEach(walk) : leaves.push(t);
    walk(workspace.rootTile(w.output, workspace.currentDesktop));
    // Parts of a chosen layout, or else the plain grid
    const zones = leaves.length > 1 && leaves.includes(w.tile)
        ? leaves.filter(t => t !== w.tile).map(t => { const g = t.absoluteGeometry; return { x: g.x + space, y: g.y + space, width: g.width - 2 * space, height: g.height - 2 * space }; })
            .sort((a, b) => Math.abs(a.x - b.x) > 10 ? a.x - b.x : a.y - b.y)
        : gridZones(w);
    const snapped = workspace.stackingOrder.filter(o => o !== w && o.normalWindow && o.tile && !o.minimized && o.output === w.output && onThisDesktop(o));
    return zones.filter(z => !snapped.some(o => {
        const g = o.frameGeometry, x = g.x + g.width / 2, y = g.y + g.height / 2;
        return x > z.x && x < z.x + z.width && y > z.y && y < z.y + z.height;
    }));
}

function onThisDesktop(w) { return w.onAllDesktops || w.desktops.includes(workspace.currentDesktop); }

function offer(w) {
    if (w.deleted || !w.tile || w.move || w.resize || w !== workspace.activeWindow) return;
    const zones = freeZones(w);
    // Minimized windows are offered too; snapped ones still in view stay where they are
    const covered = o => { const a = o.frameGeometry, b = w.frameGeometry; return a.x + a.width / 2 > b.x && a.x + a.width / 2 < b.x + b.width && a.y + a.height / 2 > b.y && a.y + a.height / 2 < b.y + b.height; };
    const others = workspace.stackingOrder.filter(o => o !== w && o.normalWindow && o.resizeable && o.moveable && !o.skipTaskbar && !o.fullScreen
        && onThisDesktop(o) && !(o.tile && !o.minimized && o.output === w.output && !covered(o))).reverse();
    if (!zones.length || !others.length) return withdraw();
    const screen = w.output.geometry;
    offeredFor = w;
    sendOffer({
        screen: w.output.name,
        zones: zones.map(z => ({ x: z.x - screen.x, y: z.y - screen.y, width: z.width, height: z.height, mode: z.mode || "", screen: w.output.name })),
        windows: others.map(o => ({ id: String(o.internalId), label: o.caption, app: String(o.desktopFileName || o.resourceClass), hidden: o.minimized }))
    });
}

function trackSnapping(w) {
    if (!w.normalWindow) return;
    // Wait until the window has arrived
    const later = new QTimer();
    later.singleShot = true; later.interval = 260;
    later.timeout.connect(() => offer(w));
    w.closed.connect(() => { later.stop(); if (offeredFor === w) withdraw(); });
    w.tileChanged.connect(() => {
        if (w.tile) later.start();
        else { later.stop(); if (offeredFor === w) withdraw(); }
    });
    w.minimizedChanged.connect(() => { if (offeredFor === w && w.minimized) withdraw(); });
}
workspace.stackingOrder.forEach(trackSnapping);
workspace.windowAdded.connect(trackSnapping);
workspace.currentDesktopChanged.connect(withdraw);
