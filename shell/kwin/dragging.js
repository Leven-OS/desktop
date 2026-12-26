// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// KWin script: tells the shell when to show the layout bar on drag; null = bar disabled
const toolRow = %TOOL_ROW%;

function trackDragging(w) {
    if (!toolRow || !w.normalWindow) return;
    let latest = "", selection = null, beginning = null;
    const send = (status, screen) => {
        const s = JSON.stringify({ status: status, screen: screen, tiling: selection ? selection[0] : -1, cast: selection ? selection[1] : -1 });
        if (s === latest) return;
        latest = s;
        callDBus("%SHELL%", "/Shell", "%SHELL%", "dragging", s);
    };
    w.interactiveMoveResizeStarted.connect(() => { const k = workspace.cursorPos; beginning = [k.x, k.y]; selection = null; } /* copy, cursorPos is a live reference */);
    w.interactiveMoveResizeStepped.connect(() => {
        if (!w.move || !w.resizeable || !w.maximizable) return;
        const k = workspace.cursorPos, o = workspace.screenAt(k), g = o.geometry, x = k.x - g.x - g.width / 2, y = k.y - g.y;
        if (!latest && beginning && Math.abs(k.x - beginning[0]) + Math.abs(k.y - beginning[1]) < 24) return;
        const atBar = y < toolRow.tallness + 24 && Math.abs(x) < toolRow.breadth / 2 + 48;
        selection = atBar ? toolRow.parts.find(c => x >= c[2] && x < c[2] + c[4] && y >= c[3] && y < c[3] + c[5]) || null : null;
        send(atBar ? 2 : 1, o.name);
    });
    w.interactiveMoveResizeFinished.connect(() => {
        if (!latest) return;
        const goal = selection;
        selection = null;
        send(0, "");
        latest = "";
        if (goal) place(w, goal[0], goal[1], space);
    });
}
workspace.stackingOrder.forEach(trackDragging);
workspace.windowAdded.connect(trackDragging);
