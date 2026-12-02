// Copyright (C) 2026 the gameengine2 authors (GPL-2.0-or-later)
//
// THE VIEWS OF THE LOOK CHECK (shots.sh; a working-area tool, porting/README.md): for every map
// in a folder's packs, the first few places a player starts at, printed one a line as
//
//   <name> <map> <x> <y> <z> <pitch> <yaw>
//
// where <name> is <map>-<n>. A start is an `info_player_deathmatch` (or, in a map with none,
// an `info_player_start`); its origin is where the player stands, its `angle` the way he looks.
//
//   node scenes.mjs <folder of .pk3 packs> [<views a map, default 2>] [<map,map,...>]
//
// Packs are read in name order and a map in a later pack replaces the same map in an earlier
// one, as the game's search does.
//
// ge:summary Lists each Quake III map's first player starts as views for the look check
// ge:keywords parity look pixel-match views player-start pk3 entities working-area
// ge:skill brush
import { readdirSync, readFileSync } from 'node:fs';
import { join } from 'node:path';
import { inflateRawSync } from 'node:zlib';

const [dir, perMapArg, onlyArg] = process.argv.slice(2);
if (!dir) {
  console.error('scenes: usage: node scenes.mjs <folder of .pk3 packs> [<views a map>] [<map,...>]; next: pass the folder');
  process.exit(2);
}
const perMap = Number(perMapArg || 2);
const only = onlyArg ? new Set(onlyArg.split(',')) : null;

// A zip's files by name: the central directory walked from its end record.
function zipEntries(bytes) {
  let end = bytes.length - 22;
  while (end >= 0 && bytes.readUInt32LE(end) !== 0x06054b50) --end;
  if (end < 0) return new Map();
  const count = bytes.readUInt16LE(end + 10);
  let at = bytes.readUInt32LE(end + 16);
  const out = new Map();
  for (let i = 0; i < count && bytes.readUInt32LE(at) === 0x02014b50; ++i) {
    const method = bytes.readUInt16LE(at + 10);
    const packed = bytes.readUInt32LE(at + 20);
    const nameLen = bytes.readUInt16LE(at + 28);
    const skip = bytes.readUInt16LE(at + 30) + bytes.readUInt16LE(at + 32);
    const local = bytes.readUInt32LE(at + 42);
    const name = bytes.toString('latin1', at + 46, at + 46 + nameLen).toLowerCase();
    out.set(name, { method, packed, local });
    at += 46 + nameLen + skip;
  }
  return out;
}
function zipFile(bytes, e) {
  const start = e.local + 30 + bytes.readUInt16LE(e.local + 26) + bytes.readUInt16LE(e.local + 28);
  const raw = bytes.subarray(start, start + e.packed);
  return e.method === 0 ? raw : inflateRawSync(raw);
}

const maps = new Map(); // name -> bsp bytes, a later pack over an earlier
for (const pack of readdirSync(dir).filter((f) => f.toLowerCase().endsWith('.pk3')).sort()) {
  const bytes = readFileSync(join(dir, pack));
  for (const [name, e] of zipEntries(bytes)) {
    const m = /^maps\/([^/]+)\.bsp$/.exec(name);
    if (m && (!only || only.has(m[1]))) maps.set(m[1], zipFile(bytes, e));
  }
}

// The entity text's blocks as key/value maps.
function entities(bsp) {
  const off = bsp.readUInt32LE(8), len = bsp.readUInt32LE(12);
  const text = bsp.toString('latin1', off, off + len);
  const out = [];
  for (const block of text.split('}')) {
    const e = {};
    for (const m of block.matchAll(/"([^"]*)"\s+"([^"]*)"/g)) e[m[1]] = m[2];
    if (e.classname) out.push(e);
  }
  return out;
}

for (const name of [...maps.keys()].sort()) {
  const ents = entities(maps.get(name));
  let starts = ents.filter((e) => e.classname === 'info_player_deathmatch' && e.origin);
  if (starts.length === 0) starts = ents.filter((e) => e.classname === 'info_player_start' && e.origin);
  starts.slice(0, perMap).forEach((e, i) => {
    const [x, y, z] = e.origin.split(/\s+/).map(Number);
    console.log(`${name}-${i + 1} ${name} ${x} ${y} ${z} 0 ${Number(e.angle || 0)}`);
  });
}
