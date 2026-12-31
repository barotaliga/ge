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
//   node tools/lift.mjs seen --source=ge                 THIS SESSION SAW ONLY STRAY LINES OF OUR OWN GPL CODE
//   node tools/lift.mjs correct [<spdx>] --source=ge --reason="<why>"   its `read --source=ge` was stray lines only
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
// STRAY LINES of this repository's own GPL code (in a search's results, a test's or a build's
// messages) are not a read (the owner's decision of 2026-12-27): `seen --source=ge` says them and
// binds nothing. Opening or changing one of our GPL files is a read, and so is any line of an original's source.
// `correct` turns this session's own `read --source=ge` into `seen` when it was stray lines only: the
// entry and the reason stay in the record (`corrected`), and every check prints them. It works on
// no other source, on no other session's entry and on nothing the hook or the sweep recorded. An
// entry the tool's first version made names no session: whoever made it adds `--mine`, and the record
// keeps that the session was unknown and which one claimed it. Which files count as read, and the
// owner's word on named sessions: the skill's § 0.
//
// plan exits 0 for direct, 3 for clean-room, 4 for ask; check exits 1 on a write outside the
// licence read; every command exits 2 on a usage error.
//
// ge:summary Licence gate for moving code between directories: direct, clean room or ask, from
// ge:summary each side's LICENSE.md, with the copyright lines the code carries
// ge:keywords lift, licence, gpl, mpl, clean-room, move-code, relicense, taint, gate
// ge:keywords stray-lines, seen, correct
// ge:skill lift
import { execFileSync } from "node:child_process";
import { existsSync, mkdirSync, readFileSync, readdirSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, relative, resolve } from "node:path";
import { licenceOf } from "./clean-room.mjs";
import { fenceOff, fenceOn, hiddenFiles, warning } from "./licence-fence.mjs";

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
const record = () => (existsSync(READ_FILE) ? JSON.parse(readFileSync(READ_FILE, "utf8")) : {});
export const reads = () => record().reads ?? [];
// Entries taken back by `lift.mjs correct`, each with its reason: kept to be seen, binding nothing.
export const corrected = () => record().corrected ?? [];
// Adds reads ({ licence, source, via, session, ... }) to the record: one entry per licence, source,
// session and way in, so no session's word replaces another's entry or one the hook made.
export function addReads(entries) {
  const same = (a, b) => ["licence", "source", "via", "session"].every((k) => a[k] === b[k]);
  const list = reads().filter((r) => !entries.some((e) => same(e, r)));
  for (const e of entries) list.push({ ...e, at: new Date().toISOString() });
  setReads(list);
  const mine = saidBy(sessionId());
  if (mine?.none) say(sessionId(), null); // a read takes `read none` back
  return list;
}
// Replaces the reads (the sweep drops those that turned out not to be GPL source).
export function setReads(list, taken = corrected()) {
  mkdirSync(dirname(READ_FILE), { recursive: true });
  writeFileSync(READ_FILE, JSON.stringify({ reads: list, ...(taken.length ? { corrected: taken } : {}) }, null, 1) + "\n");
}
// WHAT EACH SESSION SAID IT READ, by session id: { at, none: true }, or { at, reads: [{ licence,
// source }], seen: ["ge"] } with either or both. Kept apart from the reads: those bind the checkout whoever made them, a statement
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
// That statement, and what was corrected, in the words a pull request repeats.
export function inWords(word) {
  if (word.none) return "no GPL source read";
  return [word.reads?.length ? `read ${word.reads.map((r) => `${r.source} (${r.licence})`).join(", ")}` : "no GPL source read",
    word.seen?.length ? "saw stray lines of our own GPL code (search results, test or build messages), which is not a read" : ""].filter(Boolean).join("; ");
}
export const correctedInWords = () => corrected().map((r) => `corrected: read ${r.source} (${r.licence}) does not count${r.session ? "" : " (its session unknown, claimed by the one that corrected it)"}: "${r.reason}"`).join("; ");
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
// A session's own word that it read this repository's own GPL code: the one kind it may correct.
export const ownRead = (r) => r.source === "ge" && r.via === "lift read";
export const STRAY_HINT = 'if the session that recorded ge only saw stray lines of our GPL files (search results, test or build messages), or the owner has decided that the few lines it changed do not count, it corrects its own entry: node tools/lift.mjs correct --source=ge --reason="<why>"';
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
  say(id, { ...(saidBy(id)?.seen ? { seen: saidBy(id).seen } : {}), reads: [...(saidBy(id)?.reads ?? []).filter((r) => r.licence !== spdx || r.source !== args.source), { licence: spdx, source: args.source }] });
  const sides = sidesOf(list);
  console.log(`lift read: this checkout read ${sides.join(" and ")} source; it may write code only in ${writable(sides)}`);
  fenceFor(sides);
  return 0;
}
// The GPL-3.0 directories are fenced from searches unless this checkout read GPL-3.0 source
// (tools/licence-fence.mjs).
function fenceFor(sides) {
  if (sides.some((s) => s.startsWith("GPL-3.0"))) {
    fenceOff();
    console.log("lift read: searches with grep reach the GPL-3.0 directories again; rg does when the command names one (rg <word> games/<game>/<module>)");
  } else {
    fenceOn();
    if (warning()) console.log(`lift read: ${warning()}`);
  }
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
  if (saidBy(id)?.seen) {
    console.error("lift read none: refused: this session has said that it saw stray lines of our own GPL code; next: nothing, that statement stands and binds nothing");
    return 1;
  }
  say(id, { none: true });
  const others = [...new Set(reads().map((r) => r.licence))];
  console.log("lift read: this session says that it has seen no line of GPL source. If it sees one later, record that first: node tools/lift.mjs read <spdx> --source=<project>" +
    (others.length ? `. An earlier session's read of ${others.join(" and ")} source in this checkout still binds it (.cache/lift/read.json)` : ""));
  return 0;
}
// Only our own code has stray lines: a line of anyone else's GPL source is a read.
function onlyOwn(cmd, id, args) {
  if (!id) {
    console.error(`lift ${cmd}: no session id (CLAUDE_CODE_SESSION_ID), so nobody is making this statement; next: run it from the agent session it speaks for`);
    return 2;
  }
  if (args.source === "ge") return 0;
  console.error(`lift ${cmd}: refused: only this repository's own GPL code (--source=ge) can be seen without being read; any line of ${args.source || "an original's source"} is a read; next: node tools/lift.mjs read <spdx> --source=<project>`);
  return args.source ? 1 : 2;
}
const NOT_STRAY = "Opening or changing one of our GPL files is a read, unless the owner decided otherwise for this session by name: record that with node tools/lift.mjs read <spdx> --source=ge";
function recordSeen(args) {
  const id = sessionId(), no = onlyOwn("seen", id, args);
  if (no) return no;
  const word = saidBy(id);
  say(id, { ...(word?.reads?.length ? { reads: word.reads } : {}), seen: ["ge"] });
  const own = reads().some((r) => r.session === id && ownRead(r));
  console.log(`lift seen: this session: ${inWords(saidBy(id))}. Stray lines bind nothing. ${NOT_STRAY}` +
    (own ? `. Its recorded read of ge still binds it; if that was stray lines only: node tools/lift.mjs correct --source=ge --reason="<why>"` : ""));
  return 0;
}
function recordCorrection(args, paths) {
  const id = sessionId(), no = onlyOwn("correct", id, args);
  if (no) return no;
  const reason = (args.reason ?? "").trim();
  if (reason.length < 15) {
    console.error('lift correct: say why the entry was wrong; next: node tools/lift.mjs correct --source=ge --reason="<which lines, and where they showed>"');
    return 2;
  }
  const list = reads(), ge = list.filter((r) => r.source === "ge");
  const named = ge.filter((r) => ownRead(r) && (!paths[0] || r.licence === paths[0]));
  const own = named.filter((r) => r.session === id), nobodys = named.filter((r) => !r.session);
  const mine = own.length ? own : args.mine !== undefined ? nobodys : [];
  if (!mine.length && nobodys.length) {
    console.error(`lift correct: the entry of ge (${nobodys.map((r) => r.licence).join(", ")}, ${nobodys[0].at ?? "no time"}) names no session, as the tool's first version wrote it. If THIS session made it, say so; next: node tools/lift.mjs correct ${paths[0] ? `${paths[0]} ` : ""}--source=ge --mine --reason="<that the entry is yours, and why it does not count>". If it did not, leave it`);
    return 1;
  }
  if (!mine.length) {
    console.error("lift correct: refused: " + (ge.length
      ? `the record's ${ge.map((r) => `ge (${r.licence}, by ${r.via}, session ${r.session || "unknown"})`).join(", ")} is not this session's own \`lift.mjs read ${paths[0] ?? "<spdx>"} --source=ge\`; next: leave it, it binds this checkout; tell whoever directs the work`
      : "this session has no read of ge on record; next: node tools/lift.mjs seen --source=ge states stray lines"));
    return 1;
  }
  if (mine.length > 1) {
    console.error(`lift correct: the record has ge under ${mine.map((r) => r.licence).join(" and ")}: name the one that was stray lines only; next: node tools/lift.mjs correct ${mine[0].licence} --source=ge --reason="<why>"`);
    return 2;
  }
  setReads(list.filter((r) => !mine.includes(r)), [...corrected(), ...mine.map((r) => ({ ...r, reason, corrected_by: id, corrected_at: new Date().toISOString() }))]);
  const left = (saidBy(id)?.reads ?? []).filter((r) => r.source !== "ge" || r.licence !== mine[0].licence);
  say(id, { ...(left.length ? { reads: left } : {}), seen: ["ge"] });
  const sides = sidesOf(reads());
  console.log(`lift correct: ${correctedInWords()}. It stays in the record, and the checks print it for the pull request. ` +
    (sides.length ? `This checkout still read ${sides.join(" and ")} source; it may write code only in ${writable(sides)}. ` : "") + NOT_STRAY);
  return 0;
}
function check(args) {
  const list = reads();
  const hidden = hiddenFiles();
  if (hidden.length) {
    console.error(`lift check: git cannot see ${hidden.length} new file(s) in a GPL-3.0 directory while it is fenced from searches: ${hidden.slice(0, 5).join(", ")}; next: node tools/licence-fence.mjs off, then git add them (a session that writes there says so first: node tools/lift.mjs read GPL-3.0-or-later --source=ge)`);
    return 1;
  }
  if (corrected().length) console.log(`lift check: ${correctedInWords()}`);
  if (!list.length) { console.log("lift check: no GPL source on record for this checkout (by lift read, the read hook or the transcript sweep)"); return 0; }
  const sides = sidesOf(list);
  const base = args.base ?? "origin/main";
  let mb = "HEAD";
  try { mb = execFileSync("git", ["merge-base", base, "HEAD"], { cwd: ROOT, encoding: "utf8" }).trim(); } catch {}
  const changed = execFileSync("git", ["diff", "--name-only", mb], { cwd: ROOT, encoding: "utf8" }).split("\n")
    .concat(execFileSync("git", ["ls-files", "--others", "--exclude-standard"], { cwd: ROOT, encoding: "utf8" }).split("\n"))
    .filter((f) => f && CODE.test(f));
  const bad = changed.filter((f) => !mayWrite(sides, licenceOf(join(ROOT, f)).side));
  const what = list.filter((r, i) => list.findIndex((o) => o.source === r.source && o.path === r.path && o.via === r.via) === i).map((r) => `${r.source}${r.path ? ` (${r.path}, by ${r.via})` : ""}`).join(", ");
  if (bad.length) console.error(`lift check: this checkout read ${sides.join(" and ")} source: ${what}`);
  for (const f of bad)
    console.error(`lift check: ${f} is ${licenceOf(join(ROOT, f)).side} code, but this checkout read ${sides.join(" and ")} source; next: revert it here and write it in a session that has not read that source (lift skill § One licence per session)`);
  if (bad.length && list.some(ownRead)) console.error(`lift check: ${STRAY_HINT}`);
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
  for (const m of ["games/shooters_edge/games/q3", "games/shooters_edge/games/rtcw"]) {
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
  if (cmd === "seen") process.exit(recordSeen(args));
  if (cmd === "correct") process.exit(recordCorrection(args, paths));
  if (cmd === "check") process.exit(check(args));
  if (cmd === "selftest") process.exit(selftest() ? 0 : 1);
  console.error("lift: unknown command; next: node tools/lift.mjs plan <from>... --to=<dir> (or read, seen, correct, check, selftest)");
  process.exit(2);
}
