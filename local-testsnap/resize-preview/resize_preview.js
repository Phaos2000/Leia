// Screen previews of Leia at the size it opens at on each screen: the biggest ZOOM size whose window fits.
// 1X, 1.2X and 1.5X are their own drawings shown pixel for pixel; 2X, 3X and 4X copy each 1X pixel to a
// whole block. Nothing is smoothed (only the all-screens diagram is shrunk, to compare the screens).
// Usage: node resize_preview.js <snapshot folder> <output folder>
"use strict";
const fs = require("fs");
const path = require("path");
const { readPng, writeRgba } = require("D:/000 software projects/MPK225 OpenKlave/tools/chords_gui/pngio.js");

const snap = process.argv[2], outDir = process.argv[3];
fs.mkdirSync(outDir, { recursive: true });
const load = (f) => readPng(fs.readFileSync(path.join(snap, f)));
const drawn = [load("chords-playing-dark.png"), load("chords-playing-1.2x-dark.png"), load("chords-playing-1.5x-dark.png")];
// The ZOOM table of include/ChordsGui.h: name, which drawing, screen pixels per drawing pixel.
const sizes = [["1X", 0, 1], ["1.2X", 1, 1], ["1.5X", 2, 1], ["2X", 0, 2], ["3X", 0, 3], ["4X", 0, 4]]
  .map(([name, d, n]) => ({ name, src: drawn[d], n, w: drawn[d].w * n, h: drawn[d].h * n }));
const TASKBAR = 40, TITLE = 31, FRAME_W = 16, FRAME_H = 39;  // Windows 10: the frame adds 16 x 39 to the picture

function canvas(w, h, rgb) {
  const c = { w, h, rgba: new Uint8Array(w * h * 4) };
  fill(c, 0, 0, w, h, rgb);
  return c;
}
function fill(c, x0, y0, w, h, [r, g, b]) {
  x0 = Math.round(x0); y0 = Math.round(y0); w = Math.round(w); h = Math.round(h);
  for (let y = Math.max(0, y0); y < Math.min(c.h, y0 + h); ++y)
    for (let x = Math.max(0, x0); x < Math.min(c.w, x0 + w); ++x) {
      const i = (y * c.w + x) * 4;
      c.rgba[i] = r; c.rgba[i + 1] = g; c.rgba[i + 2] = b; c.rgba[i + 3] = 255;
    }
}
function frame(c, x0, y0, w, h, rgb) {
  fill(c, x0, y0, w, 1, rgb); fill(c, x0, y0 + h - 1, w, 1, rgb);
  fill(c, x0, y0, 1, h, rgb); fill(c, x0 + w - 1, y0, 1, h, rgb);
}
// Whole-block copy: every source pixel becomes an n x n block.
function blit(c, src, x0, y0, n) {
  for (let y = 0; y < src.h * n; ++y)
    for (let x = 0; x < src.w * n; ++x) {
      if (x0 + x < 0 || x0 + x >= c.w || y0 + y < 0 || y0 + y >= c.h) continue;
      const s = (((y / n) | 0) * src.w + ((x / n) | 0)) * 4, d = ((y0 + y) * c.w + x0 + x) * 4;
      c.rgba[d] = src.rgba[s]; c.rgba[d + 1] = src.rgba[s + 1]; c.rgba[d + 2] = src.rgba[s + 2]; c.rgba[d + 3] = 255;
    }
}
// Averaged copy shrunk by k (the diagram only).
function blitShrink(c, src, x0, y0, n, k) {
  const W = Math.round((src.w * n) / k), H = Math.round((src.h * n) / k);
  for (let y = 0; y < H; ++y)
    for (let x = 0; x < W; ++x) {
      let r = 0, g = 0, b = 0, cnt = 0;
      for (let yy = Math.floor((y * k) / n); yy < Math.min(src.h, Math.ceil(((y + 1) * k) / n)); ++yy)
        for (let xx = Math.floor((x * k) / n); xx < Math.min(src.w, Math.ceil(((x + 1) * k) / n)); ++xx) {
          const s = (yy * src.w + xx) * 4; r += src.rgba[s]; g += src.rgba[s + 1]; b += src.rgba[s + 2]; ++cnt;
        }
      if (cnt) fill(c, x0 + x, y0 + y, 1, 1, [r / cnt, g / cnt, b / cnt]);
    }
}

const screens = [
  { name: "your-screen-1024x768", w: 1024, h: 768 },
  { name: "laptop-1366x768", w: 1366, h: 768 },
  { name: "1080p-1920x1080", w: 1920, h: 1080 },
  { name: "1440p-2560x1440", w: 2560, h: 1440 },
  { name: "4k-3840x2160", w: 3840, h: 2160 },
];
for (const f of fs.readdirSync(outDir)) if (/^leia-on-.*\.png$/.test(f)) fs.unlinkSync(path.join(outDir, f));
const report = [];
for (const s of screens) {
  const workH = s.h - TASKBAR;
  const fits = sizes.filter((z) => z.w + FRAME_W <= s.w && z.h + FRAME_H <= workH);
  const z = (s.size = fits[fits.length - 1]);
  const c = canvas(s.w, s.h, [46, 52, 64]);
  fill(c, 0, workH, s.w, TASKBAR, [24, 26, 32]);
  const x0 = ((s.w - z.w) / 2) | 0, y0 = (((workH - z.h - FRAME_H) / 2) | 0) + TITLE;
  fill(c, x0 - 1, y0 - TITLE, z.w + 2, z.h + TITLE + 1, [32, 32, 32]);  // title bar and 1 px border
  blit(c, z.src, x0, y0, z.n);
  const file = path.join(outDir, `leia-on-${s.name}-at-${z.name.toLowerCase()}.png`);
  fs.writeFileSync(file, writeRgba(c.w, c.h, c.rgba));
  report.push(`${file}\n    opens at ${z.name}: picture ${z.w} x ${z.h}, window with its frame ${z.w + FRAME_W} x ${z.h + FRAME_H}, ` +
    `${Math.round(((z.h + FRAME_H) / workH) * 100)}% of the usable height (${workH}); sizes that fit: ${fits.map((f) => f.name).join(", ")}`);
}

// One diagram: every screen drawn at the same scale (1/4), side by side.
const K = 4, GAP = 24;
const totalW = screens.reduce((a, s) => a + s.w / K + GAP, GAP);
const maxH = Math.max(...screens.map((s) => s.h / K)) + 2 * GAP;
const d = canvas(Math.ceil(totalW), Math.ceil(maxH), [232, 232, 232]);
let x = GAP;
for (const s of screens) {
  const sw = s.w / K, sh = s.h / K, y = maxH - GAP - sh, z = s.size;
  fill(d, x, y, sw, sh, [46, 52, 64]);
  fill(d, x, y + sh - TASKBAR / K, sw, TASKBAR / K, [24, 26, 32]);
  frame(d, x - 1, y - 1, sw + 2, sh + 2, [0, 0, 0]);
  const ww = z.w / K, wh = (z.h + FRAME_H) / K;
  const wx = Math.round(x + (sw - ww) / 2), wy = Math.round(y + (sh - TASKBAR / K - wh) / 2);
  fill(d, wx, wy, ww, TITLE / K, [32, 32, 32]);
  blitShrink(d, z.src, wx, Math.round(wy + TITLE / K), z.n, K);
  x += sw + GAP;
}
const df = path.join(outDir, "all-screens-same-scale.png");
fs.writeFileSync(df, writeRgba(d.w, d.h, d.rgba));
report.push(`${df}\n    left to right: ${screens.map((s) => s.name + " at " + s.size.name).join(", ")}`);
fs.writeFileSync(path.join(outDir, "README.txt"), report.join("\n") + "\n");
console.log(report.join("\n"));
