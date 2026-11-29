// Reads the two theme palettes from include/ChordsGui.h (the one source of truth for colours).
"use strict";
const fs = require("fs");
const path = require("path");
function palettes() {
  const src = fs.readFileSync(path.resolve(__dirname, "..", "..", "include/ChordsGui.h"), "utf8");
  const out = {};
  for (const [name, key] of [["dark", "kPaletteDark"], ["light", "kPaletteLight"]]) {
    const m = src.match(new RegExp(key + "\\[16\\]\\s*=\\s*\\{([^}]*)\\}"));
    if (!m) throw new Error(`${key} not found in include/ChordsGui.h`);
    const vals = [...m[1].replace(/\/\/[^\n]*/g, "").matchAll(/0x([0-9a-fA-F]{6})/g)].map((x) => parseInt(x[1], 16));
    if (vals.length !== 16) throw new Error(`${key} has ${vals.length} colours, expected 16`);
    if (new Set(vals).size !== 16) throw new Error(`${key} has duplicate colours`);
    out[name] = vals;
  }
  return out;
}
// Contrast ratio of two 0xRRGGBB colours (sRGB relative luminance, as in the WCAG 2 definition).
function luminance(v) {
  const lin = (c) => { c /= 255; return c <= 0.04045 ? c / 12.92 : Math.pow((c + 0.055) / 1.055, 2.4); };
  return 0.2126 * lin((v >> 16) & 255) + 0.7152 * lin((v >> 8) & 255) + 0.0722 * lin(v & 255);
}
function contrast(a, b) {
  const la = luminance(a), lb = luminance(b);
  return (Math.max(la, lb) + 0.05) / (Math.min(la, lb) + 0.05);
}
// Role pairs that must stand apart: [foreground, background, minimum]. Text needs 4.5; lamps and
// other marks that are not letters need 3. Role names as in kRoleNames.
const kContrastPairs = [
  ["TEXT", "BG", 4.5], ["TEXT", "FACE", 4.5], ["TEXT", "FACE_HI", 4.5],
  ["TEXT_DIM", "BG", 4.5], ["TEXT_DIM", "FACE", 4.5], ["TEXT_DIM", "FACE_HI", 4.5],
  ["HEAD_TEXT", "HEAD", 4.5],
  ["DISP_ON", "DISP_BG", 4.5], ["DISP_ON", "DISP_OFF", 4.5], ["DISP_MID", "DISP_BG", 4.5],
  ["ACCENT", "FACE", 3], ["OK", "FACE", 3], ["ERR", "FACE", 3],
];
const kRoles = ["LINE", "BG", "FACE", "FACE_HI", "FACE_LO", "TEXT", "TEXT_DIM", "HEAD", "HEAD_TEXT", "DISP_BG",
                "DISP_OFF", "DISP_MID", "DISP_ON", "ACCENT", "OK", "ERR"];
// Every pair below its minimum, as text lines (empty when all pass).
function contrastFailures(p, name) {
  const out = [];
  for (const [fg, bg, min] of kContrastPairs) {
    const r = contrast(p[kRoles.indexOf(fg)], p[kRoles.indexOf(bg)]);
    if (r < min) out.push(`${name}: ${fg} on ${bg} is ${r.toFixed(2)}, needs ${min}`);
  }
  return out;
}
module.exports = { palettes, contrast, contrastFailures, kContrastPairs, kRoles };
