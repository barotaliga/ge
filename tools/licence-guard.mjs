#!/usr/bin/env node
// THE LICENCE GUARD (`lift` skill § 0, One licence per session): the session's reads of GPL source
// recorded without anyone running `tools/lift.mjs read`, and its writes outside that licence refused
// before they land. Three ways in, one record (`.cache/lift/read.json`, the file `lift.mjs read`
// writes and `lift.mjs check` reads in `make precheck`):
//
//   hook                 a Claude Code PreToolUse hook (`.claude/settings.json`): the tool call
//                        on stdin. A read (Read, Grep, a shell's cat, sed, grep, rg, git show...) of
//                        a file in a GPL tree outside this checkout records that tree's licence; a
//                        write (Write, Edit, a shell's `>`, tee, sed -i, cp, mv) of a code file
//                        whose directory is under another licence is denied, naming the clean room.
//                        A GPL read is denied too when the checkout already changed code the new
//                        licence would forbid: the work is finished first, or the read goes to
//                        another session.
//   sweep [--session=<id>]   the same reads found in the session's transcript (CLAUDE_CODE_SESSION_ID,
//                        under ~/.claude/projects), for a session the hook never saw: one started
//                        above this checkout, where its settings are not read. `make precheck` runs
//                        it first and stops when it fails: an agent session with no transcript to
//                        read, or one without a single tool call, has shown nothing, and nothing
//                        is never "no reads". It passes then only on the session's own statement
//                        (`lift.mjs read none`, `lift.mjs read <spdx> --source=<project>`, or
//                        `lift.mjs seen --source=ge` for stray lines of our own GPL code), made
//                        under this session's id. It prints which of the two it stood on. In a
//                        person's terminal (no Claude Code variable set) it checks nothing and says so.
//   tree <path>...       which GPL tree a path is in, if any, and why
//   selftest             the rules against fixture trees and a table of tool calls
//
// A GPL TREE is a directory outside this checkout whose nearest licence file (COPYING, LICENSE,
// LICENCE, GPL, gnu.txt, with .txt or .md) names the GNU General Public Licence, or a checkout
// whose git remote is one of `.agents/skills/lift/gpl-sources.json`'s sources or `checkouts`, or
// one of the sources fetched into `.cache/gpl-sources/`. This checkout's own code never counts as
// a read here, though its GPL directories are GPL: a session that opens one of their files says so
// itself (`lift.mjs read ... --source=ge`), and stray lines of them are not a read (`lift` skill § 0).
// Running a GPL program (its build, its agent tools) reads no source and records nothing; prose
// (Markdown, text) in a GPL tree is not source either.
//
// ge:summary Claude Code hook and transcript sweep: a GPL source read recorded in the lift marker,
// ge:summary and a write outside that licence refused
// ge:keywords lift, licence, gpl, hook, pre-tool-use, taint, read-marker, one-licence-per-session
// ge:keywords transcript, sweep, guard, statement, read-none, no-transcript, stray-lines
// ge:skill lift
import { execFileSync, spawnSync } from "node:child_process";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from "node:fs";
import { homedir, tmpdir } from "node:os";
import { fileURLToPath } from "node:url";
import { basename, dirname, isAbsolute, join, relative, resolve, sep } from "node:path";
import { licenceOf } from "./clean-room.mjs";
import { STRAY_HINT, addReads, correctedInWords, inWords, mayWrite, ownRead, reads, saidBy, sessionId, setReads, sidesOf, writable } from "./lift.mjs";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const MANIFEST = join(ROOT, ".agents/skills/lift/gpl-sources.json");
// Source a reader learns from: code of any language. Prose and data in a GPL tree are not source.
const SOURCE = /\.(c|h|cc|cpp|cxx|hpp|hh|hxx|inl|inc|qc|qh|asm|s|m|mm|py|sh|pl|java|kt|cs|rs|go|lua|js|ts|glsl|hlsl|shader|y|l|mak|mk)$|(^|\/)(Makefile[^/]*|CMakeLists\.txt)$/i;
// The code files a write is held to: lift.mjs check's list.
const CODE = /\.(c|h|cc|cpp|hpp|inc|inl|mjs|js|py|wgsl|sh|qc)$/;
const LICENCE_FILE = /^(copying|licen[cs]e|gpl|gnu)(\.(txt|md))?$/i;
const inside = (p, dir) => p === dir || p.startsWith(dir + sep);

function manifest() {
  try { return JSON.parse(readFileSync(MANIFEST, "utf8")); } catch { return { sources: [] }; }
}
// owner/name from a remote URL, lower case: https://github.com/o/n(.git), git@github.com:o/n.git.
const slug = (url) => (url.match(/[:/]([\w.-]+\/[\w.-]+?)(\.git)?\/?$/)?.[1] ?? "").toLowerCase();
function knownRemotes() {
  const m = manifest(), out = new Map();
  for (const s of m.sources ?? []) out.set(slug(s.repo), { source: s.name, licence: s.licence });
  for (const c of m.checkouts ?? []) out.set(slug(c.repo), { source: c.source, licence: c.licence });
  return out;
}
function remoteOf(gitDir) {
  try {
    const cfg = readFileSync(join(gitDir, "config"), "utf8");
    return [...cfg.matchAll(/^\s*url\s*=\s*(\S+)/gm)].map((m) => slug(m[1]));
  } catch { return []; }
}
function licenceText(text) {
  // The licence is the one its title names, in the file's opening lines: the GPL's own preamble
  // names the Library licence later on, and other licences name the GPL in their bodies (the
  // MPL-2.0's "Secondary License" names GPL 2.0 and 3.0), so a mention further down decides nothing.
  const head = text.slice(0, 6000);
  const title = head.trimStart().slice(0, 300);
  if (/Mozilla Public Licen[cs]e/i.test(title)) return null;
  // A notice that offers a choice of licences (one of them the GPL) binds the reader to none: the
  // code may be taken under the permissive one (a bundled library's "one of three licenses").
  if (/\bone of (two|three|four|the following|several) licen[cs]es\b|\bdual[- ]licen[cs]ed\b|\btri[- ]licen[cs]ed\b/i.test(title)) return null;
  const m = title.match(/GNU (AFFERO |LESSER |LIBRARY )?GENERAL PUBLIC LICEN[CS]E/i);
  if (!m) return null;
  if (/AFFERO/i.test(m[1] ?? "")) return "AGPL-3.0-or-later";
  if (m[1]) return "LGPL-2.1-or-later";
  return /Version 3\b/i.test(head) ? "GPL-3.0-or-later" : "GPL-2.0-or-later";
}

// The GPL tree `abs` is in: { licence, source, root, why } or null.
export function gplTreeOf(abs) {
  abs = resolve(abs);
  if (inside(abs, ROOT)) {
    const cache = join(ROOT, ".cache/gpl-sources");
    if (!inside(abs, cache) || abs === cache) return null;
    const name = relative(cache, abs).split(sep)[0];
    const s = (manifest().sources ?? []).find((x) => x.name === name);
    return { licence: s?.licence ?? "GPL-2.0-or-later", source: name, root: join(cache, name), why: "a GPL source fetched for the audit" };
  }
  const remotes = knownRemotes();
  let dir = existsSync(abs) && statSync(abs).isDirectory() ? abs : dirname(abs);
  // Another checkout or worktree of this repository is our own code, as this one is: its GPL
  // directories are ours too, so it is settled before any licence file on the way up.
  const top = gitRoot(dir);
  if (top && sameRepo(top)) return null;
  for (;;) {
    let names = [];
    try { names = readdirSync(dir); } catch {}
    const lic = names.filter((n) => LICENCE_FILE.test(n)).sort();
    for (const n of lic) {
      let text = "";
      try { text = readFileSync(join(dir, n), "utf8"); } catch { continue; }
      const id = licenceText(text);
      if (id) return { licence: id, source: basename(gitRoot(dir) ?? dir), root: dir, why: `${join(dir, n)} names the ${id}` };
    }
    if (names.includes(".git")) {
      for (const r of remoteOf(join(dir, ".git"))) {
        const k = remotes.get(r);
        if (k) return { licence: k.licence, source: k.source, root: dir, why: `its git remote ${r} is listed in gpl-sources.json` };
      }
      if (lic.length) return null; // a repository under a licence this guard does not bind
    }
    if (lic.length) return null; // the nearest licence file is not the GPL
    const up = dirname(dir);
    if (up === dir) return null;
    dir = up;
  }
}
// Whether the checkout at `dir` is this repository: a worktree of this checkout (its .git file
// points into ours), or a clone with the same remote.
const ourRemotes = new Set(remoteOf(join(ROOT, ".git")));
function sameRepo(dir) {
  const dot = join(dir, ".git");
  try {
    if (statSync(dot).isFile()) {
      const to = readFileSync(dot, "utf8").match(/^gitdir:\s*(.+)$/m)?.[1]?.trim() ?? "";
      if (to && inside(resolve(dir, to), join(ROOT, ".git"))) return true;
      const common = to && readFileSync(join(resolve(dir, to), "commondir"), "utf8").trim();
      const gitdir = common ? resolve(resolve(dir, to), common) : "";
      if (gitdir && existsSync(join(gitdir, "config")) && remoteOf(gitdir).some((r) => ourRemotes.has(r))) return true;
    }
  } catch {}
  return remoteOf(dot).some((r) => ourRemotes.has(r));
}
function gitRoot(dir) {
  for (let d = dir; ; d = dirname(d)) {
    if (existsSync(join(d, ".git"))) return d;
    if (dirname(d) === d) return null;
  }
}
// GPL trees below a directory (a recursive search of a parent reaches them): checkouts and licence
// files three levels down, never into this checkout.
function treesBelow(dir, depth = 3, acc = []) {
  if (depth < 0 || inside(dir, ROOT) && dir !== ROOT && !inside(ROOT, dir)) return acc;
  let ents = [];
  try { ents = readdirSync(dir, { withFileTypes: true }); } catch { return acc; }
  if (dir !== ROOT && ents.some((e) => e.name === ".git" || LICENCE_FILE.test(e.name))) {
    const t = gplTreeOf(join(dir, "."));
    if (t) return (acc.push(t), acc);
  }
  for (const e of ents)
    if (e.isDirectory() && !e.name.startsWith(".") && !["node_modules", "build"].includes(e.name)) {
      const sub = join(dir, e.name);
      if (sub === ROOT) continue;
      treesBelow(sub, depth - 1, acc);
    }
  return acc;
}
// What reading `p` reads of GPL source: a file in a tree, a directory in one (read whole when
// recursive), or the trees below a directory searched recursively.
function gplRead(p, recursive) {
  if (!existsSync(p)) return [];
  const isDir = statSync(p).isDirectory();
  const t = gplTreeOf(p);
  if (t) return !isDir && !SOURCE.test(p) ? [] : isDir && !recursive ? [] : [{ ...t, path: p }];
  return isDir && recursive ? treesBelow(p).map((x) => ({ ...x, path: p })) : [];
}

// ---- a tool call's reads and writes -------------------------------------------------------------
// A shell line cut into commands and words: quotes kept together, `|`, `&&`, `||`, `;` and new
// lines between commands, redirections their own words. Good enough for what agents type.
export function shellCommands(line) {
  const cmds = [[]];
  let w = null, q = null;
  const end = () => { if (w !== null) cmds.at(-1).push(w); w = null; };
  for (let i = 0; i < line.length; i++) {
    const c = line[i];
    if (q) { if (c === q) q = null; else if (c === "\\" && q === '"' && i + 1 < line.length) w += line[++i]; else w += c; continue; }
    if (c === "'" || c === '"') { q = c; w ??= ""; continue; }
    if (c === "\\" && i + 1 < line.length) { w = (w ?? "") + line[++i]; continue; }
    if (/\s/.test(c) && c !== "\n") { end(); continue; }
    if (c === "\n" || c === ";" || c === "|" || c === "&" || c === "(" || c === ")") {
      end();
      if (c === "&" && line[i + 1] === ">") { cmds.at(-1).push(">"); i++; continue; }
      if (cmds.at(-1).length) cmds.push([]);
      if ((c === "|" || c === "&") && line[i + 1] === c) i++;
      continue;
    }
    if (c === ">" || c === "<") {
      end();
      let op = c;
      while (line[i + 1] === ">" || line[i + 1] === "&") op += line[++i];
      if (/^\d$/.test(cmds.at(-1).at(-1) ?? "")) cmds.at(-1).pop();
      cmds.at(-1).push(op);
      continue;
    }
    w = (w ?? "") + c;
  }
  end();
  return cmds.filter((c) => c.length);
}
const READERS = new Set(["cat", "tac", "less", "more", "head", "tail", "sed", "awk", "gawk", "grep", "egrep", "fgrep",
  "rg", "ag", "ack", "nl", "bat", "view", "vim", "vi", "nvim", "nano", "emacs", "od", "xxd", "hexdump", "strings",
  "diff", "cmp", "sort", "uniq", "cut", "column", "fold", "fmt", "pr", "paste", "join", "comm", "jq", "zcat", "zless",
  "cp", "rsync", "tar", "zip"]);
const RECURSIVE = new Set(["rg", "ag", "ack"]);
const GIT_READS = new Set(["show", "diff", "blame", "grep", "cat-file", "format-patch", "annotate", "archive"]);
// A search for the licence alone (a header grep: "GPL", "SPDX-License-Identifier", "Copyright")
// reads what licence a tree is under, not its code, so it is no read of the source.
const LICENCE_WORD = /^(spdx|gpl|lgpl|agpl|gnu|general public|public licen[cs]e|free software|licen[cs]e|copyright|\(c\)|version|v?[0-9.]+ or later|or.later|any.later|mozilla|mpl|mit|bsd|apache)/i;
export function licenceOnly(pattern) {
  if (typeof pattern !== "string" || !pattern.trim()) return false;
  const alts = pattern.split(/\\?\|/);
  if (alts.some((alt) => !alt.trim())) return false; // an empty alternative matches every line
  const pieces = alts.map((alt) => alt.replace(/\\[bBsw<>]|[\^$()[\]?*+.{}]/g, " ").trim());
  // every piece a licence word, or no letters at all (a version's digits: `v(2|3)`), and one a word
  return pieces.every((w) => !/[a-z]/i.test(w) || LICENCE_WORD.test(w)) &&
    pieces.some((w) => /[a-z]/i.test(w) && LICENCE_WORD.test(w));
}
const GREPS = new Set(["grep", "egrep", "fgrep", "rg", "ag", "ack"]);
function grepPattern(plain, all) {
  const e = all.findIndex((a) => a === "-e" || a === "--regexp");
  if (e >= 0) return all[e + 1];
  const eq = all.find((a) => a.startsWith("--regexp="));
  if (eq) return eq.slice(9);
  return plain.find((a) => !a.startsWith("-"));
}
function words(cmd) {
  let i = 0;
  while (i < cmd.length && (/^\w+=/.test(cmd[i]) || ["sudo", "env", "time", "nice", "command", "exec", "xargs"].includes(cmd[i]))) i++;
  return cmd.slice(i);
}
// The paths a tool call reads ({ path, recursive }) and writes, absolute.
export function accesses(tool, input, cwd) {
  const reads = [], writes = [];
  const at = (p, base) => resolve(base, p.replace(/^~(?=\/|$)/, homedir()));
  if (tool === "Read" || tool === "NotebookRead") input?.file_path && reads.push({ path: at(input.file_path, cwd), recursive: false });
  else if (tool === "Grep") { if (!licenceOnly(input?.pattern) || input?.["-A"] || input?.["-B"] || input?.["-C"] || input?.context) reads.push({ path: at(input?.path || ".", cwd), recursive: true }); }
  else if (["Write", "Edit", "MultiEdit", "NotebookEdit"].includes(tool)) {
    const p = input?.file_path ?? input?.notebook_path;
    if (p) writes.push(at(p, cwd));
  } else if (tool === "Bash" && typeof input?.command === "string") {
    let dir = cwd;
    for (const raw of shellCommands(input.command)) {
      const cmd = words(raw);
      const verb = basename(cmd[0] ?? "");
      const args = cmd.slice(1);
      // redirections: `< f` reads, `> f` and `>> f` write
      for (let i = 0; i < cmd.length - 1; i++) {
        if (cmd[i] === "<") reads.push({ path: at(cmd[i + 1], dir), recursive: false });
        if (/^>>?$|^>\|$/.test(cmd[i])) writes.push(at(cmd[i + 1], dir));
      }
      const plain = args.filter((a, i) => !/^[<>]/.test(a) && !/^[<>]/.test(args[i - 1] ?? ""));
      if (verb === "cd") { if (plain[0]) dir = at(plain[0], dir); continue; }
      if (verb === "git") {
        let gdir = dir, j = 0;
        while (j < plain.length && plain[j].startsWith("-")) { if (plain[j] === "-C") gdir = at(plain[++j], gdir); j++; }
        const sub = plain[j];
        if (GIT_READS.has(sub) || (sub === "log" && plain.some((a) => /^(-p|--patch|-L.*|--stat)$/.test(a)))) reads.push({ path: gdir, recursive: true });
        continue;
      }
      if (verb === "find" && plain.some((a) => a === "-exec" || a === "-execdir")) {
        const k = plain.indexOf(plain.find((a) => a === "-exec" || a === "-execdir"));
        if (READERS.has(basename(plain[k + 1] ?? ""))) for (const a of plain.slice(0, k)) if (!a.startsWith("-") && !a.startsWith("(")) reads.push({ path: at(a, dir), recursive: true });
        continue;
      }
      if (verb === "tee") { for (const a of plain) if (!a.startsWith("-")) writes.push(at(a, dir)); continue; }
      if (["cp", "mv", "install", "rsync"].includes(verb)) {
        const files = plain.filter((a) => !a.startsWith("-"));
        if (files.length >= 2) {
          const dest = at(files.at(-1), dir);
          for (const s of files.slice(0, -1)) {
            writes.push(existsSync(dest) && statSync(dest).isDirectory() ? join(dest, basename(s)) : dest);
            if (verb !== "mv") reads.push({ path: at(s, dir), recursive: plain.some((a) => /^-\w*[rRa]/.test(a)) });
          }
        }
        continue;
      }
      if (verb === "sed" && plain.some((a) => /^-\w*i/.test(a) || a.startsWith("--in-place"))) {
        const files = plain.filter((a) => !a.startsWith("-")).slice(plain.some((a) => /^(-e|--expression|-f)/.test(a)) ? 0 : 1);
        for (const f of files) writes.push(at(f, dir));
      }
      // (with no lines of context round the match, which would show the code beside it)
      if (GREPS.has(verb) && licenceOnly(grepPattern(plain, args)) && !args.some((a) => /^(-\w*[ABC]\d*|--(after|before)?-?context)/.test(a))) continue;
      if (READERS.has(verb) ) {
        const recursive = RECURSIVE.has(verb) || plain.some((a) => /^-\w*[rR]/.test(a) || a === "--recursive");
        for (const a of plain) {
          if (a.startsWith("-")) continue;
          const glob = a.search(/[*?[]/);
          const p = glob >= 0 ? at(a.slice(0, glob).replace(/[^/]*$/, "") || ".", dir) : at(a, dir);
          reads.push({ path: p, recursive: recursive || glob >= 0 && a.includes("**") });
          if (glob >= 0 && !recursive) reads.at(-1).glob = a;
        }
      }
    }
  }
  return { reads, writes };
}
// The GPL source a tool call reads.
export function gplReads(tool, input, cwd) {
  const out = [];
  for (const r of accesses(tool, input, cwd).reads) {
    if (r.glob) {
      const t = existsSync(r.path) && gplTreeOf(r.path);
      if (t && SOURCE.test(r.glob.replace(/\*+$/, "x.c"))) out.push({ ...t, path: r.path });
      continue;
    }
    out.push(...gplRead(r.path, r.recursive));
  }
  return out;
}
// The code files in this checkout a tool call writes that the licences read forbid.
export function forbiddenWrites(tool, input, cwd, sides) {
  if (!sides.length) return [];
  return accesses(tool, input, cwd).writes
    .filter((p) => inside(p, ROOT) && CODE.test(p) && !inside(p, join(ROOT, ".cache")))
    .map((p) => ({ path: relative(ROOT, p), side: licenceOf(p).side }))
    .filter((w) => !mayWrite(sides, w.side));
}
// The checkout's changed code files (lift.mjs check's list) a new set of licences would forbid.
function changedCode() {
  try {
    const mb = execFileSync("git", ["merge-base", "origin/main", "HEAD"], { cwd: ROOT, encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] }).trim();
    return execFileSync("git", ["diff", "--name-only", mb], { cwd: ROOT, encoding: "utf8" }).split("\n")
      .concat(execFileSync("git", ["ls-files", "--others", "--exclude-standard"], { cwd: ROOT, encoding: "utf8" }).split("\n"))
      .filter((f) => f && CODE.test(f));
  } catch { return []; }
}

const CLEAN_ROOM = "the clean room (.agents/skills/clean-room/SKILL.md): a session that has read no GPL source writes it from a reader's answers";
// The hook's answer to one tool call: { decision: "deny"|"note"|null, text, record }.
export function judge(tool, input, cwd, { list = reads(), changed = changedCode } = {}) {
  const sides = sidesOf(list);
  const bad = forbiddenWrites(tool, input, cwd, sides);
  if (bad.length)
    return { decision: "deny", text: `licence guard: this session read ${sides.join(" and ")} source (${list.map((r) => r.source).join(", ")}; .cache/lift/read.json), so it may change code only in ${writable(sides)}. ` +
      bad.map((b) => `${b.path} is ${b.side} code`).join("; ") +
      `. next: leave it to another session; MPL-2.0 code that needs what you read goes through ${CLEAN_ROOM}. Behaviour-only notes in Markdown (docs/clean-room/, a brief) are allowed (lift skill § 0).` +
      (list.some(ownRead) ? ` And ${STRAY_HINT}.` : "") };
  const found = gplReads(tool, input, cwd);
  if (!found.length) return { decision: null };
  const fresh = found.filter((f) => !list.some((r) => r.licence === f.licence && r.source === f.source));
  if (!fresh.length) return { decision: null };
  const after = sidesOf([...list, ...fresh]);
  const broken = changed().map((f) => ({ f, side: licenceOf(join(ROOT, f)).side })).filter((x) => !mayWrite(after, x.side));
  const what = [...new Set(fresh.map((f) => `${f.source} (${f.licence}: ${f.why})`))].join(", ");
  if (broken.length)
    return { decision: "deny", text: `licence guard: ${fresh[0].path} is GPL source of ${what}. This checkout already changed ${broken.slice(0, 3).map((b) => `${b.f} (${b.side})`).join(", ")}${broken.length > 3 ? ` and ${broken.length - 3} more` : ""}, which a session that read it may not write. next: finish and push that work first, or read this source in another session (lift skill § 0, One licence per session).` };
  return { decision: "note", record: fresh, text: `licence guard: recorded a read of ${what} in .cache/lift/read.json. This session may now change code only in ${writable(after)}; MPL-2.0 code goes through ${CLEAN_ROOM}.` };
}
const asRecord = (f, via, session = sessionId()) => ({ licence: f.licence, source: f.source, via, path: f.path, session });

// The checkout a session works in, when it is another checkout of this repository than the one
// whose guard the hook ran (a worktree under .claude/worktrees: the hook's command names the
// project's own checkout). Its guard decides instead, so its record and its changed files are
// the ones that bind: sessions in separate worktrees never share a record.
function otherCheckout(cwd) {
  const top = cwd && gitRoot(resolve(cwd));
  if (!top || resolve(top) === ROOT || !sameRepo(top)) return null;
  const guard = join(top, "tools/licence-guard.mjs");
  return existsSync(guard) ? guard : null;
}

function hook() {
  let raw, ev;
  try { raw = readFileSync(0, "utf8"); ev = JSON.parse(raw); } catch { return 0; }
  const there = process.env.GE_GUARD_DELEGATED ? null : otherCheckout(ev.cwd);
  if (there) {
    const r = spawnSync(process.execPath, [there, "hook"], { input: raw, encoding: "utf8", env: { ...process.env, GE_GUARD_DELEGATED: "1" } });
    process.stdout.write(r.stdout ?? "");
    process.stderr.write(r.stderr ?? "");
    return 0;
  }
  const out = judge(ev.tool_name, ev.tool_input, ev.cwd || process.cwd());
  if (out.record) addReads(out.record.map((f) => asRecord(f, "hook", ev.session_id || sessionId())));
  if (out.decision === "deny")
    process.stdout.write(JSON.stringify({ hookSpecificOutput: { hookEventName: "PreToolUse", permissionDecision: "deny", permissionDecisionReason: out.text } }));
  else if (out.decision === "note")
    process.stdout.write(JSON.stringify({ systemMessage: out.text, hookSpecificOutput: { hookEventName: "PreToolUse", additionalContext: out.text } }));
  return 0;
}

// The session's transcripts (the main one and its subagents'), every tool call in them.
function transcripts(id) {
  const base = join(process.env.CLAUDE_CONFIG_DIR || join(homedir(), ".claude"), "projects");
  const acc = [];
  const walk = (d, take) => {
    let ents = [];
    try { ents = readdirSync(d, { withFileTypes: true }); } catch { return; }
    for (const e of ents) {
      const p = join(d, e.name);
      if (e.isDirectory()) walk(p, take || e.name === id);
      else if (e.name.endsWith(".jsonl") && (take || e.name === `${id}.jsonl`)) acc.push(p);
    }
  };
  walk(base, false);
  return acc;
}
export function toolCalls(text) {
  const calls = [];
  for (const line of text.split("\n")) {
    if (!line.includes('"tool_use"')) continue;
    let e;
    try { e = JSON.parse(line); } catch { continue; }
    for (const b of e?.message?.content ?? []) if (b?.type === "tool_use") calls.push({ tool: b.name, input: b.input, cwd: e.cwd });
  }
  return calls;
}
// Whether an agent runs this: any of Claude Code's own variables. A person's terminal has none.
const agentSession = () => Object.keys(process.env).some((k) => (k === "CLAUDECODE" || k.startsWith("CLAUDE_CODE_")) && process.env[k]);
// What an agent session is told when nothing shows what it read: every way on, and what counts.
function askSession(id, why) {
  return `licence-guard sweep: STOPPED. Nothing here shows which original source this session has read (${why}), so the session must say it.
What counts as read: any line of an original project's GPL source that reached you (a file you opened, a line in a search's results, a diff), and any of this repository's own GPL files that you opened or changed. Stray lines of our own GPL code in search results or in test and build messages are not a read: say them with \`seen\` (node tools/clean-room.mjs licence <path> names a path's licence).
next: ${id ? "" : "set CLAUDE_CODE_SESSION_ID to this session's id, then "}run the line that is TRUE for this session, then make precheck again:
  node tools/lift.mjs read none
      you have seen no line of GPL source
  node tools/lift.mjs read GPL-2.0-or-later --source=<project>
      you have seen GPL-2.0-or-later source: once for each project
  node tools/lift.mjs read GPL-2.0-or-later --source=ge
      you have opened this repository's own GPL-2.0-or-later code (GPL-3.0-or-later code may be written after it)
  node tools/lift.mjs seen --source=ge
      you saw stray lines of our own GPL code and opened or changed none of its files (it binds nothing)
  node tools/lift.mjs read GPL-3.0-or-later --source=<project>
      the same for GPL-3.0-or-later source
If that shows you changed code under another licence than the one you read, say it all the same: lift check then names the files, and another session writes them. Unsure is not none: tell whoever directs the work (lift skill § 0).`;
}
const taken = () => (correctedInWords() ? `; ${correctedInWords()}` : "");
function sweep(args) {
  const id = args.session || sessionId();
  if (!id && !agentSession()) {
    console.log("licence-guard sweep: nothing was checked: no agent session here (none of Claude Code's variables is set), so no transcript to read");
    return 0;
  }
  const files = id ? transcripts(id) : [];
  const found = [];
  let calls = 0;
  for (const f of files)
    for (const c of toolCalls(readFileSync(f, "utf8"))) {
      calls++;
      for (const r of gplReads(c.tool, c.input, c.cwd || ROOT)) found.push(asRecord(r, "transcript", id));
    }
  // A record whose file no longer counts (another checkout of this repository, once taken for a
  // GPL tree) is dropped, so a false read does not bind the checkout for good.
  // A path gone from disk is dropped only when its source is none the manifest lists.
  const known = new Set([...knownRemotes().values()].map((k) => k.source).concat((manifest().sources ?? []).map((x) => x.name)));
  const isStale = (r) => r.path && r.via !== "lift read" &&
    (existsSync(r.path) ? !gplTreeOf(r.path) : !known.has(r.source));
  const stale = reads().filter(isStale);
  if (stale.length) {
    setReads(reads().filter((r) => !isStale(r)));
    console.log(`licence-guard sweep: dropped ${stale.map((r) => `${r.source} (${r.licence}, ${r.path})`).join(", ")}: not GPL source (our own checkout)`);
  }
  const list = reads();
  const fresh = found.filter((f, i) => !list.some((r) => r.licence === f.licence && r.source === f.source)
    && found.findIndex((g) => g.licence === f.licence && g.source === f.source) === i);
  if (fresh.length) addReads(fresh);
  if (calls) {
    console.log(`licence-guard sweep: by transcript, ${calls} tool calls: ` + (fresh.length
      ? `recorded ${fresh.map((f) => `${f.source} (${f.licence}, ${f.path})`).join(", ")}`
      : `no new GPL source read${list.length ? ` (already recorded: ${sidesOf(list).join(", ")})` : ""}`) +
      (saidBy(id)?.seen ? `; its own word: ${inWords(saidBy(id))}` : "") + taken());
    return 0;
  }
  const word = saidBy(id);
  if (!word) {
    console.error(askSession(id, !id ? "it has no session id" : files.length ? `the transcript of session ${id} holds no tool call` : `session ${id} has no transcript on this machine`));
    return 1;
  }
  console.log(`licence-guard sweep: by the session's own word, no transcript to check it against: ` +
    `${inWords(word)}${taken()}, said ${word.at}. If it has seen GPL source since, record that now: node tools/lift.mjs read <spdx> --source=<project>`);
  return 0;
}

// ---- selftest: fixture trees beside a fake checkout, and the table of calls (the PR's picture) --
export function selftestCases() {
  const tmp = mkdtempSync(join(tmpdir(), "licence-guard-"));
  const gpl2 = join(tmp, "classic"), gpl3 = join(tmp, "doom3"), mit = join(tmp, "permissive"), byRemote = join(tmp, "mirror");
  const put = (p, s = "x\n") => (mkdirSync(dirname(p), { recursive: true }), writeFileSync(p, s));
  put(join(gpl2, "src/COPYING"), "GNU GENERAL PUBLIC LICENSE\nVersion 2, June 1991\n... the GNU Library General Public License instead ...\n");
  put(join(gpl2, "src/physics.c"), "int x;\n");
  put(join(gpl2, "README.md"), "# readme\n");
  mkdirSync(join(gpl2, ".git"), { recursive: true });
  put(join(gpl2, ".git/config"), "[remote \"origin\"]\n\turl = https://example.com/someone/classic.git\n");
  put(join(gpl3, "COPYING.txt"), "GNU GENERAL PUBLIC LICENSE\nVersion 3, 29 June 2007\n");
  put(join(gpl3, "neo/game/player.cpp"), "int y;\n");
  put(join(mit, "LICENSE"), "MIT License\n");
  const mpl = join(tmp, "mpl"), wt = join(tmp, "worktree");
  put(join(mpl, "LICENSE"), "Mozilla Public License Version 2.0\n...\n\"Secondary License\" means either the GNU General Public License, Version 2.0, ... or Version 3.0\n");
  put(join(mpl, "lib.c"), "int m;\n");
  put(join(wt, ".git"), `gitdir: ${join(ROOT, ".git/worktrees/fixture")}\n`);
  put(join(wt, "LICENSE"), "GNU GENERAL PUBLIC LICENSE\nVersion 3\n");
  put(join(wt, "tools/lint.sh"), "x\n");
  put(join(wt, "games/shooter/LICENSE.md"), "GNU GENERAL PUBLIC LICENSE\nVersion 2, June 1991\n");
  put(join(wt, "games/shooter/rules.cpp"), "x\n");
  put(join(mit, "lib.c"), "int z;\n");
  const choice = join(tmp, "choice");
  put(join(choice, "LICENSE.txt"), "HIDAPI can be used under one of three licenses.\n\n1. The GNU General Public License, version 3.0, in LICENSE-gpl3.txt\n2. A BSD-Style License, in LICENSE-bsd.txt.\n3. The more liberal original HIDAPI license.\n");
  put(join(choice, "mac/hid.c"), "int h;\n");
  mkdirSync(join(byRemote, ".git"), { recursive: true });
  put(join(byRemote, ".git/config"), "[remote \"origin\"]\n\turl = https://github.com/id-Software/Quake-2.git\n");
  put(join(byRemote, "server/world.c"), "int w;\n");
  const g2 = [{ licence: "GPL-2.0-or-later", source: "classic" }], g3 = [{ licence: "GPL-3.0-or-later", source: "doom3" }];
  const none = () => [], mplChanged = () => ["engine/core/prng.hpp"];
  const C = (group, label, tool, input, list, want, changed = none, cwd = ROOT) => ({ group, label, tool, input, list, want, changed, cwd });
  const cases = [
    C("read", "Read a C file in a GPL-2 checkout", "Read", { file_path: join(gpl2, "src/physics.c") }, [], "record GPL-2.0-or-later"),
    C("read", "cat a C file after cd into the checkout", "Bash", { command: `cd ${gpl2} && cat src/physics.c | head -5` }, [], "record GPL-2.0-or-later"),
    C("read", "grep -rn over the folder holding the checkouts", "Bash", { command: `grep -rn step_size ${tmp}` }, [], "record GPL-2.0-or-later+GPL-3.0-or-later"),
    C("read", "Grep tool over the checkout", "Grep", { pattern: "step", path: gpl2 }, [], "record GPL-2.0-or-later"),
    C("read", "git show in the checkout", "Bash", { command: `git -C ${gpl2} show HEAD:src/physics.c` }, [], "record GPL-2.0-or-later"),
    C("read", "sed -n over a glob of C files", "Bash", { command: `sed -n 1,40p ${gpl2}/src/*.c` }, [], "record GPL-2.0-or-later"),
    C("read", "Read a C++ file in a GPL-3 tree", "Read", { file_path: join(gpl3, "neo/game/player.cpp") }, [], "record GPL-3.0-or-later"),
    C("read", "Read a file in a checkout named by its git remote", "Read", { file_path: join(byRemote, "server/world.c") }, [], "record GPL-2.0-or-later"),
    C("read", "GPL read after this checkout changed MPL code", "Read", { file_path: join(gpl2, "src/physics.c") }, [], "deny", mplChanged),
    C("ignored", "Read the checkout's README (prose)", "Read", { file_path: join(gpl2, "README.md") }, [], "allow"),
    C("ignored", "ls the checkout (names only)", "Bash", { command: `ls -la ${gpl2}/src` }, [], "allow"),
    C("ignored", "run the original's tools (no source read)", "Bash", { command: `cd ${gpl2} && make run ARGS="+map e1m1"` }, [], "allow"),
    C("ignored", "Read code under a notice that offers a choice of licences", "Read", { file_path: join(choice, "mac/hid.c") }, [], "allow"),
    C("ignored", "grep code under a notice that offers a choice of licences", "Bash", { command: `grep -rn hid_open ${choice}` }, [], "allow"),
    C("ignored", "Read MIT-licensed code", "Read", { file_path: join(mit, "lib.c") }, [], "allow"),
    C("ignored", "Read MPL-2.0 code (its licence names the GPL as a secondary licence)", "Read", { file_path: join(mpl, "lib.c") }, [], "allow"),
    C("ignored", "Read another worktree of this repository", "Bash", { command: `cat ${join(wt, "tools/lint.sh")}` }, [], "allow"),
    C("ignored", "Grep a GPL-3 tree for its licence header only", "Grep", { pattern: "GNU General Public License|SPDX-License-Identifier", path: gpl3 }, [], "allow"),
    C("ignored", "grep -rl a GPL-2 tree for Copyright lines", "Bash", { command: `grep -rl "Copyright" ${gpl2}` }, [], "allow"),
    C("ignored", "a loop greps each tree for its licence's version, piped to head", "Bash", { command: `for d in ${gpl2} ${gpl3}; do grep -rh -iE "version [23]|any later|GNU General" $d | head -4; done` }, [], "allow"),
    C("read", "sed prints a source file's first 30 lines (its header and the code after it)", "Bash", { command: `sed -n 1,30p ${join(gpl3, "neo/game/player.cpp")}` }, [], "record GPL-3.0-or-later"),
    C("read", "a grep whose pattern has an empty alternative matches every line", "Bash", { command: `grep -rn "GPL|" ${gpl2}` }, [], "record GPL-2.0-or-later"),
    C("read", "grep a licence word with lines of context round it", "Bash", { command: `grep -rn -A20 GPL ${gpl2}` }, [], "record GPL-2.0-or-later"),
    C("read", "grep a code word beside a licence word", "Grep", { pattern: "GPL|physics", path: gpl2 }, [], "record GPL-2.0-or-later"),
    C("ignored", "Read a GPL directory of another worktree of this repository", "Read", { file_path: join(wt, "games/shooter/rules.cpp") }, [], "allow"),
    C("ignored", "Read our own GPL plugin's code", "Read", { file_path: join(ROOT, "genres/shooter/aim_help.cpp") }, [], "allow"),
    C("ignored", "Read engine code", "Read", { file_path: join(ROOT, "tools/lift.mjs") }, [], "allow"),
    C("write", "Edit engine code after a GPL-2 read", "Edit", { file_path: join(ROOT, "engine/core/prng.hpp") }, g2, "deny"),
    C("write", "Write a GPL-2 plugin's code after a GPL-2 read", "Write", { file_path: join(ROOT, "genres/shooter/new_move.cpp") }, g2, "allow"),
    C("write", "Write a clean-room brief after a GPL-2 read", "Write", { file_path: join(ROOT, "docs/clean-room/step/answers.md") }, g2, "allow"),
    C("write", "Edit a skill's Markdown after a GPL-2 read", "Edit", { file_path: join(ROOT, ".agents/skills/lift/SKILL.md") }, g2, "allow"),
    C("write", "shell redirect into engine code after a GPL-2 read", "Bash", { command: `cat > ${join(ROOT, "engine/core/new.cpp")} <<'EOF'\nint q;\nEOF` }, g2, "deny"),
    C("write", "sed -i on a Fall Line file after a GPL-2 read", "Bash", { command: `sed -i s/a/b/ games/fall_line/sim/step.cpp` }, g2, "deny"),
    C("write", "Edit a GPL-2 plugin's code after a GPL-3 read", "Edit", { file_path: join(ROOT, "genres/shooter/new_move.cpp") }, g3, "deny"),
    C("write", "Edit engine code after opening our own GPL-2 code", "Edit", { file_path: join(ROOT, "engine/core/prng.hpp") }, [{ licence: "GPL-2.0-or-later", source: "ge", via: "lift read" }], "deny"),
    C("write", "Edit engine code with nothing read", "Edit", { file_path: join(ROOT, "engine/core/prng.hpp") }, [], "allow"),
  ];
  return { tmp, cases };
}
export function runCase(c) {
  const out = judge(c.tool, c.input, c.cwd, { list: c.list, changed: c.changed });
  return out.decision === "deny" ? "deny" : out.record ? `record ${sidesOf(out.record).join("+")}` : "allow";
}
// An empty transcript proves nothing: the sweep fails without one, and passes on the session's word.
function selftestSaid(tmp, cfg) {
  const projects = join(cfg, "projects", "p"), rec = join(tmp, "said", "read.json");
  const plainEnv = Object.fromEntries(Object.entries(process.env).filter(([k]) => k !== "CLAUDECODE" && !k.startsWith("CLAUDE_CODE_")));
  const run = (tool, args, vars) => {
    const r = spawnSync(process.execPath, [join(ROOT, "tools", tool), ...args],
      { env: { ...plainEnv, CLAUDE_CONFIG_DIR: cfg, GE_LIFT_READS: rec, ...vars }, encoding: "utf8" });
    return { code: r.status, text: r.stdout + r.stderr };
  };
  const as = (id) => ({ CLAUDECODE: "1", CLAUDE_CODE_SESSION_ID: id });
  const sweepAs = (id) => run("licence-guard.mjs", ["sweep"], as(id));
  const liftAs = (id, ...args) => run("lift.mjs", args, as(id));
  mkdirSync(join(projects, "only-results", "tool-results"), { recursive: true });
  writeFileSync(join(projects, "only-results", "tool-results", "a.txt"), "long output\n");
  writeFileSync(join(projects, "no-calls.jsonl"), JSON.stringify({ type: "pr-link", url: "https://example.com/1" }) + "\n");
  let ok = true;
  const want = (label, got, code, text) => {
    if (got.code === code && got.text.includes(text)) return;
    console.error(`licence-guard selftest: ${label}: exit ${got.code}, want ${code} with "${text}"; it said: ${got.text.trim()}`);
    ok = false;
  };
  want("a person's terminal", run("licence-guard.mjs", ["sweep"], {}), 0, "nothing was checked");
  want("an agent session with no id", run("licence-guard.mjs", ["sweep"], { CLAUDECODE: "1" }), 1, "no session id");
  for (const id of ["no-file", "only-results", "no-calls"]) {
    want(`${id}, nothing said`, sweepAs(id), 1, "lift.mjs read none");
    want(`${id}, read none`, liftAs(id, "read", "none"), 0, "no line of GPL source");
    want(`${id}, after read none`, sweepAs(id), 0, "by the session's own word");
  }
  want("another session's statement", sweepAs("restarted"), 1, "STOPPED");
  want("a read takes `read none` back", liftAs("no-file", "read", "GPL-2.0-or-later", "--source=classic"), 0, "GPL-2.0-or-later");
  want("a read is a statement too", sweepAs("no-file"), 0, "read classic (GPL-2.0-or-later)");
  want("`read none` after a read", liftAs("no-file", "read", "none"), 1, "refused");
  want("an old read outlives a new session's `read none`", liftAs("restarted", "read", "none"), 0, "still binds");
  // Stray lines of our own GPL code: said, printed, binding nothing. Nobody else's code has any.
  const record = () => JSON.parse(readFileSync(rec, "utf8"));
  const gpl2 = "GPL-2.0-or-later", why = "--reason=three lines in one search's results";
  rmSync(dirname(rec), { recursive: true, force: true });
  want("stray lines said", liftAs("stray", "seen", "--source=ge"), 0, "bind nothing");
  want("stray lines are a statement", sweepAs("stray"), 0, "saw stray lines of our own GPL code");
  want("stray lines leave no read", liftAs("stray", "check"), 0, "no GPL source on record");
  want("`read none` after stray lines", liftAs("stray", "read", "none"), 1, "refused");
  want("stray lines of an original", liftAs("stray", "seen", "--source=classic"), 1, "is a read");
  want("stray lines of nothing named", liftAs("stray", "seen"), 2, "is a read");
  want("stray lines with no session", run("lift.mjs", ["seen", "--source=ge"], {}), 2, "no session id");
  want("a correction of no entry", liftAs("stray", "correct", "--source=ge", why), 1, "no read of ge on record");
  // The correction: this session's own `read --source=ge`, with a reason, kept in the record.
  want("our code recorded as read", liftAs("fix", "read", gpl2, "--source=ge"), 0, "our own GPL-2.0-or-later");
  want("`seen` alone lifts no read", liftAs("fix", "seen", "--source=ge"), 0, "still binds it");
  want("a correction with no reason", liftAs("fix", "correct", "--source=ge"), 2, "say why");
  want("a correction of an original's source", liftAs("fix", "correct", "--source=classic", why), 1, "is a read");
  want("a correction by another session", liftAs("other", "correct", "--source=ge", why), 1, "not this session's own");
  want("another session reads our code too", liftAs("other", "read", gpl2, "--source=ge"), 0, "our own GPL-2.0-or-later");
  want("the correction", liftAs("fix", "correct", "--source=ge", why), 0, "three lines in one search's results");
  const after = record();
  if (after.reads.length !== 1 || after.reads[0].session !== "other" || after.corrected?.[0]?.session !== "fix" || !after.corrected[0].reason) {
    console.error(`licence-guard selftest: a correction took more than its own entry, or left no trace: ${JSON.stringify(after)}`);
    ok = false;
  }
  want("the correction is printed", sweepAs("fix"), 0, "corrected: read ge");
  want("a corrected session that then opens our code", liftAs("fix", "read", gpl2, "--source=ge"), 0, "our own GPL-2.0-or-later");
  // What the hook recorded stays, even when the session then says it read `ge`.
  const hooked = { licence: gpl2, source: "ge", via: "hook", path: "/elsewhere/ge/x.c", session: "hooked" };
  writeFileSync(rec, JSON.stringify({ reads: [hooked] }));
  want("a correction of what the hook recorded", liftAs("hooked", "correct", "--source=ge", why), 1, "by hook");
  liftAs("hooked", "read", gpl2, "--source=ge");
  want("a correction beside what the hook recorded", liftAs("hooked", "correct", "--source=ge", why), 0, "still read GPL-2.0-or-later source");
  if (!record().reads.some((r) => r.via === "hook")) { console.error("licence-guard selftest: a correction dropped the hook's entry"); ok = false; }
  // Originals' source and GPL-3.0 source on the same session's record keep binding.
  liftAs("mixed", "read", "GPL-3.0-or-later", "--source=doom3");
  liftAs("mixed", "read", gpl2, "--source=ge");
  want("a correction leaves other reads", liftAs("mixed", "correct", "--source=ge", why), 0, "GPL-3.0-or-later");
  liftAs("both", "read", gpl2, "--source=ge");
  liftAs("both", "read", "GPL-3.0-or-later", "--source=ge");
  want("a correction that names neither of two entries", liftAs("both", "correct", "--source=ge", why), 2, "name the one");
  want("a correction of our own GPL-3.0 code", liftAs("both", "correct", "GPL-3.0-or-later", "--source=ge", why), 0, "corrected: read ge (GPL-3.0-or-later)");
  want("the entry not named still binds", sweepAs("both"), 0, "read ge (GPL-2.0-or-later)");
  // An entry of the tool's first version names no session: claimed with --mine, and kept as unknown.
  const oldEntry = { licence: "GPL-3.0-or-later", source: "ge", via: "lift read", at: "2026-12-27T13:59:00.000Z" };
  const other = { ...oldEntry, session: "other" };
  writeFileSync(rec, JSON.stringify({ reads: [oldEntry, other, { ...oldEntry, source: "classic" }] }));
  want("an entry with no session, not claimed", liftAs("old", "correct", "--source=ge", why), 1, "--mine");
  want("--mine with no reason", liftAs("old", "correct", "--source=ge", "--mine"), 2, "say why");
  want("--mine on an original's source", liftAs("old", "correct", "--source=classic", "--mine", why), 1, "is a read");
  want("an entry with no session, claimed", liftAs("old", "correct", "--source=ge", "--mine", why), 0, "its session unknown");
  const kept = record();
  if (kept.reads.length !== 2 || kept.reads.some((r) => !r.session && r.source === "ge") || kept.corrected?.length !== 1 ||
      kept.corrected[0].session || kept.corrected[0].corrected_by !== "old" || kept.corrected[0].at !== oldEntry.at) {
    console.error(`licence-guard selftest: a claimed entry is not kept as it was, or took another with it: ${JSON.stringify(kept)}`);
    ok = false;
  }
  want("--mine on another session's entry", liftAs("old", "correct", "--source=ge", "--mine", why), 1, "not this session's own");
  writeFileSync(rec, JSON.stringify({ reads: [{ licence: gpl2, source: "ge", via: "hook", path: "/elsewhere/ge/x.c" }] }));
  want("--mine on what an old hook recorded", liftAs("old", "correct", "--source=ge", "--mine", why), 1, "by hook");
  liftAs("mixed", "read", "GPL-3.0-or-later", "--source=doom3");
  want("the other read is still said", sweepAs("mixed"), 0, "read doom3 (GPL-3.0-or-later)");
  return ok;
}
function selftest(args) {
  const { tmp, cases } = selftestCases();
  let ok = true;
  const rows = [];
  try {
    for (const c of cases) {
      const got = runCase(c);
      rows.push({ group: c.group, label: c.label, want: c.want, got });
      if (got !== c.want) { console.error(`licence-guard selftest: ${c.label}: got ${got}, want ${c.want}`); ok = false; }
    }
    const sh = shellCommands(`cd a && cat 'b c' "d" | grep -n x > out.txt; echo 2>/dev/null`);
    if (JSON.stringify(sh) !== JSON.stringify([["cd", "a"], ["cat", "b c", "d"], ["grep", "-n", "x", ">", "out.txt"], ["echo", ">", "/dev/null"]])) {
      console.error(`licence-guard selftest: the shell splitter gave ${JSON.stringify(sh)}`);
      ok = false;
    }
    const line = JSON.stringify({ cwd: "/w", message: { content: [{ type: "tool_use", name: "Read", input: { file_path: "/x" } }] } });
    if (toolCalls(line)[0]?.input?.file_path !== "/x") { console.error("licence-guard selftest: the transcript reader missed a tool call"); ok = false; }
    // The sweep judges a transcript's calls by the same rules as the hook: a licence-header grep
    // records nothing, a source file's lines record its tree.
    const cfg = join(tmp, "config"), rec = join(tmp, "read.json"), gpl3 = join(tmp, "doom3");
    const call = (command) => JSON.stringify({ cwd: tmp, message: { content: [{ type: "tool_use", name: "Bash", input: { command } }] } });
    mkdirSync(join(cfg, "projects", "p"), { recursive: true });
    const sweepWith = (lines) => {
      writeFileSync(join(cfg, "projects", "p", "selftest-session.jsonl"), lines.join("\n") + "\n");
      rmSync(rec, { force: true });
      execFileSync(process.execPath, [fileURLToPath(import.meta.url), "sweep", "--session=selftest-session"],
        { env: { ...process.env, CLAUDE_CONFIG_DIR: cfg, GE_LIFT_READS: rec }, stdio: "pipe" });
      return existsSync(rec) ? JSON.parse(readFileSync(rec, "utf8")).reads : [];
    };
    const header = sweepWith([call(`grep -rh -iE "version [23]|any later|GNU General" ${gpl3} | head -4`)]);
    if (header.length) { console.error(`licence-guard selftest: the sweep recorded a licence-header grep: ${JSON.stringify(header)}`); ok = false; }
    const code = sweepWith([call(`sed -n 1,30p ${join(gpl3, "neo/game/player.cpp")}`)]);
    if (code.length !== 1 || code[0].licence !== "GPL-3.0-or-later") { console.error(`licence-guard selftest: the sweep missed a source file's lines: ${JSON.stringify(code)}`); ok = false; }
    if (!selftestSaid(tmp, cfg)) ok = false;
  } finally { rmSync(tmp, { recursive: true, force: true }); }
  if (args.json !== undefined) writeFileSync(args.json || "/dev/stdout", JSON.stringify(rows, null, 1) + "\n");
  if (ok) console.log(`licence-guard selftest: ok (${cases.length} tool calls, and the sessions with no transcript)`);
  return ok;
}

if (process.argv[1] && resolve(process.argv[1]) === resolve(new URL(import.meta.url).pathname)) {
  const [cmd, ...rest] = process.argv.slice(2);
  const args = Object.fromEntries(rest.filter((a) => a.startsWith("--")).map((a) => { const m = a.match(/^--([\w-]+)(?:=(.*))?$/); return [m[1], m[2] ?? ""]; }));
  const paths = rest.filter((a) => !a.startsWith("--"));
  if (cmd === "hook") process.exit(hook());
  if (cmd === "sweep") process.exit(sweep(args));
  if (cmd === "tree") {
    for (const p of paths) { const t = gplTreeOf(resolve(p)); console.log(t ? `${p}: ${t.licence} (${t.source}): ${t.why}` : `${p}: not a GPL tree outside this checkout`); }
    process.exit(paths.length ? 0 : 2);
  }
  if (cmd === "selftest") process.exit(selftest(args) ? 0 : 1);
  console.error("licence-guard: unknown command; next: node tools/licence-guard.mjs hook|sweep|tree <path>|selftest");
  process.exit(2);
}
