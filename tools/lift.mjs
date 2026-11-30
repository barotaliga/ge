#!/usr/bin/env node
// THE LIFT GATE (`lift` skill): may this code move to that directory as it is, or only through a
// clean room? Reads the licence on each side (tools/clean-room.mjs's licenceOf: the nearest
// LICENSE.md naming GPL makes a directory GPL, everything else is MPL-2.0) and says which road
// the move takes:
//
//   direct      same licence, or MPL-2.0 code into a GPL directory, or permissive code anywhere:
//               move it (`git mv`, the `plugins` skill § Move code between homes), keeping every
//               third-party copyright line it carries
//   clean-room  GPL code into an MPL-2.0 directory, or code under a licence GPL-2.0-or-later cannot
//               take: never moved, never read by whoever writes the new code; a reader describes it,
//               an implementer writes our own from that, `tools/similarity.mjs` proves the distance
//   ask         a licence this gate does not know: stop and ask the person before anyone reads it
//
//   node tools/lift.mjs plan <from>... --to=<dir>         code in this tree
//   node tools/lift.mjs plan --from-licence=<spdx> --to=<dir>   code from outside (its SPDX id)
//   node tools/lift.mjs selftest
//
// Exit 0 for direct, 3 for clean-room, 4 for ask, 2 for a usage error.
//
// ge:summary Licence gate for moving code between directories: direct, clean room or ask, from
// ge:summary each side's LICENSE.md, with the copyright lines the code carries
// ge:keywords lift, licence, gpl, mpl, clean-room, move-code, relicense, taint, gate
// ge:skill lift
import { existsSync, readFileSync, readdirSync, statSync } from "node:fs";
import { join, relative, resolve } from "node:path";
import { licenceOf } from "./clean-room.mjs";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const GPL = /^GPL-[23]\.0-or-later$/;
const PERMISSIVE = new Set(["MIT", "BSD-2-Clause", "BSD-3-Clause", "Zlib", "ISC", "BSL-1.0", "Unlicense", "CC0-1.0", "0BSD", "Libpng", "curl"]);
// Licences GPL-2.0-or-later code can take whole, and MPL code cannot without a clean room.
const GPL_COMPATIBLE = new Set(["GPL-2.0-or-later", "LGPL-2.1-or-later", "LGPL-2.0-or-later"]);
// Licences the GPL side cannot take today (it is GPL-2.0-or-later until docs/goals/M66.md).
const NEVER = new Set(["GPL-2.0-only", "GPL-3.0-only", "GPL-3.0-or-later", "AGPL-3.0-only", "AGPL-3.0-or-later", "proprietary", "none"]);

export function road(from, to) {
  const toGpl = GPL.test(to);
  if (from === to) return { road: "direct", why: `both sides are ${to}` };
  if (from === "MPL-2.0") return toGpl
    ? { road: "direct", why: "MPL-2.0 code may join GPL code (MPL-2.0 § 3.3); in a GPL directory it is GPL from now on" }
    : { road: "direct", why: "both sides are MPL-2.0" };
  if (PERMISSIVE.has(from)) return { road: "direct", why: `${from} is permissive: keep its notice where its licence asks` };
  if (from === "Apache-2.0") return toGpl
    ? { road: "ask", why: "Apache-2.0 code cannot join GPL-2.0 code; only GPL-3.0 takes it: ask the person" }
    : { road: "direct", why: "Apache-2.0 is permissive for MPL-2.0 code: keep its NOTICE" };
  if (GPL_COMPATIBLE.has(from) || GPL.test(from)) return toGpl && GPL_COMPATIBLE.has(from)
    ? { road: "direct", why: `${from} code may live in a ${to} directory: keep its copyright lines` }
    : toGpl
      ? { road: "clean-room", why: `${from} is not a licence the ${to} side can take yet (docs/goals/M66.md)` }
      : { road: "clean-room", why: `${from} code may not enter MPL-2.0 code in any form: its behaviour crosses only as facts` };
  if (NEVER.has(from)) return { road: "clean-room", why: `${from} code may enter this tree only as facts written by a reader` };
  return { road: "ask", why: `"${from}" is not a licence this gate knows: ask the person before anyone reads the code` };
}

const EXT = /\.(c|h|cc|cpp|hpp|inc|inl|mjs|py|wgsl|cmake)$/i;
function files(p, acc = []) {
  const abs = resolve(ROOT, p);
  if (!existsSync(abs)) return acc;
  if (!statSync(abs).isDirectory()) return EXT.test(abs) ? (acc.push(abs), acc) : acc;
  for (const e of readdirSync(abs, { withFileTypes: true })) if (!e.name.startsWith(".")) files(join(abs, e.name), acc);
  return acc;
}
// The copyright lines a file carries beyond the project's own: a GPL file's origin (AGENTS.md §
// TWO LICENCES): a direct move keeps them, and they prove a clean room is owed.
function copyrights(list) {
  const out = [];
  for (const f of list) {
    const head = readFileSync(f, "utf8").split("\n").slice(0, 25);
    head.forEach((l, i) => { if (/copyright\s*(\(c\)|©)/i.test(l)) out.push(`${relative(ROOT, f)}:${i + 1}: ${l.replace(/^\s*(\/\/|#|\*)\s*/, "").trim()}`); });
  }
  return out;
}

function plan(args, paths) {
  if (!args.to) { console.error("lift plan: name the destination; next: node tools/lift.mjs plan <from> --to=<dir>"); return 2; }
  const to = licenceOf(resolve(ROOT, args.to)).side;
  const froms = args["from-licence"] ? [{ path: "(outside the tree)", side: args["from-licence"] }]
    : paths.map((p) => ({ path: p, side: licenceOf(resolve(ROOT, p)).side }));
  if (!froms.length) { console.error("lift plan: name what moves; next: node tools/lift.mjs plan <from>... --to=<dir>, or --from-licence=<spdx>"); return 2; }
  const roads = froms.map((f) => ({ ...f, ...road(f.side, to) }));
  const worst = roads.some((r) => r.road === "ask") ? "ask" : roads.some((r) => r.road === "clean-room") ? "clean-room" : "direct";
  for (const r of roads) console.log(`${r.road.padEnd(10)} ${r.path} (${r.side}) -> ${args.to} (${to}): ${r.why}`);
  const marks = args["from-licence"] ? [] : copyrights(paths.flatMap((p) => files(p)));
  for (const m of marks) console.log(`copyright  ${m}`);
  if (worst === "direct")
    console.log(`lift: DIRECT. next: git mv and the plugins skill's § Move code between homes; keep ${marks.length ? "the copyright lines above" : "any copyright line"} in each file`);
  else if (worst === "clean-room")
    console.log("lift: CLEAN ROOM. next: do not open the source files above (not cat, grep, diff, git log -p, or its tests); " +
      "follow the lift skill's § The clean-room lift: a reader thread describes them, you write our own, and " +
      "`node tools/similarity.mjs compare --source=<from> --ours=<new files>` must PASS before the PR is ready");
  else console.log("lift: ASK. next: ask the person what licence the code is under, before anyone reads it");
  return { direct: 0, "clean-room": 3, ask: 4 }[worst];
}

function selftest() {
  const cases = [
    ["MPL-2.0", "MPL-2.0", "direct"], ["MPL-2.0", "GPL-2.0-or-later", "direct"],
    ["GPL-2.0-or-later", "GPL-2.0-or-later", "direct"], ["GPL-2.0-or-later", "MPL-2.0", "clean-room"],
    ["GPL-3.0-or-later", "GPL-2.0-or-later", "clean-room"], ["GPL-2.0-only", "GPL-2.0-or-later", "clean-room"],
    ["LGPL-2.1-or-later", "GPL-2.0-or-later", "direct"], ["LGPL-2.1-or-later", "MPL-2.0", "clean-room"],
    ["MIT", "MPL-2.0", "direct"], ["Apache-2.0", "GPL-2.0-or-later", "ask"], ["proprietary", "GPL-2.0-or-later", "clean-room"],
    ["WTFPL-ish", "MPL-2.0", "ask"],
  ];
  let ok = true;
  for (const [f, t, want] of cases) {
    const got = road(f, t).road;
    if (got !== want) { console.error(`lift selftest: ${f} -> ${t} is ${got}, want ${want}`); ok = false; }
  }
  if (licenceOf(join(ROOT, "plugins/shooter")).side === "MPL-2.0" || licenceOf(join(ROOT, "engine/core")).side !== "MPL-2.0") {
    console.error("lift selftest: the tree's licence line moved (plugins/shooter should be GPL, engine/core MPL-2.0); next: update the selftest with the line");
    ok = false;
  }
  if (ok) console.log("lift selftest: ok");
  return ok;
}

if (process.argv[1] && resolve(process.argv[1]) === resolve(new URL(import.meta.url).pathname)) {
  const [cmd, ...rest] = process.argv.slice(2);
  const args = Object.fromEntries(rest.filter((a) => a.startsWith("--")).map((a) => { const m = a.match(/^--([\w-]+)(?:=(.*))?$/); return [m[1], m[2] ?? ""]; }));
  const paths = rest.filter((a) => !a.startsWith("--"));
  if (cmd === "plan") process.exit(plan(args, paths));
  if (cmd === "selftest") process.exit(selftest() ? 0 : 1);
  console.error("lift: unknown command; next: node tools/lift.mjs plan <from>... --to=<dir> (or selftest)");
  process.exit(2);
}
