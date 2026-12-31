// THE CLEAN ROOM's checks (`.agents/skills/clean-room/SKILL.md`; `make clean-room ARGS=...`, and
// `make agents-check` runs `check` over the committed record and `selftest`). A clean room turns a
// source our code may not derive from (GPL source for an MPL-2.0 directory, or a licence not
// compatible with GPL-2.0-or-later) into facts in a place the source never leaves; these checks
// hold the documents that cross from the reader to the implementer, and the implementer's own
// disk, to that.
//
//   screen [--source=<source.md>] <answers.md>...
//                              an answer document: no code shape, no source path or line, no
//                              internal identifier, none of the source's names (source.md's
//                              `Names:`), every answer marked read, measured, derived or open
//   questions <questions.md>   a questions file: none of our code pasted, nothing asking for code,
//                              a function's name, a file or a line
//   guard [<dir>...]           the implementer's side: no reader's clone (a `.clean-room-source`
//                              marker) under the checkout, the home folder, the scratchpad or the
//                              shared folder, and no non-Markdown file in a crossing folder
//   check [<dir>]              every record under docs/clean-room/ (default): `questions.md`,
//                              `answers.md` and `source.md` together (and `audit.md` once the
//                              code is audited), each screened
//   licence <path>...          which side of the licence line a path's code is on: GPL (2.0 or 3.0
//                              or later)
//                              when its nearest LICENSE.md (below the root) names it, the same
//                              file tools/check-plugins.mjs reads; MPL-2.0 otherwise. GPL source is
//                              read directly only for code on the GPL side
//   selftest                   the rules against fixtures that must pass and fail
//
// A finding prints `file:line: rule: what was found; next: what to do` and the command exits 1.
// Quoted text a player or a mod sees (a printed message, a setting, a builtin) passes when its line
// says so with `(printed)` or `(seen)`: only the text inside double quotes on that line is spared.
//
// ge:summary Screens clean-room answer and question documents for code, source names and paths,
// ge:summary and guards the implementer's disk against a reader's clone
// ge:keywords clean-room screen reader implementer auditor answers questions guard
// ge:keywords non-gpl provenance taint spec-lint
// ge:skill clean-room
import { existsSync, readFileSync, readdirSync, statSync } from "node:fs";
import { basename, dirname, join, relative, resolve } from "node:path";
import { homedir } from "node:os";

const ROOT = new URL("..", import.meta.url).pathname;
const MARKER = ".clean-room-source";
const SOURCE_KEYS = ["Source", "Release", "Licence", "Names", "Reader", "Date"];

// Source files of any language a reader might name. Markdown, text and data formats are not here:
// a note names our own documents, and a format's file extension (.bsp, .pak) is a fact.
const SOURCE_EXT =
  /\b[\w./-]*\w\.(c|h|cc|cpp|cxx|hpp|hh|hxx|inl|qc|qh|asm|inc|py|java|kt|cs|mm|rs|go|lua|js|ts|gd|shader|glsl|hlsl)\b/;
const SOURCE_DIR = /(^|[\s(`"'])(src|source|code|game|neo|idlib|framework|renderer|sys|server|client)\/\w/;
// Our own tree: a reader may read it and cite it, so its paths are spared before the path rules.
const OURS = /\b(engine|genres|kits|games|tests|tools|docs|porting|cmake|templates|scaffold|consumer-skills|\.agents)\/[\w./-]+/g;
const LINE_REF = /\blines?\s+\d+(\s*[-–]\s*\d+)?\s+(of|in)\b|\bat lines?\s+\d+/i;
// Internal identifiers: PREFIX_Name (two or more letters before the underscore, a capital after),
// a camelCase or PascalCase word with a call's parentheses, any word with `()`, and the member
// spelling `idFoo` common in engines. (A lower-case `x_name` is how settings are spelled, so it passes.)
const IDENT = [
  [/\b[A-Z]{1,4}_[A-Z][a-z]\w*/, "PREFIX_Name identifier"],
  [/\b[a-z]+[A-Z]\w*\(/, "camelCase call"],
  [/\b[A-Z][a-z]+[A-Z]\w*\(/, "PascalCase call"],
  [/\b\w+\(\s*\)/, "a call `name()`"],
  [/\bid[A-Z][a-z]\w+/, "an `idName` class name"],
];
// Code shape: fences, indented code, statements, operators, keywords followed by a parenthesis.
const CODE = [
  [/^\s*```/, "a code fence"],
  [/[{}]\s*$|\)\s*;\s*$|\w\s*=\s*[^=;]+;\s*$/, "a line ending in a brace or a statement's `;`"],
  [/\b(if|for|while|switch|return|sizeof)\s*\([^)]*([=<>!&|+*\/%\[]|\w\s*\()/, "a C keyword with a condition"],
  [/->|::|==|!=|&&|\w\s*\|\|\s*\w|\w\+\+|<<=|>>=|\w\s*(\+=|-=|\*=|\/=)/, "a C operator"],
  [/#\s*(include|define|ifdef|ifndef|pragma)\b/, "a preprocessor line"],
  [/\b(void|int|float|double|unsigned|struct|typedef|char|bool|static)\s+\**[a-z_]\w*\s*(\[\d+\]|=\s*[^=]|;)/, "a C declaration"],
];
// A code span (between a pair of backticks) longer than a name or a short setting line.
const verbatim = (line) => line.split("`").some((seg, i, all) => i % 2 === 1 && i < all.length - 1 && seg.length > 60);

const findings = [];
const find = (file, line, rule, text, next) =>
  findings.push(`${file}:${line}: ${rule}: ${text.trim().slice(0, 100)}; next: ${next}`);

// A record's `source.md`: `Key: value` lines naming what the reader read, kept for the record and
// never read by the implementer. Its `Names:` line lists every spelling of the source's name.
function sourceNames(text) {
  const h = {};
  for (const l of text.split("\n")) {
    const m = l.match(/^([A-Z][a-z]+):\s*(.*)$/);
    if (m && SOURCE_KEYS.includes(m[1])) h[m[1]] = m[2];
  }
  return h;
}

// The line with quoted player-visible text spared, when the line marks it so.
function spare(line) {
  return /\((printed|seen)\)/.test(line) ? line.replace(/"[^"]*"/g, '""') : line;
}

// An answer document. `names` are the source's spellings (from its source.md): none may appear.
function screenText(file, text, names = []) {
  const lines = text.split("\n");
  const before = findings.length;
  let section = null;
  let marked = true;
  const closeSection = (i) => {
    if (section !== null && !marked)
      find(file, section.line, "provenance", `answer ${section.id} marks no fact read, measured, derived or open`, "mark each fact by how it was learnt (a derived fact is re-asked)");
  };
  for (let i = 0; i < lines.length; i++) {
    const raw = lines[i];
    const n = i + 1;
    const m = raw.match(/^##\s+(?:Q\s*)?(\d+)\b/);
    if (m) {
      closeSection(i);
      section = { id: m[1], line: n };
      marked = false;
      continue;
    }
    if (/\b(read|measured|derived|open)\b/i.test(raw)) marked = true;
    const line = spare(raw);
    if (/^( {4}|\t)\S/.test(raw) && i > 0 && lines[i - 1].trim() === "" && !/^\s*([-*]|\d+\.)\s/.test(raw))
      find(file, n, "code", `an indented code block: ${raw}`, "a new reader rewrites the answer as facts in prose; read no further than this line");
    const bare = line.replace(OURS, "");
    for (const [re, what] of CODE)
      if (re.test(line)) {
        find(file, n, "code", `${what}: ${raw}`, "a new reader rewrites the answer as facts in prose; read no further than this line");
        break;
      }
    if (SOURCE_EXT.test(bare) || SOURCE_DIR.test(bare))
      find(file, n, "source-path", raw, "the answer names no file or directory of the source; say what happens, not where");
    if (LINE_REF.test(bare)) find(file, n, "line-ref", raw, "the answer points at no line of the source");
    for (const [re, what] of IDENT)
      if (re.test(line)) {
        find(file, n, "identifier", `${what}: ${raw}`, "name only what a player or a mod sees, and mark such a line (printed) or (seen) with the text in double quotes");
        break;
      }
    if (verbatim(line)) find(file, n, "verbatim", raw, "nothing longer than a name or a number is copied verbatim");
    for (const name of names)
      if (line.toLowerCase().includes(name.toLowerCase()))
        find(file, n, "name", `the source's name \`${name}\`: ${raw}`, "call it `the reference`; only source.md names it, for the record, and the implementer never opens that");
  }
  closeSection(lines.length);
  return findings.length === before;
}

const ASKS_FOR_CODE =
  /\b(which|what|name of the|names? of the)\s+(function|routine|method|class|variable|file|source file|struct)\b|\bline numbers?\b|\bpseudo-?code\b|\b(show|paste|quote|copy)\s+(me\s+)?(the\s+)?(code|source|function|lines?)\b|\bthe (source )?code (for|of|that)\b|\bwalk (me )?through\b/i;

function questionsText(file, text) {
  const before = findings.length;
  text.split("\n").forEach((raw, i) => {
    const line = spare(raw);
    for (const [re, what] of CODE)
      if (re.test(line)) {
        find(file, i + 1, "code", `${what}: ${raw}`, "state our behaviour as claims in words, never our code");
        break;
      }
    if (ASKS_FOR_CODE.test(line))
      find(file, i + 1, "asks-for-code", raw, "ask what happens (numbers, orders, limits, bytes), never for a function, a file, a line or code");
  });
  return findings.length === before;
}

function walk(dir, depth, visit) {
  if (depth < 0) return;
  let entries;
  try {
    entries = readdirSync(dir, { withFileTypes: true });
  } catch {
    return;
  }
  for (const e of entries) {
    const p = join(dir, e.name);
    if (e.name === MARKER) visit(p);
    if (e.isDirectory() && !e.isSymbolicLink() && e.name !== "node_modules" && e.name !== ".cache" && !(e.name === "build" && depth > 0))
      walk(p, depth - 1, visit);
  }
}

function guard(dirs) {
  const roots = dirs.length ? dirs : [ROOT, homedir(), process.env.CLAUDE_SCRATCHPAD, "/mnt/project-files/clean-room", "/tmp"].filter(Boolean);
  const before = findings.length;
  for (const r of roots) {
    if (!existsSync(r)) continue;
    walk(r, 5, (p) => find(p, 1, "clone", "a reader's clone is on this disk", "the reader deletes its clone before it finishes; until it is gone, the implementer stops and tells the person"));
  }
  const crossing = "/mnt/project-files/clean-room";
  if (existsSync(crossing) && (dirs.length === 0 || dirs.includes(crossing)))
    walk2(crossing, (p) => {
      if (!/\.md$/.test(p)) find(p, 1, "crossing", "a file that is not a Markdown document is in the crossing folder", "only questions.md and answers.md cross; the reader removes everything else");
    });
  return findings.length === before;
}

function walk2(dir, visit) {
  for (const e of readdirSync(dir, { withFileTypes: true })) {
    const p = join(dir, e.name);
    if (e.isDirectory()) walk2(p, visit);
    else visit(p);
  }
}

function check(dir) {
  const base = dir || join(ROOT, "docs/clean-room");
  if (!existsSync(base)) return true;
  let ok = true;
  walk2(base, (p) => {
    const rel = relative(ROOT, p);
    if (basename(p) === "answers.md") {
      const src = join(p, "..", "source.md");
      const h = existsSync(src) ? sourceNames(readFileSync(src, "utf8")) : {};
      for (const k of ["Source", "Release", "Licence", "Names"])
        if (!h[k]) (find(relative(ROOT, src), 1, "source", `no \`${k}:\` line`, "the reader writes source.md: Source:, Release:, Licence: and Names: (the skill's § The record)"), (ok = false));
      ok = screenText(rel, readFileSync(p, "utf8"), splitNames(h.Names)) && ok;
    }
    else if (basename(p) === "questions.md") ok = questionsText(rel, readFileSync(p, "utf8")) && ok;
    else if (basename(p) === "audit.md") {
      const src = join(p, "..", "source.md");
      const h = existsSync(src) ? sourceNames(readFileSync(src, "utf8")) : {};
      ok = screenText(rel, readFileSync(p, "utf8"), splitNames(h.Names)) && ok;
    } else if (basename(p) !== "README.md" && basename(p) !== "source.md")
      (find(rel, 1, "record", "a record folder holds only questions.md, answers.md, source.md and audit.md", "move other files out of docs/clean-room/"), (ok = false));
  });
  for (const t of topics(base)) {
    for (const f of ["questions.md", "answers.md", "source.md"])
      if (!existsSync(join(t, f))) (find(relative(ROOT, t), 1, "record", `no ${f}`, "every record keeps its questions, its answers and its source"), (ok = false));
  }
  return ok;
}

const splitNames = (v) =>
  (v || "")
    .split(",")
    .map((x) => x.trim())
    .filter((x) => x.length > 1);

function topics(base) {
  const out = [];
  const rec = (d) => {
    const names = readdirSync(d);
    if (names.includes("answers.md") || names.includes("questions.md")) out.push(d);
    for (const n of names) if (statSync(join(d, n)).isDirectory()) rec(join(d, n));
  };
  rec(base);
  return out;
}

let gplCache = null;
function gplDirs() {
  if (gplCache) return gplCache;
  gplCache = [];
  // The standalone bots (bot/) are one directory whose own LICENSE.md sets its tier.
  if (existsSync(resolve(ROOT, "bot", "LICENSE.md")) && /\bGPL-[23]\.0-or-later\b/.test(readFileSync(resolve(ROOT, "bot", "LICENSE.md"), "utf8")))
    gplCache.push(resolve(ROOT, "bot"));
  for (const top of ["genres", "kits", "games"]) {
    const d = resolve(ROOT, top);
    if (!existsSync(d)) continue;
    for (const e of readdirSync(d, { withFileTypes: true })) {
      const f = join(d, e.name, "LICENSE.md");
      if (!(e.isDirectory() && existsSync(f) && /\bGPL-[23]\.0-or-later\b/.test(readFileSync(f, "utf8")))) continue;
      gplCache.push(join(d, e.name));
      // A GPL game's own libraries (a child with a CMakeLists.txt of its own: Shooter's Edge's
      // classic layer and classic enhance) name their tests by themselves, tests/classic_*.cpp;
      // so does a game module (games/<id>/) with a GPL LICENSE.md of its own (q1, q3, rtcw), whose tests,
      // tests/rtcw_*.cpp, take the module's tier, GPL-3.0-or-later where the module is under it.
      if (top !== "games") continue;
      for (const at of [join(d, e.name), join(d, e.name, "games")]) {
        if (!existsSync(at)) continue;
        for (const c of readdirSync(at, { withFileTypes: true })) {
          if (!c.isDirectory()) continue;
          const own = join(at, c.name, "LICENSE.md");
          if (existsSync(join(at, c.name, "CMakeLists.txt")) || (existsSync(own) && /\bGPL-[23]\.0-or-later\b/.test(readFileSync(own, "utf8"))))
            gplCache.push(join(at, c.name));
        }
      }
    }
  }
  return gplCache;
}

// The licence a path's code is under: the nearest LICENSE.md from the path up to (not including)
// the root that names a GPL version or later (GPL-2.0-or-later, or GPL-3.0-or-later for a game
// module whose source is under version 3) makes it GPL; a LICENSE.md naming anything else (a vendored
// library's own) is not ours to read past, so the walk goes on to the root's licence.
export function licenceOf(path) {
  // A test file takes the licence of what it tests: tests/<dir>_*.cpp of a GPL plugin or game, or
  // of a GPL game's own library (README § License), named by its prefix; the longest GPL directory
  // name that prefixes it wins.
  const abs = resolve(path);
  if (dirname(abs) === resolve(ROOT, "tests")) {
    const base = basename(abs);
    const gpl = gplDirs().filter((d) => base.startsWith(basename(d) + "_")).sort((a, b) => b.length - a.length)[0];
    if (gpl) return licenceOf(join(gpl, "LICENSE.md"));
  }
  let dir = resolve(path);
  if (existsSync(dir) && !statSync(dir).isDirectory()) dir = dirname(dir);
  const root = resolve(ROOT);
  while (dir.startsWith(root) && dir !== root) {
    const f = join(dir, "LICENSE.md");
    const id = existsSync(f) && readFileSync(f, "utf8").match(/\bGPL-[23]\.0-or-later\b/);
    if (id) return { side: id[0], at: relative(root, f) };
    dir = dirname(dir);
  }
  return { side: "MPL-2.0", at: "LICENSE" };
}

function selftest() {
  const names = ["Example Engine", "exengine"];
  const good = `# Step-up: answers\n\n## 1\n\nThe step is 18 units high (read). Friction applies before the jump (read); ours is in genres/shooter/slide.hpp and kits/move/step.cpp (read), the server at quake.example:27500 (measured), "Line 2" of the board (seen). Run it with --seed=3 (measured).\n\n## 2\n\nThe console prints "Sys_Error: bad step" (printed) when it fails (read).\n\n## 3\n\nOpen: the reference does not settle it.\n`;
  const bad = [
    ["code", "## 1\n\nif (x == 1) { y = 2; } (read)\n"],
    ["source-path", "## 1\n\nIn game/physics.cpp the step is 18 (read).\n"],
    ["source-path", "## 1\n\nAt phys.inl:120 the step is 18 (read).\n"],
    ["identifier", "## 1\n\nSV_StepMove takes 18 units (read).\n"],
    ["identifier", "## 1\n\nThe step calls idPhysics_Player first (read).\n"],
    ["name", "## 1\n\nExample Engine steps 18 units (read).\n"],
    ["name", "## 1\n\nIn EXENGINE the step is 18 units (read).\n"],
    ["provenance", "## 1\n\nThe step is 18 units.\n"],
    ["verbatim", "## 1\n\nIt says `this is a long verbatim run copied from somewhere else in the reference program` (read).\n"],
    ["code", "## 1\n\nThe step is clamped (read):\nstep = min(step, 18);\n"],
    ["code", "## 1\n\nText (read).\n\n    if (step > 18) step = 18\n"],
    ["line-ref", "## 1\n\nSee line 120 of the physics (read).\n"],
  ];
  const head = "# T\n\n";
  let ok = true;
  findings.length = 0;
  if (!screenText("good", good, names)) (console.error("selftest: the good document failed:\n" + findings.join("\n")), (ok = false));
  for (const [rule, body] of bad) {
    findings.length = 0;
    screenText(rule, head + body, names);
    if (!findings.some((f) => f.includes(`: ${rule}:`))) (console.error(`selftest: a document breaking \`${rule}\` passed`), (ok = false));
  }
  findings.length = 0;
  if (!questionsText("q", "1. What happens to the speed on a slope steeper than the walkable limit?\n2. We clamp the step to 18 units: confirm or refute.\n"))
    (console.error("selftest: good questions failed:\n" + findings.join("\n")), (ok = false));
  for (const q of ["1. Which function applies friction?", "2. Show me the code for the step.", "3. step = min(step, 18);"]) {
    findings.length = 0;
    if (questionsText("q", q)) (console.error(`selftest: the question \`${q}\` passed`), (ok = false));
  }
  findings.length = 0;
  if (ok) console.log("clean-room selftest: ok");
  return ok;
}

// Run as a command; imported (tools/lift.mjs, tools/similarity.mjs), it only lends licenceOf.
if (process.argv[1] && resolve(process.argv[1]) === resolve(new URL(import.meta.url).pathname)) {
  const [cmd, ...args] = process.argv.slice(2);
  let ok;
  switch (cmd) {
    case "screen":
    {
      const src = args.find((a) => a.startsWith("--source="));
      const docs = args.filter((a) => !a.startsWith("--"));
      const names = src ? splitNames(sourceNames(readFileSync(src.slice(9), "utf8")).Names) : [];
      ok = docs.length > 0 && docs.every((f) => screenText(f, readFileSync(f, "utf8"), names));
      if (!docs.length) console.error("clean-room screen: name the answer document(s); next: node tools/clean-room.mjs screen [--source=<source.md>] <answers.md>");
    }
      break;
    case "questions":
      ok = args.length > 0 && args.every((f) => questionsText(f, readFileSync(f, "utf8")));
      if (!args.length) console.error("clean-room questions: name the questions file; next: node tools/clean-room.mjs questions <questions.md>");
      break;
    case "guard":
      ok = guard(args);
      break;
    case "check":
      ok = check(args[0]);
      break;
    case "licence":
      ok = args.length > 0;
      for (const a of args) {
        const l = licenceOf(a);
        console.log(`${a}: ${l.side} (${l.at}); ${l.side === "MPL-2.0" ? "GPL source reaches this code only through a clean room" : "GPL source may be read directly for this code"}`);
      }
      if (!ok) console.error("clean-room licence: name a path; next: node tools/clean-room.mjs licence kits/bsp");
      break;
    case "selftest":
      ok = selftest();
      break;
    default:
      console.error("clean-room: unknown command; next: one of screen, questions, guard, check, licence, selftest (tools/clean-room.mjs's header)");
      ok = false;
  }
  for (const f of findings) console.error(f);
  if (ok && cmd !== "selftest" && cmd !== "licence") console.log(`clean-room ${cmd}: ok`);
  process.exit(ok ? 0 : 1);
}
