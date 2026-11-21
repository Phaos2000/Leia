#!/usr/bin/env node
// Offline decoder for one MPK2-series preset (no MIDI access, reads files only).
// Accepts a single-preset SysEx dump (.syx, starts F0 47) or a raw 1,546-byte
// preset record taken from the firmware image (starts with the 8-char name).
// Field layout from github.com/dobemad/MPK249 (mpk2_preset.py, reverse engineered on
// an MPK249); SysEx offset = record offset + 8. Usage:
//   node mpk2_preset_decode.js FILE [OTHER_FILE]   (two files: print only differences)
'use strict';
const fs = require('fs');

const COLOURS = ['Off', 'Red', 'Orange', 'Amber', 'Yellow', 'Green', 'Green_Blue', 'Aqua', 'Light_Blue',
  'Blue', 'Purple', 'Pink', 'Hot_Pink', 'Pastel_Purple', 'Pastel_Green', 'Pastel_Pink', 'Grey'];
const NOTES = ['C', 'C#', 'D', 'D#', 'E', 'F', 'F#', 'G', 'G#', 'A', 'A#', 'B'];
const note = (n) => `${NOTES[n % 12]}${Math.floor(n / 12) - 1}(${n})`;
const chan = (c) => (c === 0 ? 'Common' : c <= 16 ? `USB A${c}` : c <= 32 ? `USB B${c - 16}` : `?${c}`);
const colour = (c) => COLOURS[c] || `?${c}`;

function load(path) {
  const b = fs.readFileSync(path);
  if (b[0] === 0xF0 && b[1] === 0x47) {
    const models = { 0x23: 'MPK225', 0x24: 'MPK249', 0x25: 'MPK261' };
    return { at: (o) => b[o + 8], model: models[b[3]] || `?${b[3]}`, slot: `byte 7 = ${b[7]}`, len: b.length, kind: 'SysEx dump' };
  }
  return { at: (o) => b[o], model: '(firmware record)', slot: '-', len: b.length, kind: 'raw record' };
}

function decode(p) {
  const out = [];
  const add = (k, v) => out.push([k, v]);
  let name = ''; for (let i = 0; i < 8; i++) name += String.fromCharCode(p.at(i));
  add('name', JSON.stringify(name));
  for (let i = 0; i < 64; i++) { // pads: 0x35 + i*11 in the record
    const o = 0x35 + i * 11, t = p.at(o);
    const what = t === 1 ? `ProgChange ${p.at(o + 2)}` : t === 2 ? `ProgBank ${p.at(o + 6)} msb ${p.at(o + 7)} lsb ${p.at(o + 8)}` : `Note ${note(p.at(o + 2))}`;
    add(`pad ${String(i + 1).padStart(2)}`, `${what}  ch ${chan(p.at(o + 1))}  ${p.at(o + 4) ? 'Toggle' : 'Momentary'}  aftertouch ${['Off', 'Channel', 'Poly'][p.at(o + 5)] || p.at(o + 5)}  din ${p.at(o + 3) ? 'On' : 'Off'}  light off=${colour(p.at(o + 9))} on=${colour(p.at(o + 10))}`);
  }
  for (let i = 0; i < 24; i++) { // knobs: 0x2F5 + i*9
    const o = 0x2F5 + i * 9;
    const type = ['CC', 'Aftertouch', 'IncDec1', 'IncDec2'][p.at(o)] || `?${p.at(o)}`;
    add(`knob ${String(i + 1).padStart(2)}`, `${type} ${p.at(o + 2)}  ch ${chan(p.at(o + 1))}  range ${p.at(o + 3)}-${p.at(o + 4)}  din ${p.at(o + 5) ? 'On' : 'Off'}`);
  }
  for (let i = 0; i < 24; i++) { // faders: 0x3CD + i*6 (the MPK225 has none; kept for completeness)
    const o = 0x3CD + i * 6;
    add(`fader ${String(i + 1).padStart(2)}`, `${p.at(o) === 1 ? 'Aftertouch' : 'CC'} ${p.at(o + 2)}  ch ${chan(p.at(o + 1))}  range ${p.at(o + 3)}-${p.at(o + 4)}`);
  }
  const ctl = (base, label, n) => {
    for (let i = 0; i < n; i++) {
      const o = base + i * 13, t = p.at(o);
      const what = t === 0 ? `CC ${p.at(o + 2)}${p.at(o + 5) ? ' inverted' : ''}` : t === 1 ? `Note ${note(p.at(o + 8))} vel ${p.at(o + 9)}`
        : t === 2 ? `ProgChange ${p.at(o + 2)}` : t === 3 ? `ProgBank ${p.at(o + 4)}` : t === 4 ? `Keystroke ${p.at(o + 11)}/${p.at(o + 12)}` : `?${t}`;
      add(`${label} ${String(i + 1).padStart(2)}`, `${what}  ch ${chan(p.at(o + 1))}  ${p.at(o + 3) ? 'Toggle' : 'Momentary'}`);
    }
  };
  ctl(0x45D, 'switch', 24);
  ctl(0x595, 'daw', 5);
  return out;
}

const [a, b] = process.argv.slice(2);
if (!a) { console.error('usage: node mpk2_preset_decode.js FILE [OTHER_FILE]'); process.exit(2); }
const pa = load(a), da = decode(pa);
console.log(`${a}: ${pa.kind}, ${pa.len} bytes, model ${pa.model}, ${pa.slot}`);
if (!b) { for (const [k, v] of da) console.log(`${k.padEnd(10)} ${v}`); process.exit(0); }
const pb = load(b), db = decode(pb);
console.log(`${b}: ${pb.kind}, ${pb.len} bytes, model ${pb.model}, ${pb.slot}`);
let n = 0;
for (let i = 0; i < da.length; i++) if (da[i][1] !== db[i][1]) { n++; console.log(`${da[i][0].padEnd(10)} ${da[i][1]}\n${''.padEnd(10)} -> ${db[i][1]}`); }
console.log(`${n} decoded fields differ.`);
