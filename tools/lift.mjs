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
//   node tools/lift.mjs read <spdx> --source=<name>      THIS SESSION READ SOURCE UNDER <spdx>
//   node tools/lift.mjs read none                        THIS SESSION HAS SEEN NO LINE OF GPL SOURCE
//   node tools/lift.mjs check [--base=<ref>]                 the change writes only code of what it read
//   node tools/lift.mjs selftest
//
// A session that reads GPL source may write code only under that same licence: GPL-2.0-or-later
// source for the GPL-2.0-or-later directories, GPL-3.0-or-later source for GPL-3.0-or-later ones,
// and nothing on the MPL-2.0 side. One direction is open: this repository's OWN GPL-2.0-or-later code
// (recorded as `--source=ge`) may be read for GPL-3.0-or-later code, which is built on it ("or later";
// the owner's decision of 2026-12-27). An original project's GPL-2.0 source is not covered. `read` records it in the checkout (.cache/lift/read.json, never
// committed: a new checkout is a new session); `check` (in `make precheck`) fails every changed
// code file whose licence is not the one this session read: after reading GPL code, nothing is
// implemented outside the GPL modules of that licence. Prose (docs, skills, Markdown) and the
// build's file lists are not implementations and pass; prose carries facts in our own words only.
//
// Each `read` is also the session's own statement of what it has read (.cache/lift/said.json, by
// session id): where no transcript shows it, `licence-guard.mjs sweep` stops precheck until there is
// one. `read none` is that statement for a session that has seen none; a session that has recorded
// a read cannot make it, and a read recorded later takes it back.
//
// plan exits 0 for direct, 3 for clean-room, 4 for ask; check exits 1 on a write outside the
// licence read; every command exits 2 on a usage error.
//
// ge:summary Licence gate for moving code between directories: direct, clean room or ask, from
// ge:summary each side's LICENSE.md, with the copyright lines the code carries
// ge:keywords lift, licence, gpl, mpl, clean-room, move-code, relicense, taint, gate
// ge:skill lift
import { execFileSync } from "node:child_process";
import { existsSync, mkdirSync, readFileSync, readdirSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, relative, resolve } from "node:path";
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
// THREE LICENCE TIERS): a direct move keeps them, and they prove a clean room is owed.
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

// ---- the session's reads: GPL source read here binds what this checkout may write -------------
// GE_LIFT_READS moves it (a test's own record); tools/licence-guard.mjs (the read hook, the
// transcript sweep) writes the same file through addReads.
const READ_FILE = process.env.GE_LIFT_READS || join(ROOT, ".cache/lift/read.json");
export const reads = () => (existsSync(READ_FILE) ? JSON.parse(readFileSync(READ_FILE, "utf8")).reads : []);
// Adds reads ({ licence, source, ... }) to the record, one entry per licence and source.
export function addReads(entries) {
  const list = reads().filter((r) => !entries.some((e) => e.licence === r.licence && e.source === r.source));
  for (const e of entries) list.push({ ...e, at: new Date().toISOString() });
  setReads(list);
  const mine = saidBy(sessionId());
  if (mine?.none) say(sessionId(), null); // a read takes `read none` back
  return list;
}
// Replaces the record (the sweep drops reads that turned out not to be GPL source).
export function setReads(list) {
  mkdirSync(dirname(READ_FILE), { recursive: true });
  writeFileSync(READ_FILE, JSON.stringify({ reads: list }, null, 1) + "\n");
}
// WHAT EACH SESSION SAID IT READ, by session id: { at, none: true } or { at, reads: [{ licence,
// source }] }. Kept apart from the reads: those bind the checkout whoever made them, a statement
// speaks for one session only, so a restart or another thread in the checkout makes its own.
const SAID_FILE = join(dirname(READ_FILE), "said.json");
export const sessionId = () => process.env.CLAUDE_CODE_SESSION_ID || "";
const said = () => (existsSync(SAID_FILE) ? JSON.parse(readFileSync(SAID_FILE, "utf8")) : {});
export const saidBy = (id) => (id ? said()[id] ?? null : null);
function say(id, what) {
  if (!id) return;
  const all = said();
  if (what) all[id] = { at: new Date().toISOString(), ...what };
  else delete all[id];
  mkdirSync(dirname(SAID_FILE), { recursive: true });
  writeFileSync(SAID_FILE, JSON.stringify(all, null, 1) + "\n");
}
// The code files a change writes: not prose, which carries facts in our words.
// The build's lists (CMakeLists.txt, .cmake) only name files and implement nothing, so they pass.
const CODE = /\.(c|h|cc|cpp|hpp|inc|inl|mjs|js|py|wgsl|sh|qc)$/;
// What a session read, as `mayWrite` takes it: the licences, this repository's own GPL-2.0-or-later
// code apart (`OWN`: said as `--source=ge`, never by a hook, which records other trees only).
export const OWN = "our own GPL-2.0-or-later";
export const sidesOf = (list) => [...new Set(list.map((r) =>
  r.licence === "GPL-2.0-or-later" && r.source === "ge" && r.via === "lift read" ? OWN : r.licence))];
export function mayWrite(read, fileSide) {
  // The same licence as every source this session read; our own GPL-2.0-or-later code also allows
  // GPL-3.0-or-later code, and nothing else crosses.
  return read.every((r) => r === fileSide || r === OWN && /^GPL-[23]\.0-or-later$/.test(fileSide));
}
// Where a session that read `sides` may write code, in words.
export function writable(sides) {
  const to = ["GPL-2.0-or-later", "GPL-3.0-or-later"].filter((s) => mayWrite(sides, s));
  return to.length ? `${to.join(" and ")} directories` : "no directory (use another session)";
}
function recordRead(args, paths) {
  const spdx = paths[0], id = sessionId();
  if (spdx === "none") return recordNone(id);
  if (!spdx || !args.source) {
    console.error("lift read: name the licence and the source; next: node tools/lift.mjs read GPL-2.0-or-later --source=<project>, or node tools/lift.mjs read none when this session has seen no line of GPL source");
    return 2;
  }
  if (!GPL.test(spdx) && !GPL_COMPATIBLE.has(spdx) && !NEVER.has(spdx)) {
    console.log(`lift read: ${spdx} binds nothing (permissive); keep its notice where its licence asks. When precheck asks what this session read and it has seen no line of GPL source: node tools/lift.mjs read none`);
    return 0;
  }
  const list = addReads([{ licence: spdx, source: args.source, via: "lift read", session: id }]);
  say(id, { reads: [...(saidBy(id)?.reads ?? []).filter((r) => r.licence !== spdx || r.source !== args.source), { licence: spdx, source: args.source }] });
  const sides = sidesOf(list);
  console.log(`lift read: this checkout read ${sides.join(" and ")} source; it may write code only in ${writable(sides)}`);
  return 0;
}
function recordNone(id) {
  if (!id) {
    console.error("lift read none: no session id (CLAUDE_CODE_SESSION_ID), so nobody is making this statement; next: run it from the agent session it speaks for (a person's own terminal needs none)");
    return 2;
  }
  const mine = reads().filter((r) => r.session === id);
  if (mine.length) {
    console.error(`lift read none: refused: this session has a read on record: ${mine.map((r) => `${r.source} (${r.licence}${r.path ? `, ${r.path}` : ""}, by ${r.via})`).join(", ")}; next: change code only under that licence, and leave the rest to a session that has not read it (lift skill § 0)`);
    return 1;
  }
  say(id, { none: true });
  const others = [...new Set(reads().map((r) => r.licence))];
  console.log("lift read: this session says that it has seen no line of GPL source. If it sees one later, record that first: node tools/lift.mjs read <spdx> --source=<project>" +
    (others.length ? `. An earlier session's read of ${others.join(" and ")} source in this checkout still binds it (.cache/lift/read.json)` : ""));
  return 0;
}
function check(args) {
  const list = reads();
  if (!list.length) { console.log("lift check: no GPL source on record for this checkout (by lift read, the read hook or the transcript sweep)"); return 0; }
  const sides = sidesOf(list);
  const base = args.base ?? "origin/main";
  let mb = "HEAD";
  try { mb = execFileSync("git", ["merge-base", base, "HEAD"], { cwd: ROOT, encoding: "utf8" }).trim(); } catch {}
  const changed = execFileSync("git", ["diff", "--name-only", mb], { cwd: ROOT, encoding: "utf8" }).split("\n")
    .concat(execFileSync("git", ["ls-files", "--others", "--exclude-standard"], { cwd: ROOT, encoding: "utf8" }).split("\n"))
    .filter((f) => f && CODE.test(f));
  const bad = changed.filter((f) => !mayWrite(sides, licenceOf(join(ROOT, f)).side));
  const what = list.map((r) => `${r.source}${r.path ? ` (${r.path}, by ${r.via})` : ""}`).join(", ");
  if (bad.length) console.error(`lift check: this checkout read ${sides.join(" and ")} source: ${what}`);
  for (const f of bad)
    console.error(`lift check: ${f} is ${licenceOf(join(ROOT, f)).side} code, but this checkout read ${sides.join(" and ")} source; next: revert it here and write it in a session that has not read that source (lift skill § One licence per session)`);
  if (!bad.length) console.log(`lift check: ok (${changed.length} code files, each one a session that read ${sides.join(" and ")} source may write)`);
  return bad.length ? 1 : 0;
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
  for (const [read, side, want] of [[[], "MPL-2.0", true], [["GPL-2.0-or-later"], "GPL-2.0-or-later", true],
    [["GPL-2.0-or-later"], "MPL-2.0", false], [["GPL-3.0-or-later"], "GPL-2.0-or-later", false],
    [["GPL-3.0-or-later"], "GPL-3.0-or-later", true], [["GPL-2.0-or-later", "GPL-3.0-or-later"], "GPL-3.0-or-later", false],
    [["GPL-2.0-or-later"], "GPL-3.0-or-later", false], [["GPL-3.0-or-later"], "MPL-2.0", false],
    // our own GPL-2.0-or-later code: up to GPL-3.0, never to MPL, and it opens nothing for the rest
    [[OWN], "GPL-3.0-or-later", true], [[OWN], "GPL-2.0-or-later", true], [[OWN], "MPL-2.0", false],
    [[OWN, "GPL-3.0-or-later"], "GPL-3.0-or-later", true], [[OWN, "GPL-3.0-or-later"], "GPL-2.0-or-later", false],
    [[OWN, "GPL-3.0-or-later"], "MPL-2.0", false], [[OWN, "GPL-2.0-or-later"], "GPL-3.0-or-later", false]]) {
    if (mayWrite(read, side) !== want) { console.error(`lift selftest: after reading ${read.join("+") || "nothing"}, writing ${side} is ${!want}, want ${want}`); ok = false; }
  }
  // Only the session's own `--source=ge` is our code: an original's source, or a tree a hook names, is not.
  for (const [r, want] of [[{ licence: "GPL-2.0-or-later", source: "ge", via: "lift read" }, OWN],
    [{ licence: "GPL-2.0-or-later", source: "ge", via: "hook" }, "GPL-2.0-or-later"],
    [{ licence: "GPL-2.0-or-later", source: "classic", via: "lift read" }, "GPL-2.0-or-later"],
    [{ licence: "GPL-3.0-or-later", source: "ge", via: "lift read" }, "GPL-3.0-or-later"]]) {
    if (sidesOf([r])[0] !== want) { console.error(`lift selftest: ${r.source} (${r.licence}, by ${r.via}) counts as ${sidesOf([r])[0]}, want ${want}`); ok = false; }
  }
  if (licenceOf(join(ROOT, "genres/shooter")).side === "MPL-2.0" || licenceOf(join(ROOT, "engine/core")).side !== "MPL-2.0") {
    console.error("lift selftest: the tree's licence line moved (genres/shooter should be GPL, engine/core MPL-2.0); next: update the selftest with the line");
    ok = false;
  }
  // A game module's tests take the module's own tier (tests/<module>_*.cpp), a GPL-3.0 module's too.
  for (const m of ["games/shooters_edge/q3", "games/shooters_edge/rtcw"]) {
    if (!existsSync(join(ROOT, m, "LICENSE.md"))) continue;
    const want = licenceOf(join(ROOT, m, "LICENSE.md")).side;
    const got = licenceOf(join(ROOT, "tests", `${m.split("/").pop()}_example_test.cpp`)).side;
    if (got !== want) { console.error(`lift selftest: tests/${m.split("/").pop()}_*.cpp is ${got}, want ${want} (its module's LICENSE.md); next: fix gplDirs in tools/clean-room.mjs`); ok = false; }
  }
  if (ok) console.log("lift selftest: ok");
  return ok;
}

if (process.argv[1] && resolve(process.argv[1]) === resolve(new URL(import.meta.url).pathname)) {
  const [cmd, ...rest] = process.argv.slice(2);
  const args = Object.fromEntries(rest.filter((a) => a.startsWith("--")).map((a) => { const m = a.match(/^--([\w-]+)(?:=(.*))?$/); return [m[1], m[2] ?? ""]; }));
  const paths = rest.filter((a) => !a.startsWith("--"));
  if (cmd === "plan") process.exit(plan(args, paths));
  if (cmd === "read") process.exit(recordRead(args, paths));
  if (cmd === "check") process.exit(check(args));
  if (cmd === "selftest") process.exit(selftest() ? 0 : 1);
  console.error("lift: unknown command; next: node tools/lift.mjs plan <from>... --to=<dir> (or read, check, selftest)");
  process.exit(2);
}
