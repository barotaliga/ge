#!/usr/bin/env node
// HOW MUCH OF THE TREE A CHANGE NEEDS BUILT, answered before anything is built: from the files
// changed since a base and the tree's own text, never from a build's records (so it works in a new
// container and in CI's fresh checkout). `make precheck` and the merge queue's Linux compile build
// only what it names; `make build` and main's runs build everything.
//
// A change is cut into UNITS, the directories whose code can only be reached by including them:
//   - a game module, games/<game>/games/<id>/ with a LICENSE.md of its own, less its defs/ (which
//     other modules may read): Quake II's, Quake III Arena's;
//   - a game, games/<game>/ (its shared code, a module's defs/, a folder with no LICENSE.md);
//   - a plugin, genres/<name>/, kits/<name>/ or games/<game>/kits/<name>/; an engine module,
//     engine/<module>/ or engine/<group>/<module>/ (cli/, hops/);
//   - a test, tests/<topic>_test.cpp, alone; another C++ file in tests/ (a rig), alone;
//   - test data (tests/golden/, tests/digests/): nothing to compile.
// The change is NARROW when every changed file a build reads is C++ source in one of those; then
// what must be built is every unit's own files and every file that includes one of them, through
// any number of headers (a text scan of `#include "..."`, each name matched against every file
// it could mean, so the answer errs wide). A module's change so builds the module, the shared
// code and labs that include it and its tests, and none of the other games' tests; a change to
// engine/core still reaches everything, because everything includes it. Anything else a build
// reads (a CMake file, a shader, a template, embedded data, a script) is WIDE: build everything.
//
//   node tools/change-scope.mjs [--base=<ref>]            one line: `narrow <units>` or `wide: <why>`
//   ... --files=<a,b,...>                                  those files instead of git's diff
//   ... --sources                                          the reached files, one a line
//   ... --targets --build=<dir> [--link-tests] [--also=a,b]
//        Ninja targets, one a line (after `cmake --preset`, off the build's compile_commands.json):
//        each reached library and program whole, each program that links a reached library, each
//        reached test's object (--link-tests: its executable). Prints nothing when wide.
//   ... --github-output                                    scope=narrow|wide and se_shared=true|false
//        (whether Shooter's Edge's code outside its game modules, or anything below it, is reached)
//   node tools/change-scope.mjs selftest
//
// ge:summary How much a change needs built, before any build: its units and their includers
// ge:keywords change-scope narrow wide units game-module includers include-closure precheck
// ge:keywords merge-queue build-only-changed-game affected-build change-aware ninja-targets
// ge:skill build
import { execFileSync } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { dirname, join, relative } from "node:path";

const ROOT = new URL("..", import.meta.url).pathname.replace(/\/$/, "");
// What no build, test or package reads (ci.yml's scope job counts prose the same way).
const PROSE = /^(docs\/|\.agents\/|\.changes\/|porting\/.*\.md$|[^/]*\.md$|LICENSE$|\.gitignore$)/;
const CXX = /\.(cpp|hpp|h)$/;
// Offline programs no build, test or package reads: the bots' net trainer (PyTorch, run by hand).
const OFFLINE = /^kits\/shooterbots\/train\//;

// The folders of engine/ that hold several modules each: a unit there is engine/<group>/<module>.
const ENGINE_GROUPS = new Set(["cli", "hops"]);

// The unit a changed file belongs to: {unit, kind} or {wide: why}. `isModule(dir)` says whether a
// directory holds a LICENSE.md of its own.
export function unitOf(path, isModule) {
  if (PROSE.test(path)) return { kind: "prose" };
  if (OFFLINE.test(path)) return { kind: "prose" };
  if (/^tests\/(golden|digests)\//.test(path)) return { kind: "data", unit: path };
  if (!CXX.test(path)) return { wide: `${path} is not C++ source, so the build itself may change` };
  const parts = path.split("/");
  if (parts[0] === "tests") {
    if (parts.length !== 2 || path === "tests/main.cpp") return { wide: `${path} is linked into every test` };
    return { kind: path.endsWith("_test.cpp") ? "test" : "rig", unit: path };
  }
  if (parts[0] === "games" && parts.length > 2) {
    if (parts[2] === "kits" && parts.length > 4) return { kind: "plugin", unit: parts.slice(0, 4).join("/") };
    const module = parts.slice(0, 4).join("/");
    if (parts[2] === "games" && parts.length > 4 && parts[4] !== "defs" && isModule(module)) return { kind: "module", unit: module };
    return { kind: "game", unit: parts.slice(0, 2).join("/") };
  }
  if ((parts[0] === "genres" || parts[0] === "kits" || parts[0] === "engine") && parts.length > 2)
    return { kind: parts[0] === "engine" ? "engine" : "plugin", unit: parts.slice(0, ENGINE_GROUPS.has(parts[1]) && parts[0] === "engine" ? 3 : 2).join("/") };
  // The standalone bots (docs/sebot.md): one unit, as a game is.
  if (parts[0] === "bot" && parts.length > 1) return { kind: "game", unit: "bot" };
  return { wide: `${path} is outside engine/, genres/, kits/, games/, bot/ and tests/` };
}

// Whether a file is one of a unit's own: under its directory (a module's defs/ are the game's).
export function inUnit(file, unit, kind) {
  if (kind === "test" || kind === "rig") return file === unit;
  if (!file.startsWith(unit + "/")) return false;
  return kind !== "module" || !file.startsWith(unit + "/defs/");
}

// The scope of a set of changed files: {wide: why} or {units: [{unit, kind}]} (possibly none).
export function scopeOf(changed, isModule) {
  const units = new Map();
  for (const f of changed) {
    const u = unitOf(f, isModule);
    if (u.wide) return { wide: u.wide };
    if (u.unit && u.kind !== "data") units.set(u.unit, u);
  }
  // A game's own change takes its modules' with it.
  const list = [...units.values()].filter(
    (u) => u.kind !== "module" || !units.has(u.unit.split("/").slice(0, 2).join("/")),
  );
  return { units: list.sort((a, b) => a.unit.localeCompare(b.unit)) };
}

// Every file that is one of `seeds` or includes one through any number of files. `texts` maps each
// file to its text. An include's name is matched against every file whose path ends with it
// (whatever the include roots are), a bare name against the includer's folder first.
export function includers(seeds, texts) {
  const bySuffix = new Map();
  for (const f of texts.keys()) {
    const parts = f.split("/");
    for (let i = 0; i < parts.length; i++) {
      const s = parts.slice(i).join("/");
      if (!bySuffix.has(s)) bySuffix.set(s, []);
      bySuffix.get(s).push(f);
    }
  }
  const users = new Map(); // file -> the files that include it
  for (const [f, text] of texts) {
    for (const m of text.matchAll(/^[ \t]*#[ \t]*include[ \t]+["<]([^">]+)[">]/gm)) {
      const name = m[1].replace(/^(\.\/)+/, "");
      const beside = join(dirname(f), name);
      const hits = texts.has(beside) ? [beside] : (bySuffix.get(name.replace(/^(\.\.\/)+/, "")) ?? []);
      for (const h of hits) {
        if (!users.has(h)) users.set(h, []);
        users.get(h).push(f);
      }
    }
  }
  const reached = new Set(seeds);
  const todo = [...seeds];
  while (todo.length) for (const u of users.get(todo.pop()) ?? []) if (!reached.has(u)) reached.add(u), todo.push(u);
  return reached;
}

// The Ninja targets a set of reached sources needs. `commands` is compile_commands.json's rows
// (file, output), `consumers(lib)` the programs linking a library's file, `libFile(target)` a
// library target's file ("" for a program).
export function targetsOf(reached, commands, build, { linkTests = false, consumers = () => [], libFile = () => "" } = {}) {
  const out = new Set();
  for (const row of commands) {
    const file = relative(ROOT, row.file);
    if (!reached.has(file) || !row.output) continue;
    const m = /(?:^|\/)CMakeFiles\/([^/]+)\.dir\//.exec(row.output);
    if (!m) continue;
    // A module's tests share one executable, tests_<group> (tests/CMakeLists.txt).
    if (/_test$|^tests_/.test(m[1]) && row.output.startsWith("tests/")) out.add(linkTests ? m[1] : row.output);
    else {
      out.add(m[1]);
      const lib = libFile(m[1]);
      if (lib) for (const c of consumers(lib)) out.add(c);
    }
  }
  return [...out].sort();
}

function git(...args) {
  return execFileSync("git", args, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
}
const lines = (s) => s.split("\n").filter(Boolean);

function changedSince(base) {
  let from = "HEAD";
  try {
    from = git("merge-base", base, "HEAD").trim();
  } catch {
    return null; // no merge base: the change is unknown
  }
  return [...new Set([...lines(git("diff", "--name-only", from, "--")), ...lines(git("ls-files", "--others", "--exclude-standard"))])];
}

function treeTexts() {
  const texts = new Map();
  for (const f of lines(git("ls-files", "--cached", "--others", "--exclude-standard", "--", "engine", "genres", "kits", "games", "bot", "tests"))) {
    if (!/\.(cpp|hpp|h|inc|inl|c|cc)$/.test(f) || !existsSync(join(ROOT, f))) continue;
    texts.set(f, readFileSync(join(ROOT, f), "utf8"));
  }
  return texts;
}

function selftest() {
  const isModule = (d) => d === "games/shooters_edge/games/q3" || d === "games/shooters_edge/games/q2";
  const eq = (a, b, what) => {
    if (JSON.stringify(a) !== JSON.stringify(b)) {
      console.error(`change-scope selftest: ${what}: got ${JSON.stringify(a)}, want ${JSON.stringify(b)}; next: fix tools/change-scope.mjs`);
      process.exit(1);
    }
  };
  const unit = (p) => unitOf(p, isModule).unit ?? (unitOf(p, isModule).wide ? "wide" : "none");
  eq(unit("games/shooters_edge/games/q3/server/a.cpp"), "games/shooters_edge/games/q3", "a module's file");
  eq(unit("games/shooters_edge/games/q3/defs/a.hpp"), "games/shooters_edge", "a module's defs are the game's");
  eq(unit("games/shooters_edge/games/q1/server/a.cpp"), "games/shooters_edge", "a folder with no LICENSE.md is the game's");
  eq(unit("games/shooters_edge/games/q3/LICENSE.md"), "wide", "a module's licence changes the build");
  eq(unit("engine/core/math.hpp"), "engine/core", "an engine module");
  eq(unit("engine/cli/game/run.cpp"), "engine/cli/game", "a module of an engine group");
  eq(unit("kits/bsp/read.cpp"), "kits/bsp", "a plugin");
  eq(unit("games/fall_line/kits/skier/step.cpp"), "games/fall_line/kits/skier", "a kit one game owns");
  eq(unit("bot/q1/team.cpp"), "bot", "the standalone bots");
  eq(unit("tests/core_math_test.cpp"), "tests/core_math_test.cpp", "a test");
  eq(unit("tests/main.cpp"), "wide", "the tests' runner");
  eq(unit("tests/golden/core_num.txt"), "tests/golden/core_num.txt", "test data");
  eq(unit("docs/goals/M65.md"), "none", "prose");
  eq(unit("kits/shooterbots/train/botml_train.py"), "none", "the offline trainer");
  eq(unit("cmake/Fp.cmake"), "wide", "a build file");
  eq(unit("engine/render/sky.wgsl"), "wide", "a shader");
  eq(
    scopeOf(["games/shooters_edge/games/q3/a.cpp", "games/shooters_edge/sim/b.cpp", "docs/x.md"], isModule).units.map((u) => u.unit),
    ["games/shooters_edge"],
    "a game's change takes its module's",
  );
  eq(!!scopeOf(["games/shooters_edge/games/q3/a.cpp", "Makefile"], isModule).wide, true, "one wide file is wide");
  const texts = new Map([
    ["games/g/games/q3/a.hpp", ""],
    ["games/g/games/q3/a.cpp", '#include "g/games/q3/a.hpp"\n'],
    ["games/g/games/q3/defs/n.hpp", ""],
    ["games/g/app/draw.hpp", '#include "g/games/q3/a.hpp"\n'],
    ["games/g/app/draw.cpp", '#include "draw.hpp"\n'],
    ["games/g/games/q2/b.cpp", '#include "g/games/q3/defs/n.hpp"\n'],
    ["tests/g_q3_rig.hpp", '  #  include "g/app/draw.hpp"\n'],
    ["tests/g_q3_a_test.cpp", '#include "g_q3_rig.hpp"\n'],
    ["tests/g_q2_b_test.cpp", '#include "g/q2/b.hpp"\n'],
  ]);
  const seeds = [...texts.keys()].filter((f) => inUnit(f, "games/g/games/q3", "module"));
  eq(seeds, ["games/g/games/q3/a.hpp", "games/g/games/q3/a.cpp"], "a module's own files leave its defs out");
  eq(
    [...includers(seeds, texts)].sort(),
    ["games/g/app/draw.cpp", "games/g/app/draw.hpp", "games/g/games/q3/a.cpp", "games/g/games/q3/a.hpp", "tests/g_q3_a_test.cpp", "tests/g_q3_rig.hpp"],
    "the includers, through headers and a test's rig, and no other module",
  );
  const commands = [
    { file: `${ROOT}/games/g/games/q3/a.cpp`, output: "games/g/CMakeFiles/g_server.dir/games/q3/a.cpp.o" },
    { file: `${ROOT}/games/g/games/q2/b.cpp`, output: "games/g/CMakeFiles/g_server.dir/games/q2/b.cpp.o" },
    { file: `${ROOT}/tests/g_q3_a_test.cpp`, output: "tests/CMakeFiles/g_q3_a_test.dir/g_q3_a_test.cpp.o" },
    { file: `${ROOT}/tests/g_q2_b_test.cpp`, output: "tests/CMakeFiles/g_q2_b_test.dir/g_q2_b_test.cpp.o" },
  ];
  const reached = includers(seeds, texts);
  const opts = { libFile: (t) => (t === "g_server" ? "games/g/libg_server.a" : ""), consumers: () => ["g", "labs"] };
  eq(targetsOf(reached, commands, "", opts), ["g", "g_server", "labs", "tests/CMakeFiles/g_q3_a_test.dir/g_q3_a_test.cpp.o"], "the targets");
  eq(targetsOf(reached, commands, "", { ...opts, linkTests: true }), ["g", "g_q3_a_test", "g_server", "labs"], "the targets, tests linked");
  console.log("change-scope selftest: ok");
}

function main() {
  const args = process.argv.slice(2);
  if (args[0] === "selftest") return selftest();
  const opt = (name) => args.find((a) => a.startsWith(`--${name}=`))?.slice(name.length + 3);
  const flag = (name) => args.includes(`--${name}`);
  const base = opt("base") ?? "origin/main";
  const changed = opt("files") !== undefined ? opt("files").split(",").filter(Boolean) : changedSince(base);
  const isModule = (d) => existsSync(join(ROOT, d, "LICENSE.md"));
  const scope = changed ? scopeOf(changed, isModule) : { wide: `no merge base with ${base}, so the change is unknown` };
  // Shooter's Edge's shared code (and all below it) is what a build of one game module holds.
  const seShared = !!scope.wide || scope.units.some((u) => u.kind === "engine" || u.kind === "plugin" || u.kind === "rig" || u.unit === "games/shooters_edge");
  if (flag("github-output")) {
    console.log(`scope=${scope.wide ? "wide" : "narrow"}`);
    console.log(`se_shared=${seShared}`);
    return;
  }
  if (!flag("sources") && !flag("targets")) {
    console.log(scope.wide ? `wide: ${scope.wide}` : `narrow ${scope.units.map((u) => u.unit).join(" ") || "(nothing to compile)"}`);
    return;
  }
  if (scope.wide) return;
  const texts = treeTexts();
  const seeds = [...texts.keys()].filter((f) => scope.units.some((u) => inUnit(f, u.unit, u.kind)));
  // A changed file itself too (one deleted is not in the tree; its unit's other files stand for it).
  const reached = includers(seeds, texts);
  if (flag("sources")) return console.log([...reached].sort().join("\n"));
  const build = opt("build");
  const db = build && join(ROOT, build, "compile_commands.json");
  if (!db || !existsSync(db)) {
    console.error(`change-scope: no ${build ?? "<dir>"}/compile_commands.json; next: configure first (cmake --preset <preset>), then pass --build=<its directory>.`);
    process.exit(2);
  }
  const ninja = (...a) => execFileSync("ninja", ["-C", join(ROOT, build), ...a], { encoding: "utf8", maxBuffer: 1 << 28 });
  const libs = new Map(); // a library target -> its file
  const programs = new Set(); // every program and shared library's file
  for (const line of lines(ninja("-t", "targets", "all"))) {
    const lib = /^(\S+): \S*_STATIC_LIBRARY_LINKER__(.+)_[A-Za-z]+$/.exec(line);
    if (lib) libs.set(lib[2], lib[1]);
    const exe = /^(\S+): \S*_(EXECUTABLE|SHARED_LIBRARY|MODULE_LIBRARY)_LINKER__/.exec(line);
    if (exe) programs.add(exe[1]);
  }
  // One `ninja -t query` for every library (each call loads the whole build file): per node,
  // "<node>:" then indented "input: ..." and "outputs:" sections.
  const users = new Map();
  if (libs.size) {
    let node = "", inOutputs = false;
    for (const line of ninja("-t", "query", ...libs.values()).split("\n")) {
      if (/^\S.*:$/.test(line)) (node = line.slice(0, -1)), (inOutputs = false), users.set(node, []);
      else if (/^  \S/.test(line)) inOutputs = line.trim() === "outputs:";
      else if (inOutputs && line.trim()) users.get(node)?.push(line.trim());
    }
  }
  const consumers = (lib) =>
    (users.get(lib) ?? []).filter((o) => programs.has(o) && !/^tests\/([a-z0-9_]+_test|tests_[a-z0-9_]+)(\.exe)?$/.test(o));
  const targets = targetsOf(reached, JSON.parse(readFileSync(db, "utf8")), build, {
    linkTests: flag("link-tests"),
    consumers,
    libFile: (t) => libs.get(t) ?? "",
  });
  const also = (opt("also") ?? "").split(",").filter(Boolean);
  console.log([...new Set([...targets, ...also])].join("\n"));
}

main();
