#!/usr/bin/env node
// `make dead-code`: functions the tree defines and nothing calls. Reads the objects of a build
// (nm): every function an object defines (T) that no object asks for (U) and whose name the
// tracked sources spell no more than twice (its declaration and its definition) is listed with the
// file that defines it. A function called only inside its own file shows up as a U nowhere, so the
// word count is what keeps it off the list. Report-only by default (precheck prints it); --strict
// exits 1 when anything is listed. C functions (a vendored library's API) are left out.
//
//   node tools/dead-code.mjs [build/debug] [--strict] [--under=engine/,kits/] [--json]
//
// A name listed that IS used (a callback taken by address in another spelling, a symbol looked up
// at run time): give it a third mention where it is used, or list it in KEEP below with why.
//
// ge:summary make dead-code: functions defined in the build's objects and never called or named
// ge:keywords dead-code unused functions never-called nm symbols report precheck refine
// ge:skill write-code
import { execFileSync } from 'node:child_process';
import { readFileSync, existsSync } from 'node:fs';
import { join } from 'node:path';

const args = process.argv.slice(2);
const flag = (name) => args.find((a) => a.startsWith(`--${name}`));
const build = args.find((a) => !a.startsWith('--')) ?? 'build/debug';
const strict = Boolean(flag('strict'));
const json = Boolean(flag('json'));
const under = (flag('under')?.split('=')[1] ?? 'engine/,genres/,kits/,games/')
  .split(',')
  .filter(Boolean);

// Names that are used though nothing spells them a third time (looked up by name at run time).
// Or kept for an open roadmap row that will call them (named beside each).
const KEEP = new Set([
  'main',
  'update_effect', // M19d: a vehicle's force driving a spring through it
  'sim_throttle', // M19d: the throttle's role, tested on a simulated one
  'sim_pedals', // M19d: separate pedals, tested on simulated ones
  'clear_far_land', // engine/render: left to the render threads (M104, M105) mid-flight
  'bind_grass_shadows', // the same
  'read_fixed', // M61ai: a fixed-point number read back from text, for the rows that start on it (M61l)
]);

if (!existsSync(build)) {
  console.error(`dead-code: ${build} is not there: build first (make build), or name the build dir.`);
  process.exit(2);
}

// The objects of our own sources, by the source file each compiles (CMake's
// <dir>/CMakeFiles/<target>.dir/<source path>.o), tests and fetched dependencies left out.
const objects = execFileSync('find', [build, '-name', '*.o', '-path', '*CMakeFiles*'], {
  encoding: 'utf8',
  maxBuffer: 1 << 28,
})
  .split('\n')
  .filter(Boolean)
  .map((o) => {
    const m = o.match(/CMakeFiles\/[^/]+\.dir\/(.+)\.o$/);
    return m ? { object: o, source: m[1] } : null;
  })
  .filter((x) => x && under.some((u) => x.source.startsWith(u)));

// One nm over many objects at a time: "<object>: <addr> <type> <name>" or "<object>:  U <name>".
function nm(files) {
  const out = [];
  for (let i = 0; i < files.length; i += 400) {
    out.push(
      execFileSync('nm', ['-A', '-C', ...files.slice(i, i + 400)], {
        encoding: 'utf8',
        maxBuffer: 1 << 30,
      }),
    );
  }
  return out.join('\n');
}

const sourceOf = new Map(objects.map((o) => [o.object, o.source]));
const defined = new Map(); // full demangled name -> source
const asked = new Set();
for (const line of nm(objects.map((o) => o.object)).split('\n')) {
  const m = line.match(/^(.+?\.o):\s*(?:[0-9a-f]+)?\s+([A-Za-z])\s+(.+)$/);
  if (!m) continue;
  const [, obj, type, name] = m;
  if (type === 'U') asked.add(name);
  else if (type === 'T') defined.set(name, sourceOf.get(obj));
}

// The unqualified name of a demangled function: "ge::net::foo(int, char const*)" -> "foo".
function bare(full) {
  let s = full;
  let depth = 0;
  let cut = s.length;
  for (let i = s.length - 1; i >= 0; i--) {
    if (s[i] === ')') depth++;
    else if (s[i] === '(') {
      depth--;
      if (depth === 0) {
        cut = i;
        break;
      }
    }
  }
  s = s.slice(0, cut).replace(/<[^<>]*>/g, '').replace(/<[^<>]*>/g, '');
  const m = s.match(/([A-Za-z_~][A-Za-z0-9_]*)\s*$/);
  return m ? m[1] : '';
}

// Every word the tracked C++ spells, counted once a mention.
const files = execFileSync('git', ['ls-files', '*.cpp', '*.hpp', '*.h', '*.inl', '*.cmake'], {
  encoding: 'utf8',
  maxBuffer: 1 << 28,
})
  .split('\n')
  .filter(Boolean);
const count = new Map();
for (const f of files) {
  let text;
  try {
    text = readFileSync(f, 'utf8');
  } catch {
    continue;
  }
  for (const w of text.match(/[A-Za-z_][A-Za-z0-9_]*/g) ?? []) count.set(w, (count.get(w) ?? 0) + 1);
}

const found = [];
for (const [full, source] of defined) {
  // A name with no parameter list has C linkage: a vendored C library's API (cgltf, bzip2) or a
  // handler handed to the C runtime, neither ours to cut.
  if (asked.has(full) || !full.includes('(') || full.includes('operator')) continue;
  const name = bare(full);
  if (!name || KEEP.has(name) || name.startsWith('~')) continue;
  if ((count.get(name) ?? 0) <= 2) found.push({ source, name, symbol: full });
}
found.sort((a, b) => a.source.localeCompare(b.source) || a.name.localeCompare(b.name));

if (json) {
  console.log(JSON.stringify(found, null, 1));
} else {
  for (const f of found) console.log(`${join(f.source)}: ${f.name}  (${f.symbol})`);
  console.log(
    found.length
      ? `dead-code: ${found.length} functions defined and never called. Delete each with its ` +
          `declaration (and its test), or give it a caller. Skill: write-code.`
      : 'dead-code: nothing defined and never called.',
  );
}
process.exit(strict && found.length ? 1 : 0);
