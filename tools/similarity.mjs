#!/usr/bin/env node
// THE SIMILARITY GATE: is our rewrite far enough from the code it replaces? (`lift` skill, and the
// `clean-room` skill's audit). It splits both sides into functions (and each file's code outside
// any function, where tables live), finds for each function of OURS the source function nearest to
// it, and scores the pair five ways:
//
//   struct    greedy string tiling over tokens with every name blanked: the share of either
//             function covered by common runs of 10 tokens or more (a copy, renamed and reformatted)
//   rename    over those runs, how consistently one of our names stands for one of the source's:
//             near 1 is a systematic rename, the mark of a copy rather than a convergence
//   names     the same tiling with the names kept (case and underscores folded)
//   numbers   the longest run of the same distinctive constants in the same order (a table)
//   comments  comment phrases of five words in common
//   skeleton  the control flow alone (if, for, while, return, calls, nesting) as a sequence; shown
//             as context, never failing alone: two loops over an array look alike in any hands
//
// and gives each function of ours a verdict:
//
//   fail  struct or names cover >= 0.40 of either function with >= 60 tokens matched, or 150
//         tokens matched however long the functions; or a run of >= 6 distinctive constants (no
//         small integers, powers of two or round numbers; a step that only continues a count
//         adds nothing) in the same order with nothing between; or >= 4 comment phrases in common
//         or a translation: a skeleton >= 0.70 alike over >= 30 steps with struct >= 0.20 over
//         >= 80 tokens and a rename >= 0.85 (the routine carried into another language's idiom)
//   warn  struct or names cover >= 0.25 with >= 35 tokens matched, or a run of >= 4 constants,
//         or a translation's skeleton with struct >= 0.12 over >= 40 tokens,
//         or >= 2 comment phrases, or a skeleton >= 0.85 alike with struct >= 0.20
// Tokens matched count by evidence: a run that is an idiom (in 8 functions or more, a source's
// functions counted once per name, a fork's only where no original game holds the run) counts for
// nothing, and a run repeating one pattern counts once.
//   pass  otherwise
//
//   node tools/similarity.mjs compare --source=<path>[,<path>...] --ours=<path>[,<path>...]
//        [--show-source] [--json=<file>] [--md=<file>] [--html=<file>] [--top=<n>]
//        [--fail=<coverage>] [--warn=<coverage>]
//   node tools/similarity.mjs audit [--fetch] [--side=mpl|gpl] [--ours=<path>,...]
//   node tools/similarity.mjs tree [--ours=<path>,...]
//   node tools/similarity.mjs fetch      clone every source of the manifest, and nothing else
//   node tools/similarity.mjs selftest
//
// `audit` holds one side of the tree against every source in gpl-sources.json: the MPL-2.0 side
// (make gpl-audit: no GPL code in the engine) or, with --side=gpl, our GPL directories (make
// gpl-trace: a rewrite must not be traceable to the source it was written from). `tree` holds our
// own code across the licence line. Both keep lists of reviewed units; an entry that no longer
// matches anything is STALE and fails the run, a run of --ours too, whichever file it names: what
// counts as an idiom moves with every change.
//
// The report is BLIND by default: it names our files, lines and functions and calls each source
// function `src#<n>`, so the implementer of a clean room may run it and read it without reading
// anything of the source (the tool reads it; nothing of it is printed). `--show-source` names the
// source's files and functions, for an auditor only: that report never enters the tree, a
// crossing folder or a message to the implementer. Exit 0 when nothing fails, 1 on a fail, 2 on a
// usage error.
//
// ge:summary Per-function similarity gate of our rewrite against the source it replaces: token,
// ge:summary renamed, name, constant and comment scores with pass/warn/fail, blind by default
// ge:keywords similarity, clone-detection, greedy-string-tiling, winnowing, lift, clean-room
// ge:keywords licence, rename, plagiarism, audit, gate, report
// ge:skill lift
import { execFileSync } from "node:child_process";
import { existsSync, mkdirSync, readFileSync, readdirSync, statSync, writeFileSync } from "node:fs";
import { dirname, join, relative, resolve } from "node:path";
import { licenceOf } from "./clean-room.mjs";
import { DROP, KEEP, ONE, ZERO, fold, lex } from "./code-tokens.mjs";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const EXT = /\.(c|h|cc|cpp|cxx|hpp|hh|hxx|inc|inl)$/i;
const MML = { struct: 10, names: 8 }; // the shortest run a tile counts, in tokens
const K = 10; // the gram of the candidate filter and of a tile's evidence, in struct tokens
const T = {
  fail: 0.4, warn: 0.25, failTokens: 60, warnTokens: 35, failRun: 150,
  failNumbers: 6, warnNumbers: 4,
  failComments: 4, warnComments: 2, skeleton: 0.85, skeletonSteps: 16,
};
const CTRL = new Set(["if", "for", "while", "switch", "catch", "sizeof", "return", "alignof",
  "decltype", "static_assert", "defined", "else", "do", "case", "new", "delete", "throw"]);
const TRAIL = new Set(["const", "noexcept", "override", "final", "mutable", "&", "&&", "volatile"]);
const TYPES = new Set(["int", "float", "double", "char", "short", "long", "unsigned", "signed",
  "bool", "void", "size_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
  "uint32_t", "uint64_t", "byte", "qboolean", "vec_t", "float32_t", "double_t"]);
const SKEL = new Set(["if", "else", "for", "while", "do", "switch", "case", "return", "break",
  "continue", "goto"]);

// ---- units: every function, and each file's code outside them -------------------------------
function matchBack(toks, close) { // index of the "(" matching the ")" at close
  let d = 0;
  for (let j = close; j >= 0; j--) {
    if (toks[j].v === ")") d++;
    else if (toks[j].v === "(" && --d === 0) return j;
  }
  return -1;
}
function matchForward(toks, open) { // index of the "}" matching the "{" at open
  let d = 0;
  for (let j = open; j < toks.length; j++) {
    if (toks[j].v === "{") d++;
    else if (toks[j].v === "}" && --d === 0) return j;
  }
  return toks.length - 1;
}
// The function whose body opens at toks[b] ("{"), or null: `name ( ... ) [const ...] {`,
// `name ( ... ) : member(x), member{y} {` and `name ( ... ) -> type {` alike.
function headerAt(toks, b) {
  let j = b - 1;
  for (let guard = 0; guard < 40 && j >= 0; guard++) {
    const v = toks[j].v;
    if (TRAIL.has(v)) { j--; continue; }
    if (v === ")") {
      const open = matchBack(toks, j);
      if (open <= 0) return null;
      const name = toks[open - 1];
      if (name.k !== "i" || CTRL.has(name.v)) return null;
      const before = toks[open - 2]?.v;
      if (before === "," || before === ":") { j = open - 3; continue; } // a member initializer
      return open - 1;
    }
    if (v === "}" && toks[j - 1]) { // a member initializer with braces: x{1}
      let d = 0, k = j;
      for (; k >= 0; k--) { if (toks[k].v === "}") d++; else if (toks[k].v === "{" && --d === 0) break; }
      const sep = toks[k - 2]?.v;
      if (toks[k - 1]?.k !== "i" || (sep !== "," && sep !== ":")) return null;
      j = k - 3;
      continue;
    }
    if (toks[j].k === "i" && toks[j - 1]?.v === "->") { j -= 2; continue; } // a trailing return type
    if (toks[j].k === "i" && toks[j - 1]?.v === "::" ) { j -= 2; continue; }
    return null;
  }
  return null;
}
export function units(text, file) {
  const { toks, comments } = lex(text);
  const out = [];
  const inside = new Uint8Array(toks.length);
  for (let i = 0; i < toks.length; i++) {
    if (toks[i].v !== "{") continue;
    const start = headerAt(toks, i);
    if (start === null) continue;
    const end = matchForward(toks, i);
    let s = start; // take a qualified name whole: Class::name
    while (toks[s - 1]?.v === "::" && toks[s - 2]?.k === "i") s -= 2;
    const name = toks.slice(s, start + 1).map((t) => t.v).join("");
    out.push(makeUnit(file, name, toks.slice(start, end + 1), comments));
    inside.fill(1, start, end + 1);
    i = end;
  }
  const rest = toks.filter((_, i) => !inside[i]);
  if (rest.length >= 20) out.push(makeUnit(file, "(file scope)", rest, comments));
  return out;
}
function makeUnit(file, name, toks, comments) {
  const struct = [], names = [], idents = [], skeleton = [], numbers = [];
  for (let t = 0; t < toks.length; t++) {
    const { k, v } = toks[t];
    if (k === "i" && toks[t + 1]?.v === "::") { t++; continue; } // ns::f -> f
    if (k === "o" && (v === "{" || v === "}")) { skeleton.push(id(v)); continue; }
    if (k === "i" && DROP.has(v)) continue;
    if (k === "i" && SKEL.has(v)) skeleton.push(id(v));
    else if (k === "i" && toks[t + 1]?.v === "(" && !CTRL.has(v)) skeleton.push(id("call"));
    let s, nm, ident = -1;
    if (k === "i" && ZERO.has(v)) s = nm = "0";
    else if (k === "i" && ONE.has(v)) s = nm = "1";
    else if (k === "i" && KEEP.has(v)) s = nm = v;
    else if (k === "i" && TYPES.has(v)) s = nm = "T";
    else if (k === "i") { s = "I"; nm = fold(v); ident = id(v); }
    else if (k === "n") {
      s = nm = "#" + v;
      if (distinctive(v)) numbers.push(v);
    } else if (k === "o" && v === "->") s = nm = ".";
    else s = nm = v;
    // names holds the folded name, so two identifiers fold alike exactly where names agrees
    struct.push(id(s)); names.push(id(nm)); idents.push(ident);
  }
  const line = toks[0]?.line ?? 1;
  const lastLine = toks[toks.length - 1]?.line ?? line;
  const near = name === "(file scope)" ? comments : comments.slice(lineAt(comments, line - 3), lineAt(comments, lastLine + 1));
  return { file, name, line, struct: Int32Array.from(struct), names: Int32Array.from(names), idents: Int32Array.from(idents),
    skeleton: Int32Array.from(skeleton), words: Int32Array.from(near, (c) => id(c.w)), numbers };
}
// The first comment word at or after a line (the words come in line order).
function lineAt(comments, line) {
  let lo = 0, hi = comments.length;
  while (lo < hi) { const m = (lo + hi) >> 1; if (comments[m].line < line) lo = m + 1; else hi = m; }
  return lo;
}
// The hash of the k tokens starting at each position (FNV-1a over token ids).
function hashes(seq, k) {
  const out = new Float64Array(Math.max(0, seq.length - k + 1));
  for (let p = 0; p < out.length; p++) {
    let h = 2166136261, g = 5381;
    for (let q = 0; q < k; q++) { h = Math.imul(h ^ seq[p + q], 16777619); g = (Math.imul(g, 33) + seq[p + q]) | 0; }
    out[p] = (h >>> 0) * 4294967296 + (g >>> 0); // two 32-bit hashes in one double
  }
  return out;
}
// Numbers the runs met, 0, 1, 2, ...: a run is then an index into plain arrays, not a Map's key.
class Runs {
  constructor(room = 1 << 16) { this.n = 0; this.keys = new Float64Array(room); this.at = new Int32Array(room).fill(-1); }
  add(h) {
    if (this.n * 2 >= this.keys.length) this.grow();
    const mask = this.keys.length - 1;
    let p = (Math.imul((h / 4294967296) | 0, -1640531535) ^ (h % 4294967296)) & mask;
    for (; this.at[p] >= 0; p = (p + 1) & mask) if (this.keys[p] === h) return this.at[p];
    this.keys[p] = h;
    return (this.at[p] = this.n++);
  }
  grow() {
    const { keys, at } = this;
    const next = new Runs(keys.length * 2);
    const mask = next.keys.length - 1;
    for (let q = 0; q < keys.length; q++) {
      if (at[q] < 0) continue;
      let p = (Math.imul((keys[q] / 4294967296) | 0, -1640531535) ^ (keys[q] % 4294967296)) & mask;
      while (next.at[p] >= 0) p = (p + 1) & mask;
      next.keys[p] = keys[q]; next.at[p] = at[q];
    }
    this.keys = next.keys; this.at = next.at;
  }
  of(seq, k) { return Int32Array.from(hashes(seq, k), (h) => this.add(h)); }
}
// A constant that could identify its source: not a small integer, a power of two, a round decimal
// or a common fraction, which any code is full of.
function distinctive(v) {
  const x = Number(v);
  if (!Number.isFinite(x)) return false;
  const a = Math.abs(x);
  if (Number.isInteger(a) && (a <= 64 || (a & (a - 1)) === 0 || (a & (a + 1)) === 0 || a % 100 === 0)) return false;
  if (!Number.isInteger(a) && [0.5, 0.25, 0.75, 0.125, 0.1, 0.01, 0.001, 0.2, 0.05].includes(a)) return false;
  return true;
}
// A run's evidence: its length less the steps that only continue a count (65, 66, 67 or 0x10,
// 0x20, 0x30: an enumeration, a key code range), and nothing unless it holds three different values.
function evidence(run) {
  if (new Set(run).size < 3) return 0;
  let n = Math.min(run.length, 2);
  for (let i = 2; i < run.length; i++) if (Number(run[i]) - Number(run[i - 1]) !== Number(run[i - 1]) - Number(run[i - 2])) n++;
  return n;
}
// The longest run of the same values in the same order with nothing between, holding at least
// three different values (a table copied, not a row of one number).
function commonRun(a, b) {
  let best = 0;
  const prev = new Uint16Array(b.length + 1), cur = new Uint16Array(b.length + 1);
  for (let i = 1; i <= a.length; i++) {
    for (let j = 1; j <= b.length; j++) {
      cur[j] = a[i - 1] === b[j - 1] ? prev[j - 1] + 1 : 0;
      if (cur[j] > best && evidence(a.slice(i - cur[j], i)) > best) best = evidence(a.slice(i - cur[j], i));
    }
    prev.set(cur);
  }
  return best;
}
const interned = new Map();
const id = (s) => { let v = interned.get(s); if (v === undefined) interned.set(s, (v = interned.size)); return v; };

// ---- greedy string tiling: maximal common runs, longest first, each token in one tile at most --
// ha, hb: each side's runs of mml tokens, numbered by one Runs; ea: our side's runs of K tokens, for
// the evidence. Only a run that cannot be extended to the left can be the longest, so the work is
// over those SEGMENTS: taken longest first, and where a taken tile covers a part of one, what is
// left of it on either side goes back at its own length.
let heads = new Int32Array(0), nexts = new Int32Array(0); // our scratch: run -> its places in b
let stamp = new Int32Array(0), stamped = 0; // our scratch: the runs a tile has counted
function tiles(a, b, mml, ha, hb, ea, common = null) {
  if (a.length < mml || b.length < mml) return [];
  let top = 0;
  for (let j = 0; j < hb.length; j++) if (hb[j] > top) top = hb[j];
  if (heads.length <= top) heads = new Int32Array(2 * top + 2).fill(-1);
  if (nexts.length < hb.length) nexts = new Int32Array(2 * hb.length);
  for (let j = hb.length - 1; j >= 0; j--) { nexts[j] = heads[hb[j]]; heads[hb[j]] = j; }
  const byLength = new Map(); // length -> segments [i, j]
  let longest = 0;
  const put = (i, j, n) => {
    if (n < mml) return;
    let l = byLength.get(n); if (!l) byLength.set(n, (l = [])); l.push([i, j]);
    if (n > longest) longest = n;
  };
  for (let i = 0; i < ha.length; i++) {
    if (ha[i] >= heads.length) continue;
    for (let j = heads[ha[i]]; j >= 0; j = nexts[j]) {
      if (i > 0 && j > 0 && a[i - 1] === b[j - 1]) continue; // a longer run holds it
      let n = mml;
      while (i + n < a.length && j + n < b.length && a[i + n] === b[j + n]) n++;
      put(i, j, n);
    }
  }
  for (let j = 0; j < hb.length; j++) heads[hb[j]] = -1;
  const out = [];
  if (!longest) return out;
  const ma = new Uint8Array(a.length), mb = new Uint8Array(b.length);
  // What no tile covers of the segment (i, j, n): whole, or its free parts put back.
  const free = (i, j, n) => {
    let from = 0, whole = true;
    for (let q = 0; q < n; q++) if (ma[i + q] || mb[j + q]) { whole = false; put(i + from, j + from, q - from); from = q + 1; }
    if (!whole) put(i + from, j + from, n - from);
    return whole;
  };
  for (let n = longest; n >= mml; n--) {
    const at = byLength.get(n);
    if (!at) continue;
    at.sort((x, y) => x[0] - y[0] || x[1] - y[1]);
    for (const [i, j] of at) {
      if (!free(i, j, n)) continue;
      ma.fill(1, i, i + n); mb.fill(1, j, j + n);
      // A tile counts by its evidence: the distinct 10-token runs in it that are not idioms (common
      // across many functions of either side). A switch of `case X: return "x";` repeats one run;
      // a cross product is in every code base. Each counts for little; a copied routine for its length.
      let seen = 0;
      stamped++;
      for (let q = i; q + K <= i + n; q++) {
        const g = ea[q];
        if (common?.[g]) continue;
        if (g >= stamp.length) { const wide = new Int32Array(2 * g + 2); wide.set(stamp); stamp = wide; }
        if (stamp[g] !== stamped) { stamp[g] = stamped; seen++; }
      }
      const weight = seen ? Math.min(n, seen + K - 1) : 0;
      if (weight >= mml && new Set(a.subarray(i, i + n)).size >= 5) out.push([i, j, n, weight]);
    }
  }
  return out;
}
// The length of the longest common subsequence, 32 steps of `a` at a time (bit-parallel: a zero bit
// of `v` is a step where the length grows).
function lcs(a, b) {
  if (!a.length || !b.length) return 0;
  const w = (a.length + 31) >> 5;
  const where = new Map(); // token -> its places in a, a bit each
  for (let i = 0; i < a.length; i++) { let m = where.get(a[i]); if (!m) where.set(a[i], (m = new Uint32Array(w))); m[i >> 5] |= 1 << (i & 31); }
  const v = new Uint32Array(w).fill(0xffffffff);
  for (let j = 0; j < b.length; j++) {
    const m = where.get(b[j]);
    if (!m) continue;
    let carry = 0;
    for (let q = 0; q < w; q++) {
      const u = (v[q] & m[q]) >>> 0;
      const sum = v[q] + u + carry;
      carry = sum > 0xffffffff ? 1 : 0;
      v[q] = (sum | (v[q] & ~m[q])) >>> 0;
    }
  }
  let n = 0;
  for (let i = 0; i < a.length; i++) if (!(v[i >> 5] & (1 << (i & 31)))) n++;
  return n;
}

// What only a scored unit needs, made the first time: its runs of names, its comment phrases.
const nameRunsMet = new Runs();
const nameRuns = (u) => (u.hn ??= nameRunsMet.of(u.names, MML.names));
const phrases = (u) => (u.phrases ??= new Set(hashes(u.words, 5)));

// One pair's scores, ours against one source function.
function score(o, s, common) {
  const r = {};
  nameRuns(o); nameRuns(s);
  const st = tiles(o.struct, s.struct, MML.struct, o.hs, s.hs, o.hs, common);
  const sm = st.reduce((n, t) => n + t[3], 0);
  const cov = (m, a, b) => Math.max(m / Math.max(a, 1), b >= 40 ? m / b : 0);
  r.struct = cov(sm, o.struct.length, s.struct.length);
  r.structTokens = sm;
  // rename: over the tiled names, does one of ours always stand for the same one of theirs?
  const pairs = new Map(); let total = 0, same = 0;
  for (const [i, j, n] of st) for (let q = 0; q < n; q++) {
    const a = o.idents[i + q], b = s.idents[j + q];
    if (a < 0 || b < 0) continue;
    total++;
    if (o.names[i + q] === s.names[j + q]) same++;
    let m = pairs.get(a); if (!m) pairs.set(a, (m = new Map())); m.set(b, (m.get(b) ?? 0) + 1);
  }
  let agree = 0;
  for (const m of pairs.values()) agree += Math.max(...m.values());
  r.rename = total ? agree / total : 0;
  r.renamedNames = pairs.size;
  r.keptNames = total ? same / total : 0;
  const nt = tiles(o.names, s.names, MML.names, o.hn, s.hn, o.hs, null);
  const nm = nt.reduce((n, t) => n + t[3], 0);
  r.names = cov(nm, o.names.length, s.names.length);
  r.namesTokens = nm;
  r.numbers = commonRun(o.numbers, s.numbers);
  r.comments = 0;
  for (const g of phrases(s)) if (phrases(o).has(g)) r.comments++;
  const ls = lcs(o.skeleton, s.skeleton);
  r.skeleton = o.skeleton.length >= T.skeletonSteps && s.skeleton.length >= T.skeletonSteps
    ? (2 * ls) / (o.skeleton.length + s.skeleton.length) : 0;
  r.skeletonSteps = ls;
  r.verdict = verdict(r);
  r.score = Math.max(r.structTokens >= T.warnTokens ? r.struct : 0, r.namesTokens >= T.warnTokens ? r.names : 0,
    r.numbers >= T.warnNumbers ? Math.min(1, r.numbers / T.failNumbers) : 0, Math.min(1, r.comments / T.failComments));
  return r;
}
function verdict(r) {
  const why = [];
  if ((r.struct >= T.fail && r.structTokens >= T.failTokens) || r.structTokens >= T.failRun) why.push("struct");
  if (r.names >= T.fail && r.namesTokens >= T.failTokens) why.push("names");
  if (r.numbers >= T.failNumbers) why.push("numbers");
  if (r.comments >= T.failComments) why.push("comments");
  // a translation: the same control flow, step for step, with the runs between kept and renamed
  if (r.skeleton >= 0.7 && r.skeletonSteps >= 30 && r.struct >= 0.2 && r.structTokens >= 80 && r.rename >= 0.85) why.push("translation");
  if (why.length) return { level: "fail", why };
  if (r.skeleton >= 0.7 && r.skeletonSteps >= 30 && r.struct >= 0.12 && r.structTokens >= 40) why.push("translation");
  if (r.struct >= T.warn && r.structTokens >= T.warnTokens) why.push("struct");
  if (r.names >= T.warn && r.namesTokens >= T.warnTokens) why.push("names");
  if (r.numbers >= T.warnNumbers) why.push("numbers");
  if (r.skeleton >= T.skeleton && r.struct >= 0.2) why.push("skeleton");
  if (r.comments >= T.warnComments) why.push("comments");
  return why.length ? { level: "warn", why } : { level: "pass", why };
}

// ---- the comparison ---------------------------------------------------------------------------
const COMMON = 8; // a struct run in this many functions is an idiom
const distinct = (seq, k) => new Set(hashes(seq, k));
const numberRuns = (l) => { const s = new Set(); for (let i = 0; i + 3 <= l.length; i++) s.add(l.slice(i, i + 3).join(",")); return s; };
const structRuns = new Runs(); // every struct run of either side, numbered
const runsOf = (u) => (u.hs ??= structRuns.of(u.struct, K));
// Which units hold each run: a list per run number, laid end to end. `popular`: a run more units
// hold says nothing, so its list is left empty.
function holders(srcUnits, twins, popular) {
  const seen = new Int32Array(structRuns.n).fill(-1), count = new Int32Array(structRuns.n + 1);
  const each = (f) => { // each distinct run of each unit that is not a twin
    seen.fill(-1);
    srcUnits.forEach((u, n) => { if (!twins[n]) for (const g of u.hs) if (seen[g] !== n) { seen[g] = n; f(g, n); } });
  };
  each((g) => count[g]++);
  const from = new Int32Array(structRuns.n + 1);
  for (let g = 0; g < structRuns.n; g++) from[g + 1] = from[g] + (count[g] > popular ? 0 : count[g]);
  const list = new Int32Array(from[structRuns.n]), at = from.slice();
  each((g, n) => { if (count[g] <= popular) list[at[g]++] = n; });
  return { from, list };
}
// The `k` units of `list` with the highest count, highest first, the earlier in the list on a tie.
function nearest(list, count, k) {
  if (list.length > k * 8) { // most fall below the k-th so far: kept in order as they come
    const top = [];
    for (const n of list) {
      const c = count[n];
      if (top.length === k && c <= count[top[k - 1]]) continue;
      let q = top.length;
      while (q > 0 && count[top[q - 1]] < c) q--;
      top.splice(q, 0, n);
      if (top.length > k) top.pop();
    }
    return top;
  }
  return list.toSorted((a, b) => count[b] - count[a]).slice(0, k);
}
// `wide` adds the candidates by rarest runs (the audits against outside sources, where forks hold
// near-copies); the tree audit and a plain compare keep the ten nearest.
export function compare(ourUnits, srcUnits, pick = null, wide = false) {
  const popular = Math.max(25, srcUnits.length / 20);
  for (const u of srcUnits) runsOf(u);
  for (const u of ourUnits) runsOf(u);
  // A source often holds one function twice (two builds of one game side by side): only the first
  // copy is a candidate, so the copies do not crowd the nearest different functions out.
  const twins = new Uint8Array(srcUnits.length), firsts = new Map();
  const same = (x, y) => x.length === y.length && x.every((v, i) => v === y[i]);
  const numIndex = new Map();
  const skelIndex = new Map(); // control-flow runs: how a translated routine is still found
  srcUnits.forEach((u, n) => {
    const key = `${u.struct.length},${u.hs[0]},${u.hs[u.hs.length - 1]},${u.hs[u.hs.length >> 1]}`;
    const alike = firsts.get(key);
    if (alike?.some((m) => same(srcUnits[m].struct, u.struct))) { twins[n] = 1; return; }
    if (alike) alike.push(n); else firsts.set(key, [n]);
    for (const g of numberRuns(u.numbers)) { let l = numIndex.get(g); if (!l) numIndex.set(g, (l = [])); l.push(n); }
    for (const g of distinct(u.skeleton, 8)) { let l = skelIndex.get(g); if (!l) skelIndex.set(g, (l = [])); l.push(n); }
  });
  const held = holders(srcUnits, twins, popular);
  // Idioms: a struct run found in many functions is how the language is written, not evidence of
  // copying. A source counts each run once per function NAME: a routine a game keeps in four places
  // (two builds, a client and a server) is still one routine of that game, not an idiom, while a
  // vector sum written out in forty differently named functions is.
  const freq = new Int32Array(structRuns.n), last = new Int32Array(structRuns.n).fill(-1);
  ourUnits.forEach((u, n) => { for (const g of u.hs) if (last[g] !== n) { last[g] = n; freq[g]++; } });
  // A fork (`fork`, the manifest's `forkOf`) counts only for runs no original game holds, its own
  // code: forks keep a game's routine under names of their own, and counted in they would turn the
  // routine itself into an idiom, so that listing a fork hid the traces to the game it came from.
  const named = Map.groupBy(srcUnits, (u) => u.name);
  const inGame = new Uint8Array(structRuns.n);
  for (const fork of [false, true]) {
    let n = 0;
    last.fill(-1);
    for (const alike of named.values()) {
      for (const u of alike) if (!!u.fork === fork) for (const g of u.hs) if (last[g] !== n && !(fork && inGame[g])) { last[g] = n; freq[g]++; }
      n++;
    }
    if (!fork) for (const u of srcUnits) if (!u.fork) for (const g of u.hs) inGame[g] = 1;
  }
  const common = freq.map((n) => (n >= COMMON ? 1 : 0));
  const results = [];
  const votes = new Int32Array(srcUnits.length), rare = new Float64Array(srcUnits.length), met = [];
  for (const o of ourUnits) {
    if (pick && !pick(o, common)) continue; // the idioms above still count every unit of ours
    met.length = 0;
    const vote = (l, w) => {
      if (!l || !l.length || l.length > popular) return;
      const share = w / l.length; // a run few source functions hold says more than one many do
      for (let q = 0; q < l.length; q++) {
        const n = l[q];
        if (!votes[n]) { met.push(n); rare[n] = 0; }
        votes[n] += w; rare[n] += share;
      }
    };
    for (const g of new Set(o.hs)) vote(held.list.subarray(held.from[g], held.from[g + 1]), 1);
    for (const g of distinct(o.skeleton, 8)) vote(skelIndex.get(g), 1);
    for (const g of numberRuns(o.numbers)) vote(numIndex.get(g), 2);
    // Candidates by two counts: the ten that share the most runs, and the twelve that share the
    // rarest (each run weighed by how few source functions hold it), two of one name at most there:
    // forks keep a routine under its name, and near-copies of one function would crowd the rest out.
    const cands = new Set(nearest(met, votes, 10));
    for (let some = 48; wide; some *= 8) { // the first few nearly always hold the twelve
      const near = nearest(met, rare, some), picked = [], taken = new Map();
      for (const n of near) {
        const { name } = srcUnits[n], had = taken.get(name) ?? 0;
        if (had >= 2 && name !== "(file scope)") continue;
        taken.set(name, had + 1);
        if (picked.push(n) === 12) break;
      }
      if (picked.length < 12 && near.length < met.length) continue;
      for (const n of picked) cands.add(n);
      break;
    }
    for (const n of met) votes[n] = 0;
    let best = null;
    for (const n of cands) {
      const r = score(o, srcUnits[n], common);
      const rank = { fail: 2, warn: 1, pass: 0 };
      if (!best || rank[r.verdict.level] > rank[best.r.verdict.level] ||
          (rank[r.verdict.level] === rank[best.r.verdict.level] && r.score > best.r.score)) best = { n, r };
    }
    results.push({ ours: o, src: best ? best.n : -1, r: best?.r ?? null, level: best?.r.verdict.level ?? "pass" });
  }
  return results;
}

// ---- files and the report ------------------------------------------------------------------------
function walk(p, acc) {
  const st = statSync(p);
  if (!st.isDirectory()) { if (EXT.test(p)) acc.push(p); return acc; }
  for (const e of readdirSync(p, { withFileTypes: true })) {
    if (e.name.startsWith(".")) continue;
    walk(join(p, e.name), acc);
  }
  return acc;
}
function load(list, label) {
  const out = [];
  for (const p of list.split(",").filter(Boolean)) {
    const abs = resolve(p);
    try { statSync(abs); } catch {
      console.error(`similarity: ${label} path "${p}" does not exist; next: name a file or directory that does`);
      process.exit(2);
    }
    for (const f of walk(abs, [])) {
      const rel = f.startsWith(ROOT + "/") ? relative(ROOT, f) : relative(resolve(abs, abs === f ? ".." : "."), f) || f;
      out.push(...units(readFileSync(f, "latin1"), rel));
    }
  }
  return out;
}
const fmt = (x) => x.toFixed(2);
function describe(res, srcUnits, show) {
  const src = res.src < 0 ? "-" : show ? `${srcUnits[res.src].file}:${srcUnits[res.src].line} ${srcUnits[res.src].name}` : `src#${res.src + 1}`;
  if (!res.r) return { src, text: "no source function shares a run" };
  const r = res.r;
  return {
    src,
    text: `struct ${fmt(r.struct)} (${r.structTokens} tok, rename ${fmt(r.rename)}, names kept ${fmt(r.keptNames)})  ` +
      `names ${fmt(r.names)}  numbers ${r.numbers}  comments ${r.comments}  skeleton ${fmt(r.skeleton)}`,
  };
}
function htmlReport(results, srcUnits, show, summary) {
  const esc = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
  const bar = (v, lim) => `<span class="bar"><i style="width:${Math.round(Math.min(1, v) * 100)}%" class="${v >= lim[0] ? "f" : v >= lim[1] ? "w" : "p"}"></i></span>`;
  const rows = results.map((x) => {
    const d = describe(x, srcUnits, show);
    const r = x.r ?? { struct: 0, names: 0, numbers: 0, comments: 0, skeleton: 0, rename: 0 };
    return `<tr class="${x.level}"><td><b class="v ${x.level}">${x.level}</b></td><td><code>${esc(x.ours.file)}:${x.ours.line}</code><br>${esc(x.ours.name)}</td>` +
      `<td>${bar(r.struct, [T.fail, T.warn])} ${fmt(r.struct)}</td><td>${fmt(r.rename)}</td><td>${bar(r.names, [T.fail, T.warn])} ${fmt(r.names)}</td>` +
      `<td>${r.numbers}</td><td>${r.comments}</td><td>${fmt(r.skeleton)}</td><td><code>${esc(d.src)}</code></td></tr>`;
  }).join("\n");
  return `<!doctype html><html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Similarity report</title><style>
:root{--bg:#fbfaf8;--fg:#1d1c1a;--mut:#6b675f;--line:#e3dfd6;--fail:#c2410c;--warn:#b7791f;--pass:#3f7d4e}
@media (prefers-color-scheme:dark){:root:not([data-theme="light"]){--bg:#181715;--fg:#eceae4;--mut:#a29d92;--line:#34312c;--fail:#f08a5d;--warn:#e3b341;--pass:#7cc48d}}
body{background:var(--bg);color:var(--fg);font:14px/1.45 system-ui,sans-serif;margin:0;padding:16px}
table{border-collapse:collapse;width:100%}td,th{border-bottom:1px solid var(--line);padding:6px 8px;text-align:left;vertical-align:top}
th{color:var(--mut);font-weight:600}.wrap{overflow-x:auto}.v{text-transform:uppercase;font-size:12px}
.v.fail{color:var(--fail)}.v.reviewed{color:var(--mut)}.v.warn{color:var(--warn)}.v.pass{color:var(--pass)}
.bar{display:inline-block;width:70px;height:8px;background:var(--line);border-radius:4px;vertical-align:middle}
.bar i{display:block;height:100%;border-radius:4px}.bar i.f{background:var(--fail)}.bar i.w{background:var(--warn)}.bar i.p{background:var(--pass)}
</style></head><body><h1>Similarity: ${esc(summary.level.toUpperCase())}</h1><p>${esc(summary.line)}</p>
<div class="wrap"><table><tr><th></th><th>Ours</th><th>struct</th><th>rename</th><th>names</th><th>numbers</th><th>comments</th><th>skeleton</th><th>nearest source</th></tr>
${rows}</table></div></body></html>\n`;
}

function run(args) {
  if (!args.source || !args.ours) {
    console.error("similarity compare: name both sides; next: node tools/similarity.mjs compare --source=<path> --ours=<path>");
    return 2;
  }
  const srcUnits = load(args.source, "--source");
  const ourUnits = load(args.ours, "--ours");
  return report(compare(ourUnits, srcUnits), srcUnits, args, { title: "" });
}
// The lines an entry of a reviewed list stands on, first and last (1-based), or null.
export function entryLines(text, k) {
  const lines = text.split("\n");
  for (let a = 0; a < lines.length; a++) {
    if (!/^\s*\{\s*$/.test(lines[a])) continue;
    let b = a;
    while (b < lines.length && !/^\s*\},?\s*$/.test(lines[b])) b++;
    try {
      const e = JSON.parse(lines.slice(a, b + 1).join("\n").replace(/,\s*$/, ""));
      if (e.file === k.file && e.name === k.name) return [a + 1, b + 1];
    } catch { /* the document's own brace, or a list laid out another way */ }
  }
  return null;
}
function report(results, srcUnits, args, { title, stale = [], strict = false, reviewedFile = "gpl-reviewed.json", showAll = false }) {
  const show = showAll || "show-source" in args;
  const order = { fail: 0, open: 1, warn: 2, reviewed: 3, pass: 4 };
  results.sort((a, b) => order[a.level] - order[b.level] || (b.r?.score ?? 0) - (a.r?.score ?? 0));
  const count = (l) => results.filter((x) => x.level === l).length;
  // strict (the audit of the MPL tree): an unreviewed warn fails too
  const level = count("fail") || (strict && count("warn")) ? "fail" : count("warn") ? "warn" : "pass";
  const fns = (n) => `${n} unit${n === 1 ? "" : "s"}`;
  const line = `${title ? title + ": " : ""}${fns(results.length)} of ours against ${fns(srcUnits.length)} of the source: ` +
    `${count("fail")} fail, ${count("open") ? `${count("open")} open, ` : ""}${count("warn")} warn, ${count("reviewed")} reviewed, ${count("pass")} pass`;
  console.log(`similarity: ${level.toUpperCase()}  ${line}${show ? "" : " (blind: the source is named src#<n>)"}`);
  const top = Number(args.top ?? 40);
  for (const x of results.slice(0, top)) {
    if ((x.level === "pass" || x.level === "reviewed") && !("all" in args)) continue; // OPEN is always shown
    const d = describe(x, srcUnits, show);
    console.log(`${x.level.toUpperCase().padEnd(5)} ${x.ours.file}:${x.ours.line} ${x.ours.name}  [${x.r?.verdict.why.join(",")}]\n      ${d.text}  ~ ${d.src}${x.note ? `\n      ${x.note}` : ""}`);
  }
  // An open trace that stopped flagging is good news (its rewrite landed, or other code moved
  // what counts as an idiom): it is named and fails nothing, so another thread's change is never
  // stopped by it; the next change to the list deletes it. A reviewed entry gone stale fails.
  const gone = stale.filter((k) => k.open);
  stale = stale.filter((k) => !k.open);
  for (const k of gone)
    console.log(`GONE  ${k.file} ${k.name}: listed as open but no longer flagged; next: delete its entry from .agents/skills/lift/${reviewedFile} in your next change to that list`);
  for (const k of stale) {
    const at = entryLines(readFileSync(join(ROOT, ".agents/skills/lift", reviewedFile), "utf8"), k);
    console.log(`STALE ${k.file} ${k.name}: listed as reviewed but no longer flagged (its code changed or went, or other code made its idiom common); next: delete ${at ? `lines ${at[0]}-${at[1]}, ` : ""}its entry${at ? "," : ""} from .agents/skills/lift/${reviewedFile}`);
  }
  if (reviewedFile === "gpl-trace-reviewed.json" && level === "fail")
    console.log("next: each line above is GPL-side code of ours that can be traced to the source it was written from. In a session of that licence (lift skill § 0), rewrite the function from the behaviour in a structure of our own (its split, its order, its names, its data layout), held by its goldens and labs, then run `make gpl-trace` again. Data a file format or a protocol fixes (a checksum table, a wire layout) is listed in .agents/skills/lift/gpl-trace-reviewed.json with that reason; a trace that waits for its rewrite is listed there as open under its roadmap row (lift skill § 7)");
  else if ((strict || reviewedFile !== "gpl-reviewed.json") && level === "fail")
    console.log(reviewedFile !== "gpl-reviewed.json"
      ? `next: for each line above, decide which side's code was written first (git log --follow on both files); code copied out of a GPL directory into a directory of another licence is rewritten through the clean room (lift skill § The clean-room lift); a shared idiom, or MPL code that a GPL directory took (allowed), is listed in .agents/skills/lift/${reviewedFile} with the reason`
      : `next: for each line above, read OUR function only (never the source) and either rewrite it from the facts in a structure of our own, or, when it is plainly an idiom or a coincidence (a formula, a standard's table, a switch of names), list it in .agents/skills/lift/${reviewedFile} with the reason (lift skill § The audit)`);
  else if (level === "fail")
    console.log("next: rewrite each failing function in a structure of our own (its split, its order, its names, its data), from the facts alone (clean-room answers or the behaviour), then run this again");
  const json = {
    level, line, thresholds: T, blind: !show,
    units: results.filter((x) => x.level !== "pass" || "all" in args).map((x) => ({
      ours: { file: x.ours.file, line: x.ours.line, name: x.ours.name }, level: x.level, why: x.r?.verdict.why ?? [], note: x.note,
      source: describe(x, srcUnits, show).src, scores: x.r && Object.fromEntries(Object.entries(x.r).filter(([k]) => k !== "verdict")) })),
  };
  if (args.json) writeFileSync(args.json, JSON.stringify(json, null, 1) + "\n");
  if (args.md) {
    const rows = json.units.map((u) => `| ${u.level} | \`${u.ours.file}:${u.ours.line}\` ${u.ours.name} | ${u.scores ? fmt(u.scores.struct) : "-"} | ${u.scores ? fmt(u.scores.rename) : "-"} | ${u.scores ? fmt(u.scores.names) : "-"} | ${u.scores?.numbers ?? 0} | ${u.scores?.comments ?? 0} | ${u.source} |`);
    writeFileSync(args.md, `# Similarity: ${level}\n\n${line}.\n\n| Verdict | Ours | struct | rename | names | numbers | comments | nearest |\n| --- | --- | --- | --- | --- | --- | --- | --- |\n${rows.join("\n")}\n`);
  }
  if (args.html) writeFileSync(args.html, htmlReport(results.filter((x) => x.level !== "pass" || "all" in args), srcUnits, show, { level, line }));
  return level === "fail" || stale.length ? 1 : 0;
}


// ---- audit: every MPL file of the tree against every GPL source in the manifest -----------------
const MANIFEST = join(ROOT, ".agents/skills/lift/gpl-sources.json");
const REVIEWED = join(ROOT, ".agents/skills/lift/gpl-reviewed.json");
const TRACE_REVIEWED = join(ROOT, ".agents/skills/lift/gpl-trace-reviewed.json");
const NOT_OURS = ["engine/core/libm/", "third_party/", "build/", "tests/golden/", ".cache/"];
function fetchSource(src, dir) {
  mkdirSync(dir, { recursive: true });
  const git = (...a) => execFileSync("git", ["-C", dir, ...a], { stdio: ["ignore", "ignore", "inherit"] });
  git("init", "-q");
  git("fetch", "-q", "--depth=1", src.repo, src.commit);
  git("checkout", "-q", "FETCH_HEAD");
}
export function manifestSources() {
  return JSON.parse(readFileSync(MANIFEST, "utf8")).sources;
}
function sideFiles(gplSide) {
  const side = new Map();
  return execFileSync("git", ["ls-files"], { cwd: ROOT, encoding: "utf8" }).split("\n")
    .filter((f) => EXT.test(f) && !NOT_OURS.some((x) => f.startsWith(x)))
    .filter((f) => {
      const d = dirname(f) === "tests" ? f : dirname(f); // a test's licence is its own (by prefix)
      if (!side.has(d)) side.set(d, licenceOf(join(ROOT, f)).side);
      return (side.get(d) === "MPL-2.0") !== gplSide;
    });
}
// The files --ours names, a deleted one kept: its entries in the lists are stale.
const namedFiles = (ours) => ours.split(",").filter(Boolean).map((p) => resolve(ROOT, p))
  .flatMap((p) => (existsSync(p) ? walk(p, []) : EXT.test(p) ? [p] : [])).map((f) => relative(ROOT, f))
  .filter((f) => !NOT_OURS.some((x) => f.startsWith(x)));
const cacheDir = (args) => resolve(args.cache ?? join(ROOT, ".cache/gpl-sources"));
const sourceDir = (src, args) => join(cacheDir(args), `${src.name}@${src.commit.slice(0, 12)}`);
// Every source in the cache, before audits that run side by side: two would clone into one place.
function fetchAll(args) {
  for (const src of manifestSources()) if (!existsSync(join(sourceDir(src, args), ".git"))) fetchSource(src, sourceDir(src, args));
  return 0;
}
function audit(args) {
  const cache = cacheDir(args);
  const srcUnits = [];
  for (const src of manifestSources()) {
    const dir = sourceDir(src, args);
    if (!existsSync(join(dir, ".git"))) {
      if (!("fetch" in args)) {
        console.error(`similarity audit: ${src.name} is not in ${relative(ROOT, cache) || cache}; next: add --fetch to clone it at ${src.commit.slice(0, 12)}`);
        return 2;
      }
      fetchSource(src, dir);
    }
    // An excluded path is a directory (everything under it) or one file.
    const skip = (src.exclude ?? []).map((x) => join(dir, x));
    for (const f of walk(dir, []).filter((f) => !skip.some((x) => f === x || f.startsWith(x + "/")))) for (const u of units(readFileSync(f, "latin1"), `${src.name}/${relative(dir, f)}`)) srcUnits.push(src.forkOf ? Object.assign(u, { fork: true }) : u);
  }
  // --side=gpl is the trace audit: our GPL directories are rewrites of these same sources, and a
  // rewrite must not be traceable to what it was written from (lift skill § 7).
  const gplSide = args.side === "gpl";
  if (args.side !== undefined && args.side !== "gpl" && args.side !== "mpl") {
    console.error(`similarity audit: unknown --side "${args.side}"; next: --side=mpl (the default) or --side=gpl`);
    return 2;
  }
  const isMpl = (f) => licenceOf(join(ROOT, f)).side === "MPL-2.0";
  const named = args.ours ? namedFiles(args.ours) : null;
  const other = (named ?? []).filter((f) => isMpl(f) === gplSide);
  if (other.length && !gplSide) console.log(`similarity audit: skipping ${other.length} file(s) on the GPL side (${other[0]}...): they are held by --side=gpl (make gpl-trace)`);
  const mine = named ? named.filter((f) => !other.includes(f)) : sideFiles(gplSide);
  if (named && !mine.length) { console.log(`similarity audit: none of the files named is on the ${gplSide ? "GPL" : "MPL"} side; nothing to compare`); return 0; }
  // An audit of a few files still reads its whole side: what counts as an idiom is counted over
  // every unit of ours, so a file scores alone as it does in the whole run.
  // It scores the listed units with them: any change can make an entry stale.
  const listFile = gplSide ? TRACE_REVIEWED : REVIEWED;
  const reviewed = existsSync(listFile) ? JSON.parse(readFileSync(listFile, "utf8")).reviewed ?? [] : [];
  const key = (u) => `${u.file}|${u.name}`;
  const byKey = new Map(reviewed.map((k) => [key(k), k]));
  const only = new Set(mine);
  const pick = named && ((u) => only.has(u.file) || byKey.has(key(u)));
  const ourUnits = (pick ? sideFiles(gplSide) : mine).flatMap((f) => units(readFileSync(join(ROOT, f), "latin1"), f));
  let results = compare(ourUnits, srcUnits, pick, true);
  // A warn or a fail a person has looked at and found a coincidence is listed, with the reason;
  // anything else that is not a pass stops the audit. A unit that rises above its listed level
  // is new again. On the GPL side an entry may be `open`: a known trace not yet rewritten, with
  // the roadmap row that owns it; it prints on every run and fails nothing until it is gone.
  const rank = { pass: 0, warn: 1, fail: 2 };
  for (const x of results) {
    const k = byKey.get(key(x.ours));
    if (x.level !== "pass" && k && rank[x.level] <= rank[k.level]) { x.level = k.open ? "open" : "reviewed"; if (gplSide) x.note = k.open && k.row ? `open: waits for its rewrite under ${k.row} (docs/goals/${k.row}.md)` : k.why; }
  }
  if ("write-open" in args) return writeOpen(results, reviewed, args["write-open"]);
  const held = new Set(results.filter((x) => x.level === "reviewed" || x.level === "open").map((x) => key(x.ours)));
  const stale = reviewed.filter((k) => !held.has(key(k)));
  if (named) results = results.filter((x) => only.has(x.ours.file) || x.level === "fail" || x.level === "warn");
  return report(results, srcUnits, args, {
    title: `${mine.length} ${gplSide ? "GPL" : "MPL"} files against ${manifestSources().map((s) => s.name).join(", ")}`,
    stale, strict: true, reviewedFile: gplSide ? "gpl-trace-reviewed.json" : "gpl-reviewed.json",
  });
}
// The trace audit's first list (and its refresh after a threshold change): every unit flagged and
// not yet listed becomes an `open` entry under the row given, the listed ones kept as they are.
function writeOpen(results, reviewed, row) {
  const have = new Set(reviewed.map((k) => `${k.file}|${k.name}`));
  const rank = { warn: 1, fail: 2 };
  const add = new Map();
  for (const x of results) {
    if (x.level !== "warn" && x.level !== "fail") continue;
    const k = `${x.ours.file}|${x.ours.name}`;
    if (have.has(k)) { console.error(`similarity audit: ${k} rose above its listed level; next: raise its level in gpl-trace-reviewed.json by hand, with the reason`); return 1; }
    const e = add.get(k);
    if (!e || rank[x.level] > rank[e.level]) add.set(k, { file: x.ours.file, name: x.ours.name, level: x.level, open: true, row: row || undefined, why: x.r.verdict.why.join(", ") });
  }
  const all = [...reviewed, ...add.values()].sort((a, b) => a.file.localeCompare(b.file) || a.name.localeCompare(b.name));
  const doc = JSON.parse(readFileSync(TRACE_REVIEWED, "utf8"));
  writeFileSync(TRACE_REVIEWED, JSON.stringify({ ...doc, reviewed: all }, null, 2) + "\n");
  console.log(`similarity audit: ${add.size} open entr${add.size === 1 ? "y" : "ies"} added to .agents/skills/lift/gpl-trace-reviewed.json (${all.length} listed)`);
  return 0;
}

// ---- tree: our own code across the licence line ---------------------------------------------
// The tree's GPL directories are GPL source too (lift skill § 1): code copied out of them into a
// directory of another licence is the same taint as code copied from a classic game. Three pairs,
// each held like the audit (strict, a reviewed list): MPL-2.0 files against the GPL-2.0-or-later
// directories, MPL-2.0 against GPL-3.0-or-later, and GPL-2.0-or-later against GPL-3.0-or-later
// (either way: the scores cover either function of a pair). Both sides are ours, so the report
// names both. A pair with an empty side is skipped.
const TREE_REVIEWED = join(ROOT, ".agents/skills/lift/tree-reviewed.json");
// Both sides are written by the same hands over the same engine: the names (the engine's API),
// the comments (one house style) and the control flow alone are shared by honest code everywhere,
// so here only the shape with every name blanked (struct, translation) and runs of distinctive
// constants (numbers) decide; the others stay in the report as context. A long common run alone
// fails only when it also covers a quarter of either function: a 200-token run inside a 3000-token
// program's main is the program's scaffold.
export function treeVerdict(r) {
  const why = [];
  if ((r.struct >= T.fail && r.structTokens >= T.failTokens) || (r.structTokens >= T.failRun && r.struct >= T.warn)) why.push("struct");
  if (r.numbers >= T.failNumbers) why.push("numbers");
  if (r.skeleton >= 0.7 && r.skeletonSteps >= 30 && r.struct >= 0.2 && r.structTokens >= 80 && r.rename >= 0.85) why.push("translation");
  if (why.length) return { level: "fail", why };
  if (r.struct >= T.warn && r.structTokens >= T.warnTokens) why.push("struct");
  if (r.numbers >= T.warnNumbers) why.push("numbers");
  return { level: why.length ? "warn" : "pass", why };
}
export function treeSides(files) {
  const side = new Map(), out = new Map();
  for (const f of files) {
    const d = dirname(f) === "tests" ? f : dirname(f);
    if (!side.has(d)) side.set(d, licenceOf(join(ROOT, f)).side);
    const s = side.get(d);
    if (!out.has(s)) out.set(s, []);
    out.get(s).push(f);
  }
  return out;
}
// The units a run of some files scores: those files', the listed ones, and every unit that shares
// a run that counts (no idiom) or constants with a listed unit of the other side, for an entry may
// name either half of its pair. Nothing else can hold an entry, so stale reads as in the whole run.
function treePick(only, byKey, key, srcUnits) {
  const listed = srcUnits.filter((u) => byKey.has(key(u)));
  const runs = new Set(listed.flatMap((u) => [...runsOf(u)])), nums = new Set(listed.flatMap((u) => [...numberRuns(u.numbers)]));
  return (u, common) => only.has(u.file) || byKey.has(key(u)) || runsOf(u).some((g) => !common[g] && runs.has(g)) ||
    [...numberRuns(u.numbers)].some((g) => nums.has(g));
}
export const TREE_PAIRS = [["MPL-2.0", "GPL-2.0-or-later"], ["MPL-2.0", "GPL-3.0-or-later"], ["GPL-2.0-or-later", "GPL-3.0-or-later"]];
function tree(args) {
  const files = execFileSync("git", ["ls-files"], { cwd: ROOT, encoding: "utf8" }).split("\n")
    .filter((f) => EXT.test(f) && !NOT_OURS.some((x) => f.startsWith(x)) && existsSync(join(ROOT, f)));
  const sides = treeSides(files);
  const read = (list) => list.flatMap((f) => units(readFileSync(join(ROOT, f), "latin1"), f));
  const unitsOf = new Map();
  const get = (s) => { if (!unitsOf.has(s)) unitsOf.set(s, read(sides.get(s) ?? [])); return unitsOf.get(s); };
  const reviewed = existsSync(TREE_REVIEWED) ? JSON.parse(readFileSync(TREE_REVIEWED, "utf8")).reviewed ?? [] : [];
  const key = (u) => `${u.file}|${u.name}`;
  const byKey = new Map(reviewed.map((k) => [key(k), k]));
  const only = args.ours ? new Set(namedFiles(args.ours)) : null;
  let results = [];
  const srcAll = [], titles = [];
  const run = (ours, src, back = false) => { // back: the changed files alone, held the other way
    const base = srcAll.length;
    srcAll.push(...get(src));
    const pick = only && (back ? (u) => only.has(u.file) : treePick(only, byKey, key, get(src)));
    for (const x of compare(get(ours), get(src), pick)) {
      x.r &&= { ...x.r, verdict: treeVerdict(x.r) };
      results.push({ ...x, level: x.r?.verdict.level ?? "pass", src: x.src >= 0 ? x.src + base : -1, pair: `${ours} vs ${src}` });
    }
  };
  for (const [ours, src] of TREE_PAIRS) {
    if (!sides.get(ours)?.length || !sides.get(src)?.length) { titles.push(`${ours} against ${src}: skipped (no ${sides.get(ours)?.length ? src : ours} code)`); continue; }
    run(ours, src);
    // a change on the higher side is held against the lower too: GPL-3.0 code taken into a
    // GPL-2.0 module shows only when the GPL-2.0 file is the one that changed
    if (only && ours !== "MPL-2.0") run(src, ours, true);
    titles.push(`${sides.get(ours).length} ${ours} files against ${sides.get(src).length} ${src}`);
  }
  const rank = { pass: 0, warn: 1, fail: 2 };
  // An entry marked `open` is a known hit not yet settled (the GPL side came first): printed on
  // every run as OPEN, never failing a change that does not touch it, until it is rewritten
  // through the clean room (then its entry goes) or found to be an idiom (then it says why).
  // A pair is found from either side (the changed files' run puts the changed unit as ours, the
  // whole tree's puts the lower tier's), so an entry names the unit on either side of it.
  const sidesOf = (x) => [key(x.ours), ...(x.src >= 0 ? [key(srcAll[x.src])] : [])];
  for (const x of results) {
    const k = sidesOf(x).map((s) => byKey.get(s)).find(Boolean);
    if (x.level !== "pass" && k && rank[x.level] <= rank[k.level]) { x.level = k.open ? "open" : "reviewed"; x.note = k.why; }
  }
  const held = new Set(results.filter((x) => x.level === "reviewed" || x.level === "open").flatMap(sidesOf));
  const stale = reviewed.filter((k) => !held.has(key(k)));
  if (only) results = results.filter((x) => only.has(x.ours.file) || x.level === "fail");
  // A warn is listed, never fatal: our own code shares more than a game's source does.
  return report(results, srcAll, args, { title: titles.join("; "), stale, strict: false, reviewedFile: "tree-reviewed.json", showAll: true });
}

// ---- selftest: a ladder of disguises over one function, and honest rewrites -------------------
export const FIXTURE_SOURCE = `
/* spread the samples over the bins, counting the ones outside the range */
int fill_histogram(const float *samples, int count, float lo, float hi, int *bins, int nbins, int *outside)
{
    int i, b;
    float scale;
    if (hi <= lo || nbins <= 0)
        return 0;
    scale = nbins / (hi - lo);
    for (b = 0; b < nbins; b++)
        bins[b] = 0;
    *outside = 0;
    for (i = 0; i < count; i++) {
        float v = samples[i];
        if (v < lo || v >= hi) {
            (*outside)++;
            continue;
        }
        b = (int)((v - lo) * scale);
        if (b >= nbins)
            b = nbins - 1;
        bins[b]++;
    }
    return count - *outside;
}
static const float ramp_table[12] = {0.031f, 0.072f, 0.118f, 0.169f, 0.227f, 0.291f, 0.362f, 0.441f, 0.529f, 0.627f, 0.736f, 0.857f};
`;
export const LADDER = [
  ["verbatim copy", "fail", FIXTURE_SOURCE],
  ["renamed and reformatted", "fail", `
namespace ge::stats {
auto bucketize(const double* xs, int n, double low, double high, int* counts, int slots, int* dropped) -> int {
  int k, s; double inv;
  if (high <= low || slots <= 0) { return 0; }
  inv = slots / (high - low);
  for (s = 0; s < slots; s++) { counts[s] = 0; }
  *dropped = 0;
  for (k = 0; k < n; k++) { double x = xs[k];
    if (x < low || x >= high) { (*dropped)++; continue; }
    s = (int)((x - low) * inv);
    if (s >= slots) { s = slots - 1; }
    counts[s]++; }
  return n - *dropped;
}
}  // namespace ge::stats
`],
  ["renamed, statements reordered", "fail", `
int bucketize(const double* xs, int n, double low, double high, int* counts, int slots, int* dropped) {
  if (high <= low || slots <= 0) return 0;
  *dropped = 0;
  for (int s = 0; s < slots; s++) counts[s] = 0;
  double inv = slots / (high - low);
  for (int k = 0; k < n; k++) {
    double x = xs[k];
    if (x < low || x >= high) { (*dropped)++; continue; }
    int s = (int)((x - low) * inv);
    if (s >= slots) s = slots - 1;
    counts[s]++;
  }
  return n - *dropped;
}
`],
  ["the table copied with new names", "fail", `
constexpr float kEaseCurve[12] = {0.031f, 0.072f, 0.118f, 0.169f, 0.227f, 0.291f, 0.362f, 0.441f, 0.529f, 0.627f, 0.736f, 0.857f};
`],
  ["rewritten from the behaviour", "pass", `
// The histogram of a sample set: each bin's count, and how many samples fell outside [lo, hi).
struct Histogram {
  std::vector<int> bins;
  int outside = 0;
};
Histogram histogram_of(std::span<const double> samples, double lo, double hi, int bin_count) {
  Histogram h;
  h.bins.assign(std::max(bin_count, 0), 0);
  if (bin_count <= 0 || !(lo < hi)) return h;
  const double width = (hi - lo) / bin_count;
  for (double v : samples) {
    if (!(v >= lo && v < hi)) { ++h.outside; continue; }
    const int at = std::min(bin_count - 1, static_cast<int>((v - lo) / width));
    ++h.bins[static_cast<size_t>(at)];
  }
  return h;
}
`],
  ["unrelated code", "pass", `
uint32_t mix_hash(uint32_t seed, const uint8_t* bytes, size_t length) {
  uint32_t h = seed ^ 2166136261u;
  for (size_t i = 0; i < length; ++i) {
    h ^= bytes[i];
    h *= 16777619u;
  }
  h ^= h >> 15;
  return h;
}
`],
];
function selftest() {
  let ok = true;
  const src = units(FIXTURE_SOURCE, "source.c");
  if (src.length !== 2 || src[0].name !== "fill_histogram")
    (console.error(`similarity selftest: the source splits into ${src.map((u) => u.name).join(", ")}, not fill_histogram and (file scope)`), (ok = false));
  for (const [what, want, code] of LADDER) {
    const res = compare(units(code, "ours.cpp"), src);
    const got = res.some((x) => x.level === "fail") ? "fail" : res.some((x) => x.level === "warn") ? "warn" : "pass";
    if (got !== want) {
      const r = res.map((x) => `${x.ours.name}: ${x.level} ${JSON.stringify(x.r && { struct: fmt(x.r.struct), names: fmt(x.r.names), numbers: x.r.numbers, skeleton: fmt(x.r.skeleton) })}`);
      console.error(`similarity selftest: "${what}" is ${got}, want ${want}: ${r.join("; ")}`);
      ok = false;
    }
  }
  const head = units("struct A { int x; A(int v) : x(v), y{2} { f(); } int get() const noexcept { return x; } };", "a.cpp");
  const names = head.filter((u) => u.name !== "(file scope)").map((u) => u.name).join(",");
  if (names !== "A,get") (console.error(`similarity selftest: headers read as "${names}", want "A,get"`), (ok = false));
  // tree: the same ladder judged by the tree's verdict (names and comments never decide alone)
  for (const [what, want, code] of LADDER) {
    const res = compare(units(code, "ours.cpp"), src).map((x) => (x.r ? treeVerdict(x.r).level : "pass"));
    const got = res.includes("fail") ? "fail" : res.includes("warn") ? "warn" : "pass";
    if ((want === "fail") !== (got === "fail")) (console.error(`similarity selftest: tree verdict of "${what}" is ${got}, want ${want === "fail" ? "fail" : "no fail"}`), (ok = false));
  }
  const shared = { struct: 0.05, structTokens: 12, names: 0.9, namesTokens: 200, numbers: 0, comments: 9, skeleton: 0.9, skeletonSteps: 40, rename: 1 };
  if (treeVerdict(shared).level !== "pass") (console.error("similarity selftest: shared names and comments alone fail the tree's verdict"), (ok = false));
  const sides = treeSides(["engine/core/prng.hpp", "genres/shooter/aim_help.cpp", "tests/shooter_aim_test.cpp", "tests/core_prng_test.cpp"]);
  if ((sides.get("MPL-2.0") ?? []).length !== 2 || (sides.get("GPL-2.0-or-later") ?? []).length !== 2)
    (console.error(`similarity selftest: the tree's sides are ${JSON.stringify([...sides])}`), (ok = false));
  const list = JSON.stringify({ about: "x", reviewed: [{ file: "a.cpp", name: "f", level: "warn" }, { file: "b.cpp", name: "g", level: "fail" }] }, null, 2);
  const at = entryLines(list, { file: "b.cpp", name: "g" });
  if (at?.join() !== "9,13" || entryLines(list, { file: "b.cpp", name: "f" }) !== null)
    (console.error(`similarity selftest: an entry's lines read as ${at}, want 9,13`), (ok = false));
  if (ok) console.log("similarity selftest: ok");
  return ok;
}

const [cmd, ...rest] = process.argv.slice(2);
const args = Object.fromEntries(rest.map((a) => {
  const m = a.match(/^--([\w-]+)(?:=(.*))?$/);
  if (!m) { console.error(`similarity: unknown argument "${a}"; next: node tools/similarity.mjs compare --source=<path> --ours=<path>`); process.exit(2); }
  return [m[1], m[2] ?? ""];
}));
if (process.argv[1] && resolve(process.argv[1]) === resolve(new URL(import.meta.url).pathname)) {
  if (args.fail) T.fail = Number(args.fail);
  if (args.warn) T.warn = Number(args.warn);
  if (cmd === "compare") process.exit(run(args));
  else if (cmd === "audit") process.exit(audit(args));
  else if (cmd === "tree") process.exit(tree(args));
  else if (cmd === "fetch") process.exit(fetchAll(args));
  else if (cmd === "side") { // the files of --ours on the GPL side, comma-separated (precheck)
    const list = (args.ours ?? "").split(",").filter((f) => f && EXT.test(f) && !NOT_OURS.some((x) => f.startsWith(x)) && licenceOf(join(ROOT, f)).side !== "MPL-2.0");
    if (list.length) console.log(list.join(","));
    process.exit(0);
  }
  else if (cmd === "selftest") process.exit(selftest() ? 0 : 1);
  else {
    console.error("similarity: unknown command; next: node tools/similarity.mjs compare --source=<path> --ours=<path> (or selftest)");
    process.exit(2);
  }
}
