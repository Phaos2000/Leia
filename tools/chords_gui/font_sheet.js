// Draws sample text in several fonts to one PNG for judging: each font given as file:w:h:advance:scale.
// Usage: node tools/chords_gui/font_sheet.js <out.png> "<font.txt>|<w>|<h>|<advance>|<scale>" [...]
"use strict";
const fs = require("fs");
const path = require("path");
const { writeRgba } = require("./pngio");
function load(file, w, h) {
  const lines = fs.readFileSync(file, "utf8").split(/\r?\n/), m = new Map();
  for (let i = 0; i < lines.length; ++i) {
    if (!lines[i].startsWith("codes ")) continue;
    const codes = lines[i].slice(6).trim().split(/\s+/).map(Number), rows = lines.slice(i + 1, i + 1 + h);
    codes.forEach((c, g) => m.set(c, rows.map((r) => r.split(" ")[g])));
    i += h;
  }
  return m;
}
const samples = [
  "CHORD SELECT  KEY: C  SCALE: Major  VOICE: Close",
  "SMART  FREE  OFF  LEARN  CLEAR  KEEP LAST  UNDO PIN",
  "Cmaj7  Am7b5  F#m9  Bbsus4  G7/B  Dadd9  E(b9)",
  "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789",
  "abcdefghijklmnopqrstuvwxyz !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~",
];
const specs = process.argv.slice(3).map((s) => { const [f, w, h, a, k] = s.split("|"); return { f, w: +w, h: +h, a: +a, k: +k, g: load(f, +w, +h) }; });
const pad = 8;
const blocks = specs.map((s) => ({ s, bw: Math.max(...samples.map((t) => t.length)) * s.a * s.k, bh: samples.length * (s.h + 6) * s.k }));
const W = Math.max(...blocks.map((b) => b.bw)) + 2 * pad, H = blocks.reduce((t, b) => t + b.bh + pad, pad);
const rgba = Buffer.alloc(W * H * 4);
const put = (x, y, c) => { const i = (y * W + x) * 4; rgba[i] = c[0]; rgba[i + 1] = c[1]; rgba[i + 2] = c[2]; rgba[i + 3] = 255; };
for (let y = 0; y < H; ++y) for (let x = 0; x < W; ++x) put(x, y, [0x10, 0x14, 0x18]);
let y0 = pad;
for (const { s, bh } of blocks) {
  samples.forEach((t, li) => {
    for (let ci = 0; ci < t.length; ++ci) {
      const g = s.g.get(t.charCodeAt(ci)) || s.g.get(63);
      for (let r = 0; r < s.h; ++r)
        for (let c = 0; c < s.w; ++c)
          if (g[r][c] === "#")
            for (let yy = 0; yy < s.k; ++yy)
              for (let xx = 0; xx < s.k; ++xx)
                put(pad + (ci * s.a + c) * s.k + xx, y0 + (li * (s.h + 6) + r) * s.k + yy, [0xd8, 0xe0, 0xe8]);
    }
  });
  y0 += bh + pad;
}
fs.writeFileSync(process.argv[2], writeRgba(W, H, rgba));
console.log(`wrote ${process.argv[2]} ${W}x${H}`);
