#!/usr/bin/env node
// Resemblance check: our C++ against another code base's C or C++, for a licence audit.
//
// Finds the places in OUR files that look like a source tree we may not copy from, four ways:
//   struct   token runs with every name blanked (renamed copies: same statements, same constants)
//   names    token runs with names kept, case and underscores folded (copies that kept the names)
//   numbers  runs of numeric literals alone (tables: normals, palettes, ramps, wave shapes)
//   comments runs of comment words (comments carried over)
// and one list: the source's function names whose words reappear in our identifiers.
// Runs are fingerprinted by winnowing (k-grams, the smallest hash of each window), so a match
// survives reformatting, a C-to-C++ rewrite of the punctuation and a change of names.
//
//   node tools/resemblance.mjs --source=<dir>[,<dir>...] [--ours=<path>[,<path>...]]
//        [--exclude=<prefix>,...] [--min=<tokens>] [--json=<file>] [--top=<n>]
//
// --source  the tree(s) to compare against, read-only; nothing of them is written anywhere but
//           the report, which names their files and lines: keep it out of the tree and out of
//           any clean room's crossing folder (.agents/skills/clean-room/SKILL.md § The audit).
// --ours    our files or directories (default: every tracked C/C++ file outside the vendored
//           and generated ones).
// --min     the shortest run reported, in tokens of the struct form (default 70).
// The exit code is 0; the report is information for a person deciding what to rewrite.
//
// ge:summary Resemblance check of our C++ against a source tree: winnowed token, name, number
// ge:summary and comment runs
// ge:keywords resemblance, clone-detection, winnowing, licence-audit, clean-room, similarity
// ge:skill clean-room

import { execFileSync } from "node:child_process";
import { readFileSync, readdirSync, statSync, writeFileSync } from "node:fs";
import { join, relative, resolve } from "node:path";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const args = Object.fromEntries(
  process.argv.slice(2).map((a) => {
    const m = a.match(/^--([\w-]+)(?:=(.*))?$/);
    if (!m) throw new Error(`resemblance: unknown argument "${a}". next: use --source=<dir>`);
    return [m[1], m[2] ?? "1"];
  }),
);
if (!args.source) {
  console.error("resemblance: no --source given. next: --source=<dir> names the tree to compare against");
  process.exit(2);
}
const MIN = Number(args.min ?? 70);
const TOP = Number(args.top ?? 60);
const K = { struct: 24, names: 16, numbers: 10, comments: 12 };
const W = { struct: 6, names: 6, numbers: 4, comments: 4 };
const MIN_OF = { struct: MIN, names: Math.round(MIN * 0.6), numbers: 16, comments: 20 };
const POPULAR = 12; // a fingerprint in more source files than this is boilerplate
const EXT = /\.(c|h|cc|cpp|hpp|hh|inc|inl)$/i;
const DEFAULT_EXCLUDE = ["engine/core/libm/", "third_party/", "build/", "tests/golden/", ".cache/"];
const exclude = [...DEFAULT_EXCLUDE, ...(args.exclude ? args.exclude.split(",") : [])];

// ---- the lexer: one token list per file, each token with its line -------------------------
const DROP = new Set([
  "const", "constexpr", "consteval", "static", "inline", "noexcept", "auto", "register", "extern",
  "volatile", "std", "this", "typename", "template", "mutable", "explicit", "override", "final",
  "public", "private", "protected", "virtual", "friend", "namespace", "using", "restrict",
  "[[nodiscard]]", "nodiscard", "maybe_unused",
]);
const KEEP = new Set([
  "if", "else", "for", "while", "do", "return", "break", "continue", "switch", "case", "default",
  "sizeof", "goto",
]);
const ZERO = new Set(["NULL", "nullptr", "false", "qfalse"]);
const ONE = new Set(["true", "qtrue"]);
const WORD_SPLIT = /[A-Z]?[a-z]+|[A-Z]+(?![a-z])|\d+/g;
const fold = (id) => id.toLowerCase().replace(/_/g, "");

function canonNumber(t) {
  let s = t.replace(/['_]/g, "").replace(/(?<![xX][0-9a-fA-F]*)[fFlLuU]+$/, "").replace(/[uUlL]+$/, "");
  const v = /^0[xX]/.test(s) ? parseInt(s, 16) : /^0[0-7]+$/.test(s) ? parseInt(s, 8) : Number(s);
  return Number.isFinite(v) ? String(v) : s;
}

function lex(text) {
  const toks = []; // {k: kind, v: value, line}
  const comments = []; // {w: word, line}
  let i = 0;
  let line = 1;
  const n = text.length;
  const pushWords = (s, l0) => {
    let l = l0;
    for (const part of s.split("\n")) {
      for (const w of part.toLowerCase().match(/[a-z][a-z0-9']+/g) ?? []) comments.push({ w, line: l });
      l++;
    }
  };
  while (i < n) {
    const c = text[i];
    if (c === "\n") { line++; i++; continue; }
    if (c === " " || c === "\t" || c === "\r" || c === "\f" || c === "\\") { i++; continue; }
    if (c === "/" && text[i + 1] === "/") {
      const e = text.indexOf("\n", i);
      const end = e < 0 ? n : e;
      pushWords(text.slice(i + 2, end), line);
      i = end;
      continue;
    }
    if (c === "/" && text[i + 1] === "*") {
      const e = text.indexOf("*/", i + 2);
      const end = e < 0 ? n : e + 2;
      const body = text.slice(i + 2, end - 2);
      pushWords(body, line);
      line += (body.match(/\n/g) ?? []).length;
      i = end;
      continue;
    }
    if (c === "#") { // preprocessor: an include says nothing; the rest is tokenized
      const m = /^#\s*(include|pragma|if|ifdef|ifndef|endif|else|elif|undef|error|line)\b[^\n]*/.exec(text.slice(i, i + 400));
      if (m) { i += m[0].length; continue; }
      i++;
      continue;
    }
    if (c === '"' || c === "'") {
      let j = i + 1;
      while (j < n && text[j] !== c) { if (text[j] === "\\") j++; if (text[j] === "\n") line++; j++; }
      toks.push({ k: "s", v: c === '"' ? "STR" : "CHR", line });
      i = j + 1;
      continue;
    }
    const num = /^(?:0[xX][0-9a-fA-F']+[uUlL]*|(?:\d[\d']*\.?[\d']*|\.\d+)(?:[eE][+-]?\d+)?[fFlLuU]*)/.exec(text.slice(i, i + 40));
    if (num && /[\d.]/.test(c) && !(c === "." && !/\d/.test(text[i + 1]))) {
      toks.push({ k: "n", v: canonNumber(num[0]), line });
      i += num[0].length;
      continue;
    }
    const id = /^[A-Za-z_]\w*/.exec(text.slice(i, i + 200));
    if (id) {
      // R"(...)" raw strings
      if ((id[0] === "R" || id[0].endsWith("R")) && text[i + id[0].length] === '"') {
        const open = text.indexOf("(", i);
        const delim = text.slice(i + id[0].length + 1, open);
        const e = text.indexOf(")" + delim + '"', open);
        const end = e < 0 ? n : e + delim.length + 2;
        line += (text.slice(i, end).match(/\n/g) ?? []).length;
        toks.push({ k: "s", v: "STR", line });
        i = end;
        continue;
      }
      toks.push({ k: "i", v: id[0], line });
      i += id[0].length;
      continue;
    }
    const op = /^(?:->\*?|::|<<=|>>=|<=>|\+\+|--|&&|\|\||[-+*/%&|^!=<>]=|<<|>>|\.\.\.|[^\s])/.exec(text.slice(i, i + 4));
    toks.push({ k: "o", v: op[0], line });
    i += op[0].length;
  }
  return { toks, comments };
}

// One file's streams: struct, names, numbers (values with lines), comments.
function streams(text) {
  const { toks, comments } = lex(text);
  const out = []; // normalized tokens: {s: struct form, nm: names form, line}
  for (let t = 0; t < toks.length; t++) {
    const { k, v, line } = toks[t];
    if (k === "i" && DROP.has(v)) continue;
    if (k === "o" && (v === "{" || v === "}")) continue;
    if (k === "o" && v === "::") { // ge::core::f -> f
      if (out.length && out[out.length - 1].qual) out.pop();
      continue;
    }
    if (k === "i" && toks[t + 1]?.v === "::") { out.push({ s: "I", nm: v, line, qual: true }); continue; }
    if (k === "o" && v === "->") { out.push({ s: ".", nm: ".", line }); continue; }
    if (k === "i" && ZERO.has(v)) { out.push({ s: "0", nm: "0", line }); continue; }
    if (k === "i" && ONE.has(v)) { out.push({ s: "1", nm: "1", line }); continue; }
    if (k === "i") { out.push({ s: KEEP.has(v) ? v : "I", nm: KEEP.has(v) ? v : fold(v), line }); continue; }
    if (k === "n") { out.push({ s: "#" + v, nm: "#" + v, line }); continue; }
    out.push({ s: v, nm: v, line });
  }
  const numbers = toks.filter((t) => t.k === "n" && !/^(0|1|2|-1)$/.test(t.v)).map((t) => ({ s: t.v, line: t.line }));
  const words = comments.map((c) => ({ s: c.w, line: c.line }));
  const idents = toks.filter((t) => t.k === "i").map((t) => t.v);
  return {
    struct: out.map((o) => ({ s: o.s, line: o.line })),
    names: out.map((o) => ({ s: o.nm, line: o.line })),
    numbers,
    comments: words,
    idents,
  };
}

// ---- winnowing ------------------------------------------------------------------------------
const intern = new Map();
const tokId = (s) => {
  let v = intern.get(s);
  if (v === undefined) { v = (intern.size * 2654435761) >>> 0; intern.set(s, v); }
  return v;
};
function fingerprints(stream, k, w) {
  const len = stream.length - k + 1;
  if (len <= 0) return [];
  const ids = stream.map((t) => tokId(t.s));
  const hs = new Uint32Array(len);
  const minDistinct = Math.ceil(k / 3); // a run of few kinds of token (a list of strings) is no evidence
  for (let p = 0; p < len; p++) {
    let h = 2166136261;
    const kinds = new Set();
    for (let q = 0; q < k; q++) { h = Math.imul(h ^ ids[p + q], 16777619); kinds.add(ids[p + q]); }
    hs[p] = kinds.size < minDistinct ? 0xffffffff : h >>> 0;
  }
  const fp = [];
  let last = -1;
  for (let p = 0; p + w <= len; p++) {
    let m = p;
    for (let q = p + 1; q < p + w; q++) if (hs[q] <= hs[m]) m = q;
    if (m !== last && hs[m] !== 0xffffffff) { fp.push([hs[m], m]); last = m; }
  }
  if (len < w) fp.push([hs[0], 0]);
  return fp;
}

// ---- the files ------------------------------------------------------------------------------
function walk(dir, acc) {
  for (const e of readdirSync(dir, { withFileTypes: true })) {
    if (e.name.startsWith(".")) continue;
    const p = join(dir, e.name);
    if (e.isDirectory()) walk(p, acc);
    else if (EXT.test(e.name)) acc.push(p);
  }
  return acc;
}
function ourFiles() {
  let list;
  if (args.ours) {
    list = args.ours.split(",").flatMap((p) => {
      const abs = resolve(ROOT, p);
      return statSync(abs).isDirectory() ? walk(abs, []) : [abs];
    }).map((p) => relative(ROOT, p));
  } else {
    list = execFileSync("git", ["ls-files"], { cwd: ROOT, encoding: "utf8" }).split("\n").filter((f) => EXT.test(f));
  }
  return list.filter((f) => !exclude.some((x) => f.startsWith(x)));
}

const sources = args.source.split(",").map((d) => resolve(d));
const srcFiles = sources.flatMap((d) => walk(d, []).map((p) => ({ abs: p, name: relative(join(d, ".."), p) })));
const MODES = ["struct", "names", "numbers", "comments"];
const index = Object.fromEntries(MODES.map((m) => [m, new Map()])); // hash -> [[fileIdx, pos]]
const srcStreams = [];
const srcFuncs = new Map(); // folded words of a source function name -> name
const FUNC_DEF = /^[A-Za-z_][\w\s\*]*?\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:\{|$)/gm;

srcFiles.forEach((f, fi) => {
  const text = readFileSync(f.abs, "latin1");
  const st = streams(text);
  srcStreams.push({ struct: st.struct.map((t) => t.line), names: st.names.map((t) => t.line), numbers: st.numbers.map((t) => t.line), comments: st.comments.map((t) => t.line) });
  for (const m of MODES) {
    const seen = new Set();
    for (const [h, p] of fingerprints(st[m], K[m], W[m])) {
      let l = index[m].get(h);
      if (!l) index[m].set(h, (l = []));
      if (!seen.has(h)) { l.push([fi, p]); seen.add(h); }
    }
  }
  for (const mm of text.matchAll(FUNC_DEF)) {
    const name = mm[1];
    if (KEEP.has(name)) continue;
    const words = (name.replace(/^[A-Z][A-Z0-9]?_/, "").match(WORD_SPLIT) ?? []).map((w) => w.toLowerCase());
    if (words.length < 2 || words.join("").length < 9) continue;
    const key = words.join("_");
    if (!srcFuncs.has(key)) srcFuncs.set(key, { name, file: f.name, line: text.slice(0, mm.index).split("\n").length });
  }
});
for (const m of MODES) for (const [h, l] of index[m]) if (new Set(l.map((x) => x[0])).size > POPULAR) index[m].delete(h);

// ---- matching -------------------------------------------------------------------------------
const findings = [];
const nameHits = [];
// Our side first: a run that recurs across many of OUR files is an idiom of the language (a cross
// product, a loop over three axes), not evidence of copying.
const OURS_POPULAR = Number(args["ours-popular"] ?? 6);
const ours = [];
const ourCount = Object.fromEntries(MODES.map((m) => [m, new Map()]));
for (const file of ourFiles()) {
  let text;
  try { text = readFileSync(join(ROOT, file), "utf8"); } catch { continue; }
  const st = streams(text);
  const fps = {};
  for (const m of MODES) {
    fps[m] = fingerprints(st[m], K[m], W[m]).filter(([h]) => index[m].has(h));
    for (const h of new Set(fps[m].map((x) => x[0]))) ourCount[m].set(h, (ourCount[m].get(h) ?? 0) + 1);
  }
  ours.push({ file, st, fps });
}
for (const { file, st, fps } of ours) {
  for (const m of MODES) {
    const k = K[m];
    const hits = new Map(); // srcFile -> [[ourPos, srcPos]]
    for (const [h, p] of fps[m]) {
      if (ourCount[m].get(h) > OURS_POPULAR) continue;
      const l = index[m].get(h);
      if (!l) continue;
      for (const [fi, sp] of l) {
        let a = hits.get(fi);
        if (!a) hits.set(fi, (a = []));
        a.push([p, sp]);
      }
    }
    for (const [fi, a] of hits) {
      a.sort((x, y) => x[0] - y[0] || x[1] - y[1]);
      // merge into regions that advance on both sides
      let cur = null;
      const flush = () => {
        if (!cur) return;
        const len = Math.min(cur.o1 - cur.o0, cur.s1 - cur.s0);
        if (len >= MIN_OF[m]) {
          const ol = st[m];
          const sl = srcStreams[fi][m];
          findings.push({
            mode: m,
            ours: file,
            oursLines: [ol[cur.o0].line, ol[Math.min(cur.o1 - 1, ol.length - 1)].line],
            source: srcFiles[fi].name,
            sourceLines: [sl[cur.s0], sl[Math.min(cur.s1 - 1, sl.length - 1)]],
            tokens: len,
            fingerprints: cur.n,
          });
        }
        cur = null;
      };
      for (const [o, s] of a) {
        // the same run on both sides: our position and the source's advance together (a diagonal)
        if (cur && o <= cur.o1 + k && s > cur.sl && s <= cur.s1 + 2 * k && Math.abs((s - o) - cur.d) <= 3 * k) {
          cur.o1 = Math.max(cur.o1, o + k);
          cur.s1 = Math.max(cur.s1, s + k);
          cur.sl = s;
          cur.n++;
        } else {
          flush();
          cur = { o0: o, o1: o + k, s0: s, s1: s + k, sl: s, d: s - o, n: 1 };
        }
      }
      flush();
    }
  }
  // names: source function names whose words are one of our identifiers' words
  const seen = new Set();
  for (const id of st.idents) {
    const words = (id.match(WORD_SPLIT) ?? []).map((w) => w.toLowerCase());
    if (words.length < 2) continue;
    const key = words.join("_");
    if (seen.has(key)) continue;
    seen.add(key);
    const f = srcFuncs.get(key);
    if (f) nameHits.push({ ours: file, ident: id, source: f.file, sourceLine: f.line, sourceName: f.name });
  }
}

// One finding per (ours region, mode): keep the longest source match.
findings.sort((a, b) => b.tokens - a.tokens);
const kept = [];
const covered = new Map();
for (const f of findings) {
  const key = `${f.mode}|${f.ours}`;
  const spans = covered.get(key) ?? [];
  if (spans.some(([a, b]) => f.oursLines[0] <= b && f.oursLines[1] >= a)) continue;
  spans.push(f.oursLines);
  covered.set(key, spans);
  kept.push(f);
}
const report = { sources: sources.map((s) => s.split("/").pop()), min: MIN, findings: kept, names: nameHits };
if (args.json) writeFileSync(args.json, JSON.stringify(report, null, 1));
const byMode = Object.fromEntries(MODES.map((m) => [m, kept.filter((f) => f.mode === m).length]));
console.log(`resemblance: ${kept.length} runs (${MODES.map((m) => `${m} ${byMode[m]}`).join(", ")}), ` +
  `${nameHits.length} shared function names, against ${srcFiles.length} source files`);
for (const f of kept.slice(0, TOP)) {
  console.log(`${f.mode.padEnd(8)} ${String(f.tokens).padStart(5)}  ${f.ours}:${f.oursLines.join("-")}  ~  ${f.source}:${f.sourceLines.join("-")}`);
}
