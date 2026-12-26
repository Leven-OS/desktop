// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// KWin script: keeps a %SPACE% px gap around tiled and maximized windows (0 = none)
const space = %SPACE%;

function align(w) {
    if (!w || !w.normalWindow || w.fullScreen) return;
    if (w.tile) {
        // KWin halves the whole screen including the panel; halve only the space above it
        const g = w.tile.relativeGeometry, half = conversion(w)[1](0.5), near = v => Math.abs(v - 0.5) < 0.035 && Math.abs(v - half) > 0.0005;
        if (!w.resize && near(g.y)) w.tile.relativeGeometry = { x: g.x, y: half, width: g.width, height: g.y + g.height - half };
        else if (!w.resize && near(g.y + g.height)) w.tile.relativeGeometry = { x: g.x, y: g.y, width: g.width, height: half - g.y };
        if (w.tile.padding !== space) w.tile.padding = space;
        return;
    }
    if (!w.maximizeMode || w.move || w.resize) return;
    // 1 = vertical, 2 = horizontal, 3 = full
    const p = workspace.clientArea(KWin.MaximizeArea, w), g = w.frameGeometry;
    const vertical = w.maximizeMode & 1, horizontal = w.maximizeMode & 2;
    const c = {
        x: horizontal ? p.x + space : g.x, y: vertical ? p.y + space : g.y,
        width: horizontal ? p.width - 2 * space : g.width, height: vertical ? p.height - 2 * space : g.height
    };
    if (Math.abs(c.x - g.x) + Math.abs(c.y - g.y) + Math.abs(c.width - g.width) + Math.abs(c.height - g.height) > 1)
        w.frameGeometry = c;
}
function track(w) {
    if (!w.normalWindow) return;
    let goal = w.maximizeMode;
    let remaining = 0; // Guard: a window that rejects the size must not loop KWin
    // On restore and fullscreen, size changes before state, do not touch then
    const wholeScreen = () => { const g = w.frameGeometry, o = w.output.geometry; return g.width >= o.width && g.height >= o.height; };
    // With an auto-hidden panel a maximized window is screen-sized too, decide later
    const later = new QTimer();
    later.singleShot = true; later.interval = 120;
    later.timeout.connect(() => { if (!w.deleted && !w.fullScreen && goal === w.maximizeMode) align(w); });
    w.closed.connect(() => later.stop());
    const again = () => { if (wholeScreen()) later.start(); if (remaining > 0 && goal === w.maximizeMode && !wholeScreen()) { --remaining; align(w); } };
    const change = () => { remaining = 3; align(w); };
    w.tileChanged.connect(change);
    w.maximizedAboutToChange.connect(m => { goal = m; });
    // A program started maximized has no geometry to restore to
    let fromBeginning = w.maximizeMode === 3;
    w.maximizedChanged.connect(() => {
        change();
        if (!fromBeginning || w.maximizeMode || w.tile) return;
        fromBeginning = false;
        const p = workspace.clientArea(KWin.PlacementArea, w), g = w.frameGeometry;
        const s = Math.min(g.width, p.width - 2 * space), v = Math.min(g.height, p.height - 2 * space);
        w.frameGeometry = { x: Math.round(p.x + (p.width - s) / 2), y: Math.round(p.y + (p.height - v) / 2), width: s, height: v };
        arrange(w);
    });
    w.fullScreenChanged.connect(() => { if (!w.fullScreen) change(); });
    w.outputChanged.connect(change);
    w.frameGeometryChanged.connect(again);
    change();
}
function arrange(w) {
    if (!w.normalWindow || w.skipTaskbar || w.transient || w.fullScreen || w.maximizeMode || w.tile || !w.moveable) return;
    const area = workspace.currentDesktop, step = 44, stepX = 64;
    const others = workspace.stackingOrder.filter(o => o !== w && o.normalWindow && !o.skipTaskbar && !o.minimized && !o.fullScreen && !o.maximizeMode
        && !o.tile && o.output === w.output && (o.onAllDesktops || o.desktops.includes(area)));
    if (!others.length) return;
    const p = workspace.clientArea(KWin.PlacementArea, w), g = w.frameGeometry, latest = others[others.length - 1].frameGeometry;
    const x0 = p.x + space, y0 = p.y + space, x1 = p.x + p.width - space - g.width, y1 = p.y + p.height - space - g.height;
    if (x1 < x0 || y1 < y0) return;
    const covers = (x, y) => others.filter(o => { const f = o.frameGeometry;
        return y < f.y + 40 && y + g.height > f.y && x < f.x + 160 && x + g.width > f.x + f.width - 160; }).length;
    const overlaps = (x, y) => others.some(o => { const f = o.frameGeometry; return x < f.x + f.width && x + g.width > f.x && y < f.y + f.height && y + g.height > f.y; });
    const cx = Math.min(x1, latest.x + stepX), cy = Math.min(y1, latest.y + step);
    let best = null;
    const attempt = (x, y) => { const c = [covers(x, y) * 2 + (overlaps(x, y) ? 1 : 0), Math.abs(x - cx) + Math.abs(y - cy), x, y]; if (!best || c[0] < best[0] || c[0] === best[0] && c[1] < best[1]) best = c; };
    attempt(cx, cy);
    for (let y = y0; y <= y1; y += step / 2) for (let x = x0; x <= x1; x += step) attempt(x, y);
    w.frameGeometry = { x: Math.round(best[2]), y: Math.round(best[3]), width: g.width, height: g.height };
}
workspace.stackingOrder.forEach(track);
workspace.windowAdded.connect(w => { arrange(w); track(w); });
workspace.currentDesktopChanged.connect(() => workspace.stackingOrder.forEach(align));
