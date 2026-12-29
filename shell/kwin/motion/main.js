// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// KWin effect: animates windows on open and close and to their new place on maximize, tiling and layouts
"use strict";

// Durations come from tokens.json at build time
const LEN = @MOTION_LARGE@, IN = @MOTION_MEDIUM@, OUT = @MOTION_SMALL@, FROM = 0.94, LEAST = 40;
// The shell animates its own surfaces
const ours = w => String(w.windowClass).includes("leven-shell") && !w.hasDecoration;
const opens = w => !ours(w) && w.managed && !w.popupWindow && !w.lockScreen && !w.outline && (w.normalWindow || w.dialog);
const difference = (a, b) => Math.max(Math.abs(a.x - b.x), Math.abs(a.y - b.y), Math.abs(a.width - b.width), Math.abs(a.height - b.height));
const duplicate = g => ({ x: g.x, y: g.y, width: g.width, height: g.height });

class Motion {
    constructor() {
        effects.windowAdded.connect(w => { this.track(w, Date.now()); this.appear(w); });
        effects.windowClosed.connect(w => this.leave(w));
        for (const w of effects.stackingOrder) this.track(w, 0);
        effect.animationEnded.connect(w => { w.setData(Effect.WindowForceBlurRole, null); delete w.motion; });
    }
    track(w, sinceWhen) {
        if (!w.normalWindow) return;
        w.sinceWhen = sinceWhen;
        w.windowFrameGeometryChanged.connect((o, former) => this.change(o, former));
    }
    appear(w) {
        const len = animationTime(IN);
        if (len < 10 || effects.hasActiveFullScreenEffect || !w.visible || !opens(w) || effect.isGrabbed(w, Effect.WindowAddedGrabRole)) return;
        w.setData(Effect.WindowForceBlurRole, true);
        w.appearing = animate({ window: w, duration: len, curve: QEasingCurve.OutCubic, animations: [{ type: Effect.Scale, from: FROM }, { type: Effect.Opacity, from: 0 }] });
    }
    leave(w) {
        const len = animationTime(OUT);
        if (len < 10 || effects.hasActiveFullScreenEffect || !w.visible || w.skipsCloseAnimation || !opens(w) || effect.isGrabbed(w, Effect.WindowClosedGrabRole)) return;
        if (w.appearing) cancel(w.appearing);
        w.setData(Effect.WindowForceBlurRole, true);
        animate({ window: w, duration: len, curve: QEasingCurve.InCubic, animations: [{ type: Effect.Scale, to: FROM }, { type: Effect.Opacity, to: 0 }] });
    }
    cancel(w) {
        if (!w.motion) return;
        cancel(w.motion.id);
        delete w.motion;
    }
    change(w, former) {
        const len = animationTime(LEN), freshOne = duplicate(w.geometry), shot_card = effects.virtualScreenSize;
        // Skip dragged, new and fullscreen windows
        if (len < 10 || !w.visible || w.move || w.resize || w.fullScreen || Date.now() - w.sinceWhen < 500
            || (former.width >= shot_card.width && former.height >= shot_card.height)) return this.cancel(w);
        let origin = duplicate(former), remaining = len;
        if (w.motion) {
            // A new change mid-animation continues from the currently visible position
            const t = Math.min(1, (Date.now() - w.motion.when) / w.motion.len), k = 1 - Math.pow(1 - t, 2), a = w.motion.origin, b = w.motion.destination;
            origin = { x: a.x + (b.x - a.x) * k, y: a.y + (b.y - a.y) * k, width: a.width + (b.width - a.width) * k, height: a.height + (b.height - a.height) * k };
            // A small gap adjustment does not extend the animation
            if (difference(b, freshOne) < LEAST) remaining = Math.max(60, w.motion.len * (1 - t));
            this.cancel(w);
        } else if (difference(former, freshOne) < LEAST) return;
        w.setData(Effect.WindowForceBlurRole, true);
        const id = animate({
            window: w, duration: remaining,
            animations: [
                { type: Effect.Size, curve: QEasingCurve.OutQuad, from: { value1: origin.width, value2: origin.height }, to: { value1: freshOne.width, value2: freshOne.height } },
                { type: Effect.Translation, curve: QEasingCurve.OutQuad, to: { value1: 0, value2: 0 },
                  from: { value1: origin.x - freshOne.x - (freshOne.width - origin.width) / 2, value2: origin.y - freshOne.y - (freshOne.height - origin.height) / 2 } }
            ]
        });
        w.motion = { id: id, when: Date.now(), len: remaining, origin: origin, destination: freshOne };
    }
}
new Motion();
