// Seeds a larger font from font-5x9.txt by moving each ink pixel to a new grid position and joining
// neighbouring ink pixels with 1 px lines, so strokes stay 1 px wide. Output in the same text format.
// A starting point only: every seeded glyph is then checked and corrected by hand.
// Usage: node tools/chords_gui/seed_font.js <src.txt> <out.txt> <w> <h> <colmap> <rowmap>   (maps comma-separated)
"use strict";
const fs = require("fs");
const [src, out, W, H, cm, rm] = process.argv.slice(2);
const w = +W, h = +H, colMap = cm.split(",").map(Number), rowMap = rm.split(",").map(Number);
const lines = fs.readFileSync(src, "utf8").split(/\r?\n/);
const glyphs = new Map();
const header = [];  // the source header is copied; replace it by hand
for (let i = 0; i < lines.length; ++i) {
  const line = lines[i];
  if (!line.startsWith("codes ")) { if (!glyphs.size) header.push(line); continue; }
  const codes = line.slice(6).trim().split(/\s+/).map(Number);
  const rows = lines.slice(i + 1, i + 10);
  codes.forEach((code, g) => glyphs.set(code, rows.map((r) => r.split(" ")[g])));
  i += 9;
}
function scale(g) {
  const grid = Array.from({ length: h }, () => Array(w).fill(false));
  const ink = (x, y) => y >= 0 && y < 9 && x >= 0 && x < 5 && g[y][x] === "#";
  const plot = (x, y) => { if (x >= 0 && y >= 0 && x < w && y < h) grid[y][x] = true; };
  const line = (x0, y0, x1, y1) => {
    const dx = Math.abs(x1 - x0), dy = Math.abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    let e = dx - dy;
    for (;;) {
      plot(x0, y0);
      if (x0 === x1 && y0 === y1) break;
      const e2 = 2 * e;
      if (e2 > -dy) { e -= dy; x0 += sx; }
      if (e2 < dx) { e += dx; y0 += sy; }
    }
  };
  for (let y = 0; y < 9; ++y)
    for (let x = 0; x < 5; ++x) {
      if (!ink(x, y)) continue;
      plot(colMap[x], rowMap[y]);
      for (const [ax, ay] of [[1, 0], [0, 1], [1, 1], [-1, 1]]) {
        const nx = x + ax, ny = y + ay;
        if (!ink(nx, ny)) continue;
        if (ax && ay && (ink(x + ax, y) || ink(x, y + ay))) continue;  // a corner: the straight links draw it
        line(colMap[x], rowMap[y], colMap[nx], rowMap[ny]);
      }
    }
  return grid.map((r) => r.map((v) => (v ? "#" : ".")).join(""));
}
const codes = [...glyphs.keys()].sort((a, b) => a - b);
let o = header.join("\n") + "\n";
for (let i = 0; i < codes.length; i += 16) {
  const band = codes.slice(i, i + 16);
  const sc = band.map((c) => scale(glyphs.get(c)));
  o += "codes " + band.join(" ") + "\n";
  for (let y = 0; y < h; ++y) o += sc.map((g) => g[y]).join(" ") + "\n";
}
fs.writeFileSync(out, o);
console.log(`wrote ${out}: ${codes.length} glyphs ${w}x${h}`);
