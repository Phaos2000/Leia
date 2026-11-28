// Builds the Leia icons from the hand-drawn grids in design/chords-gui/icon/icon-<mode>-<size>.txt, in the
// colours of both themes. Outputs: PNGs (icon-<mode>-<px>-<theme>.png) + an enlarged preview sheet in
// design/chords-gui/icon/png/, one .ico per mode and theme in tools/chords_gui/ (leia-<mode>-<theme>.ico,
// 16, 24, 32, 48, 256 px), and include/ChordsGuiIcon.h for drawing the icon inside the GUI.
// The light icons are the exe and shortcut icon; the tray uses the icons of the app's current theme.
// Usage (from the repo root): node tools/chords_gui/gen_icon.js
"use strict";
const fs = require("fs");
const path = require("path");
const { writeRgba } = require("./pngio");
const { palettes } = require("./palettes");
const root = path.resolve(__dirname, "..", "..");
const iconDir = path.join(root, "design/chords-gui/icon");
const pngDir = path.join(iconDir, "png");
fs.mkdirSync(pngDir, { recursive: true });

// Grid letter -> palette role (see Role in include/ChordsGui.h). '.' is transparent.
const ROLE = { K: 0, F: 2, H: 3, W: 8, D: 9, M: 11, O: 12 };
const MODES = ["off", "smart", "free"];
const THEMES = ["light", "dark"];
const all = palettes();

function loadGrid(mode, size, kind = "icon") {
  const name = `${kind}-${mode}-${size}.txt`;
  const rows = fs.readFileSync(path.join(iconDir, name), "utf8").split(/\r?\n/).filter((r) => r.length);
  if (rows.length !== size || rows.some((r) => r.length !== size)) throw new Error(`${name} is not ${size}x${size}`);
  for (const r of rows) for (const ch of r) if (ch !== "." && !(ch in ROLE)) throw new Error(`${name}: unknown letter ${ch}`);
  return rows;
}
function toRgba(rows, scale, pal) {
  const n = rows.length * scale;
  const rgba = new Uint8Array(n * n * 4);
  for (let y = 0; y < n; ++y)
    for (let x = 0; x < n; ++x) {
      const ch = rows[Math.floor(y / scale)][Math.floor(x / scale)];
      if (ch === ".") continue;
      const c = pal[ROLE[ch]], i = (y * n + x) * 4;
      rgba[i] = (c >> 16) & 255; rgba[i + 1] = (c >> 8) & 255; rgba[i + 2] = c & 255; rgba[i + 3] = 255;
    }
  return { n, rgba };
}
// Each output size comes from one hand-drawn grid scaled by a whole number.
const SIZES = [[16, 16, 1], [24, 24, 1], [32, 32, 1], [48, 24, 2], [256, 32, 8]];

function dibEntry(n, rgba) {
  const maskStride = Math.ceil(n / 32) * 4;
  const hdr = Buffer.alloc(40);
  hdr.writeUInt32LE(40, 0); hdr.writeInt32LE(n, 4); hdr.writeInt32LE(n * 2, 8);
  hdr.writeUInt16LE(1, 12); hdr.writeUInt16LE(32, 14); hdr.writeUInt32LE(n * n * 4 + maskStride * n, 20);
  const px = Buffer.alloc(n * n * 4), mask = Buffer.alloc(maskStride * n);
  for (let y = 0; y < n; ++y)
    for (let x = 0; x < n; ++x) {
      const s = (y * n + x) * 4, d = ((n - 1 - y) * n + x) * 4;
      px[d] = rgba[s + 2]; px[d + 1] = rgba[s + 1]; px[d + 2] = rgba[s]; px[d + 3] = rgba[s + 3];
      if (rgba[s + 3] === 0) mask[(n - 1 - y) * maskStride + (x >> 3)] |= 0x80 >> (x & 7);
    }
  return Buffer.concat([hdr, px, mask]);
}
function writeIco(file, images) {
  const head = Buffer.alloc(6 + 16 * images.length);
  head.writeUInt16LE(0, 0); head.writeUInt16LE(1, 2); head.writeUInt16LE(images.length, 4);
  let offset = head.length;
  images.forEach(({ n, data }, i) => {
    const e = 6 + 16 * i;
    head[e] = n >= 256 ? 0 : n; head[e + 1] = n >= 256 ? 0 : n; head[e + 2] = 0; head[e + 3] = 0;
    head.writeUInt16LE(1, e + 4); head.writeUInt16LE(32, e + 6);
    head.writeUInt32LE(data.length, e + 8); head.writeUInt32LE(offset, e + 12);
    offset += data.length;
  });
  fs.writeFileSync(file, Buffer.concat([head, ...images.map((im) => im.data)]));
}

const grids = {};
for (const mode of MODES) grids[mode] = { 16: loadGrid(mode, 16), 24: loadGrid(mode, 24), 32: loadGrid(mode, 32) };
for (const theme of THEMES)
  for (const mode of MODES) {
    const images = [];
    for (const [n, src, scale] of SIZES) {
      const { rgba } = toRgba(grids[mode][src], scale, all[theme]);
      const png = writeRgba(n, n, rgba);
      fs.writeFileSync(path.join(pngDir, `icon-${mode}-${n}-${theme}.png`), png);
      images.push({ n, data: n >= 256 ? png : dibEntry(n, rgba) });
    }
    writeIco(path.join(__dirname, `leia-${mode}-${theme}.ico`), images);
  }

// Preview sheet: each mode as a row, every size at 1x then 16/24/32 enlarged x6. Four bands, top to bottom:
// light icons on the light background, light icons on the dark background (the exe icon on a dark
// desktop), dark icons on the dark background, dark icons on the light background.
{
  const pad = 8, rowH = 256 + 2 * pad, cols = [16, 24, 32, 48, 256];
  const W = pad + cols.reduce((a, n) => a + n + pad, 0) + 3 * (32 * 6 + pad);
  const BANDS = [["light", "light"], ["light", "dark"], ["dark", "dark"], ["dark", "light"]];
  const H = rowH * MODES.length * BANDS.length;
  const rgba = new Uint8Array(W * H * 4);
  const fill = (x0, y0, w, h, c) => {
    for (let y = y0; y < y0 + h; ++y) for (let x = x0; x < x0 + w; ++x) {
      const i = (y * W + x) * 4; rgba[i] = (c >> 16) & 255; rgba[i + 1] = (c >> 8) & 255; rgba[i + 2] = c & 255; rgba[i + 3] = 255;
    }
  };
  const blit = (x0, y0, img) => {
    for (let y = 0; y < img.n; ++y) for (let x = 0; x < img.n; ++x) {
      const s = (y * img.n + x) * 4; if (!img.rgba[s + 3]) continue;
      const d = ((y0 + y) * W + x0 + x) * 4; rgba[d] = img.rgba[s]; rgba[d + 1] = img.rgba[s + 1]; rgba[d + 2] = img.rgba[s + 2]; rgba[d + 3] = 255;
    }
  };
  BANDS.forEach(([theme, back], t) => {
    MODES.forEach((mode, m) => {
      const y0 = (t * MODES.length + m) * rowH;
      fill(0, y0, W, rowH, all[back][1]);
      let x = pad;
      for (const [n, src, scale] of SIZES) { blit(x, y0 + pad, toRgba(grids[mode][src], scale, all[theme])); x += n + pad; }
      for (const s of [16, 24, 32]) { blit(x, y0 + pad, toRgba(grids[mode][s], Math.floor(192 / s), all[theme])); x += 192 + pad; }
    });
  });
  fs.writeFileSync(path.join(pngDir, "icon-preview.png"), writeRgba(W, H, rgba));
}

// Header with the grids for drawing in the GUI (letters map to palette roles).
let h = "// Generated by tools/chords_gui/gen_icon.js from design/chords-gui/icon/*.txt. Do not edit.\n";
h += "// Icon grids: '.' transparent, K line, F face, H face light, W sparkle, D display, M display mid, O display lit.\n";
h += "#pragma once\n\nnamespace chordsgui {\n";
h += "// Index by icon mode: 0 = OFF (one note on the stem), 1 = SMART (triad on one stem + sparkle), 2 = FREE (triad on one stem).\n";
// 20 and 24: the title-bar icon of the 1.2X and 1.5X window sizes, title-<mode>-<size>.txt. They are the flat
// 16 px drawing enlarged by hand (no bevel), so the title bar looks the same at every size; the bevelled
// icon-<mode>-24.txt is the Windows icon only.
for (const size of [16, 20, 24, 32]) {
  h += `inline constexpr const char* kIcon${size}[3][${size}] = {\n`;
  for (const mode of MODES) {
    const rows = size === 20 || size === 24 ? loadGrid(mode, size, "title") : grids[mode][size];
    h += "    {\n" + rows.map((r) => `        "${r}",`).join("\n") + "\n    },\n";
  }
  h += "};\n";
}
h += "}  // namespace chordsgui\n";
fs.writeFileSync(path.join(root, "include/ChordsGuiIcon.h"), h);
console.log("wrote icon PNGs, preview, 6 .ico files and include/ChordsGuiIcon.h");
