// Checks that every PNG of the Chords window uses only its own theme's 16 colours.
//   node tools/chords_gui/check_palette.js [folder or file ...]   (default: design/chords-gui/mockups)
// Files with "-dark" in the name may use only kPaletteDark, "-light" only kPaletteLight (both read from
// include/ChordsGui.h). Any other PNG (the contact sheet, icon previews) may use both palettes and nothing else.
// Fully transparent pixels are ignored. Exit code 1 on any stray colour, or when a palette fails the
// contrast check (palettes.js kContrastPairs: text 4.5, lamps 3).
// The pop-up menus (MENU, PRESET, tray) are drawn by Leia itself, so their pictures are checked like the rest.
"use strict";
const fs = require("fs");
const path = require("path");
const { readPng } = require("./pngio");
const { palettes, contrastFailures } = require("./palettes");

const pal = palettes();
// First the palettes themselves: text and lamps must stand out from what they are drawn on.
const weak = [...contrastFailures(pal.dark, "dark"), ...contrastFailures(pal.light, "light")];
for (const line of weak) console.log(`FAIL contrast ${line}`);
if (!weak.length) console.log("contrast check passed: both palettes");
const hex = (v) => "#" + v.toString(16).padStart(6, "0");
const root = path.resolve(__dirname, "..", "..");
const args = process.argv.slice(2);
const targets = args.length ? args : [path.join(root, "design", "chords-gui", "mockups")];

const files = [];
for (const t of targets) {
  if (!fs.existsSync(t)) { console.error(`not found: ${t}`); process.exit(1); }
  if (fs.statSync(t).isDirectory())
    for (const f of fs.readdirSync(t).sort()) { if (f.toLowerCase().endsWith(".png")) files.push(path.join(t, f)); }
  else files.push(t);
}
if (!files.length) { console.error("no PNG files to check"); process.exit(1); }

let bad = 0;
for (const f of files) {
  const name = path.basename(f).toLowerCase();
  const theme = name.includes("-dark") ? "dark" : name.includes("-light") ? "light" : "both";
  const allowed = new Set(theme === "both" ? [...pal.dark, ...pal.light] : pal[theme]);
  // Live app views can enable the optional colour-coded controls and pin accents.
  // Keep ordinary mockup checks limited to the original 16-role palette.
  if (/^(?:chords-live|sketch-(?:drag|lift)-[0-2])-(dark|light)\.png$/.test(name)) {
    const src = fs.readFileSync(path.join(root, "include", "ChordsGui.h"), "utf8");
    const key = theme === "dark" ? "dark" : "lit";
    const match = src.match(new RegExp("const uint32_t " + key + "\\[\\]\\s*=\\s*\\{([^}]*)\\}"));
    if (!match) throw new Error("Extended live palette not found: " + key);
    const extra = [...match[1].matchAll(/0x([0-9a-fA-F]{6})/g)].map(m => parseInt(m[1], 16));
    const count = src.match(/kPaletteCount\s*=\s*(\d+)/);
    if (!count || extra.length !== Number(count[1]) - 16) throw new Error("Extended palette count mismatch");
    for (const value of extra) allowed.add(value);
  }
  const { w, h, rgba } = readPng(fs.readFileSync(f));
  const stray = new Map();
  const used = new Set();
  for (let i = 0; i < w * h; ++i) {
    if (rgba[i * 4 + 3] === 0) continue;
    const v = (rgba[i * 4] << 16) | (rgba[i * 4 + 1] << 8) | rgba[i * 4 + 2];
    used.add(v);
    if (!allowed.has(v)) stray.set(v, (stray.get(v) || 0) + 1);
  }
  if (stray.size) {
    ++bad;
    const list = [...stray].slice(0, 8).map(([v, n]) => `${hex(v)} x${n}`).join(", ");
    console.log(`FAIL ${path.basename(f)} (${theme}): ${stray.size} colour(s) outside the palette: ${list}`);
  } else {
    console.log(`ok   ${path.basename(f)} (${theme}, ${used.size} colours)`);
  }
}
console.log(bad ? `${bad} file(s) use colours outside their palette` : `palette check passed: ${files.length} file(s)`);
process.exit(bad || weak.length ? 1 : 0);
