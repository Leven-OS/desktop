// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// Screen splits, prepended to both scripts; direction 1 = columns, 2 = rows, [share, inner split]
const stackedHalves = { direction: 2, parts: [[0.5], [0.5]] };
const trees = [
    null,
    { direction: 1, parts: [[0.5], [0.5]] },
    { direction: 1, parts: [[0.65], [0.35]] },
    { direction: 1, parts: [[1 / 3], [1 / 3], [1 / 3]] },
    { direction: 1, parts: [[0.5], [0.5, stackedHalves]] },
    { direction: 1, parts: [[0.5, stackedHalves], [0.5, stackedHalves]] }
];

// KWin measures tiles on the whole screen, we split only the space above the panel
function conversion(w) {
    const p = workspace.clientArea(KWin.MaximizeArea, w), o = w.output.geometry;
    const f = (beginning, len, whole_word) => t => t < 0.001 ? 0 : t > 0.999 ? 1 : (beginning + t * len) / whole_word;
    return [f(p.x - o.x, p.width, o.width), f(p.y - o.y, p.height, o.height)];
}

function split(tile, tree, x, y, s, v, leaves, fx, fy) {
    if (!tree) { leaves.push(tile); return; }
    tile.split(tree.direction);
    while (tile.tiles.length < tree.parts.length) tile.tiles[tile.tiles.length - 1].split(tree.direction);
    const kids = [...tile.tiles];
    tree.parts.forEach(([ratio, further], i) => {
        const r = tree.direction === 1 ? { x: x, y: y, width: s * ratio, height: v } : { x: x, y: y, width: s, height: v * ratio };
        kids[i].relativeGeometry = { x: fx(r.x), y: fy(r.y), width: fx(r.x + r.width) - fx(r.x), height: fy(r.y + r.height) - fy(r.y) };
        if (tree.direction === 1) x += r.width; else y += r.height;
        split(kids[i], further, r.x, r.y, r.width, r.height, leaves, fx, fy);
    });
}

function place(w, tiling, cast, space) {
    if (tiling === 0) { w.tile = null; w.setMaximize(true, true); return; }
    // Fill the rest with recently used visible windows, hidden ones stay hidden
    const area = workspace.currentDesktop;
    const following = workspace.stackingOrder.filter(o => o !== w && o.normalWindow && o.resizeable && !o.minimized && !o.fullScreen
        && o.output === w.output && (o.onAllDesktops || o.desktops.includes(area))).reverse();
    const root = workspace.rootTile(w.output, area), leaves = [];
    for (const d of [...root.tiles]) d.remove();
    root.padding = space;
    split(root, trees[tiling], 0, 0, 1, 1, leaves, ...conversion(w));
    const center = d => { const g = d.relativeGeometry; return [g.y, g.x]; };
    leaves.sort((a, b) => { const p = center(a), q = center(b); return Math.abs(p[0] - q[0]) > 0.01 ? p[0] - q[0] : p[1] - q[1]; });
    leaves.forEach((d, i) => {
        const o = i === cast ? w : following.shift();
        if (!o) return;
        if (o.maximizeMode) o.setMaximize(false, false);
        d.padding = space;
        o.tile = d;
    });
}
