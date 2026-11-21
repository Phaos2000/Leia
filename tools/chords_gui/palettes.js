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
module.exports = { palettes };
