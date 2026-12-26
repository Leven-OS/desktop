// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// KWin script: reports active screen and top center state: 0 free, 1 window, 2 fullscreen
let latestTop = "";
// KWin reports our own surfaces as normal windows too, but they cannot be minimized
const regularWindow = w => !!w && w.normalWindow && w.minimizable;
function reportTop() {
    const a = workspace.activeWindow, o = regularWindow(a) && a.output ? a.output : workspace.activeScreen;
    if (!o) return;
    const g = o.geometry, center = g.x + g.width / 2;
    let status = 0;
    for (const w of workspace.stackingOrder) {
        if (!regularWindow(w) || w.minimized || w.output !== o || !(w.onAllDesktops || w.desktops.includes(workspace.currentDesktop))) continue;
        const r = w.frameGeometry;
        if (w.fullScreen) status = 2;
        else if (status === 2) status = 1;
        else if (r.y < g.y + 40 && r.x < center + 130 && r.x + r.width > center - 130) status = 1;
    }
    const s = o.name + " " + status;
    if (s === latestTop) return;
    latestTop = s;
    callDBus("%SHELL%", "/Shell", "%SHELL%", "top", o.name, status);
}
function trackTop(w) {
    if (!w.normalWindow) return;
    for (const s of ["minimizedChanged", "fullScreenChanged", "outputChanged", "desktopsChanged", "interactiveMoveResizeFinished"]) w[s].connect(reportTop);
    w.frameGeometryChanged.connect(() => { if (!w.move && !w.resize) reportTop(); });
}
workspace.stackingOrder.forEach(trackTop);
workspace.windowAdded.connect(w => { trackTop(w); reportTop(); });
workspace.windowRemoved.connect(reportTop);
workspace.windowActivated.connect(reportTop);
workspace.currentDesktopChanged.connect(reportTop);
workspace.screensChanged.connect(() => { latestTop = ""; reportTop(); });
reportTop();
