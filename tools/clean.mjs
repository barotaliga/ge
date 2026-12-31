#!/usr/bin/env node
// `make clean`: OLD BUILD FILES REMOVED, THE PLAYER'S KEPT. A build folder is not only the build's:
// the games started from it keep settings beside the program (build/release/data/), and a server or a
// hub run there writes its archive, recordings, configs and logs into it. So a file goes only when it
// is known to be the build's, and everything else stays and is named:
//   - Ninja's log (.ninja_log) names every file any build there ever wrote, the ones from before a
//     folder was moved or a target renamed too, so leftovers go with the rest;
//   - CMake's and the tools' own folders and files (WHOLE, FILES, MIRROR below) go by name;
//   - a folder called data is the player's, wherever it is outside those, and is never looked into.
// A link is removed as a link and never followed (hub-content/ links to the games' installs). The log
// goes last, so a clean stopped halfway is finished by the next one.
//
//   node tools/clean.mjs [--dry]            every build folder in build/, build-consumer/, Python's
//        caches, and downloads in .cache/deps/ of a version the tree no longer names; --dry only says
//   ... --downloads                         the current downloads too (the next build fetches them)
//   ... --everything [--yes]                all of build/ and the downloads, THE PLAYER'S FILES THERE
//        TOO; without --yes it lists those and removes nothing
//   ... --install-dir=<dir>                 where `make install` put its commands: the ones that stop
//        working are named with the command that brings them back
//   ... --root=<dir>                        another checkout (the selftest's)
//   node tools/clean.mjs selftest
// Never touched: the compiler cache, pictures (previews/), recorded runs (runs/), anything else.
//
// ge:summary make clean: removes every preset's build files and leftovers, keeps the player's files
// ge:keywords clean clean-everything build-folder leftovers stale player-files settings disk-space
// ge:keywords downloads deps uninstall ninja-log
// ge:skill build
import { spawnSync } from "node:child_process";
import { existsSync, lstatSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, rmdirSync, symlinkSync, writeFileSync } from "node:fs";
import { homedir, tmpdir } from "node:os";
import { basename, dirname, join, relative, resolve } from "node:path";
import { fileURLToPath } from "node:url";

const SELF = fileURLToPath(import.meta.url);
// Folders at the top of a build folder that hold nothing but what CMake, Ninja or a tool made.
const WHOLE = new Set(["CMakeFiles", "_deps", ".cmake", "Testing", "gen", "ge_libarchive", "ge_quic", "lab-times", "hub-viewer", "hub-content"]);
// Files there that no Ninja rule names.
const FILES = /^(\.ninja_deps|.*\.ninja|.*\.cmake|CMakeCache\.txt|DartConfiguration\.tcl|install_manifest\.txt|compile_commands\.json|BUILD-LICENCE\.txt|test-(groups|links)\.txt|precheck.*|forward\.log|\.DS_Store)$/;
// Below the folders that mirror the source tree: what CMake itself writes, by ending.
const MIRROR = /^(bot|engine|games|genres|kits|mods|tests)\//;
const MIRROR_FILE = /\.(cmake|cpp|hpp|h|o|a|d|files|tmp|manifest)$/;
// Removed after everything else: what marks a build folder and says what was built.
const MARKS = [".ninja_log", "build.ninja", "CMakeCache.txt"];
// Beside the build folders in build/: the session start's records and the manual's page.
const BESIDE = new Set(["session-start.log", "session-start.status", "session-start.lock", "manual"]);
// The command make install wrote -> the make target that writes it again.
const INSTALL = { se: "shooters_edge", ge: "cli", secli: "cli", sebot: "cli", sesv: "server", setv: "tv", sefwd: "forward", seproxy: "proxy", sehub: "hub" };

const there = (p) => lstatSync(p, { throwIfNoEntry: false });
const list = (p) => (there(p)?.isDirectory() ? readdirSync(p).sort() : []);
const isBuild = (dir) => MARKS.some((m) => existsSync(join(dir, m)));

function measure(path) {
  const s = there(path);
  if (!s) return { files: 0, bytes: 0 };
  if (!s.isDirectory()) return { files: 1, bytes: s.blocks === undefined ? s.size : s.blocks * 512 };
  const sum = { files: 0, bytes: 0 };
  for (const name of readdirSync(path)) {
    const m = measure(join(path, name));
    sum.files += m.files;
    sum.bytes += m.bytes;
  }
  return sum;
}

function size(bytes) {
  if (bytes >= 1e9) return `${(bytes / 1e9).toFixed(1)} GB`;
  if (bytes >= 1e6) return `${Math.round(bytes / 1e6)} MB`;
  return `${Math.ceil(bytes / 1e3)} kB`;
}

// Every path, relative to the build folder, that Ninja's log says a build wrote.
function built(dir) {
  const log = join(dir, ".ninja_log");
  const out = new Set();
  if (!existsSync(log)) return out;
  for (const line of readFileSync(log, "utf8").split("\n")) {
    const path = line.split("\t")[3];
    if (path) out.add(relative(dir, resolve(dir, path)));
  }
  return out;
}

// Splits a build folder into what goes and what stays: {go: [path], keep: [path]}, a folder that
// holds nothing of the build's kept as one line. `marks` stay out of both.
function split(dir) {
  const outputs = built(dir);
  const go = [];
  const keep = [];
  const walk = (rel) => {
    let mine = 0;
    const kept = [];
    for (const name of list(join(dir, rel))) {
      const path = rel ? `${rel}/${name}` : name;
      const s = there(join(dir, path));
      if (!rel && MARKS.includes(name)) continue;
      if (s.isDirectory()) {
        if (!rel && WHOLE.has(name)) go.push(path), mine++;
        else if (name === "data") kept.push(path);
        else if (name === "CMakeFiles") go.push(path), mine++;
        else {
          const below = walk(path);
          mine += below.mine;
          kept.push(...below.kept);
        }
      } else if (outputs.has(path) || (!rel && FILES.test(name)) || (MIRROR.test(path) && MIRROR_FILE.test(name))) go.push(path), mine++;
      else kept.push(path);
    }
    if (rel && !mine && kept.length) return { mine, kept: [rel] };
    return { mine, kept };
  };
  keep.push(...walk("").kept);
  return { go, keep };
}

// Folders the removal left empty, from the deepest up; the kept ones are not looked into.
function prune(dir, kept) {
  for (const name of list(dir)) {
    const p = join(dir, name);
    if (there(p).isDirectory() && !kept.has(p)) prune(p, kept);
  }
  if (!readdirSync(dir).length) rmdirSync(dir);
}

const remove = (path) => rmSync(path, { recursive: true, force: true, maxRetries: 3 });

// Downloads whose version (a commit, or numbers with dots, or the digits in the name) no build file names.
function oldDownloads(root) {
  const deps = join(root, ".cache/deps");
  let text = existsSync(join(root, "tools/emsdk.sh")) ? readFileSync(join(root, "tools/emsdk.sh"), "utf8") : "";
  const git = spawnSync("git", ["-C", root, "ls-files", "*.cmake", "*CMakeLists.txt"], { encoding: "utf8" });
  if (git.status !== 0) return [];
  for (const f of git.stdout.split("\n")) if (f && existsSync(join(root, f))) text += readFileSync(join(root, f), "utf8");
  return list(deps).filter((file) => {
    const name = file.replace(/(\.tar)?\.(gz|xz|bz2|7z|zip|zst|lock)$/, "");
    const version = name.match(/[0-9a-f]{40}/) ?? name.match(/\d+(\.\d+)+/) ?? name.match(/\d{3,}/);
    return version && !text.includes(version[0]);
  }).map((n) => join(deps, n));
}

function pythonCaches(root) {
  const git = spawnSync("git", ["-C", root, "ls-files", "-oi", "--exclude-standard", "--directory"], { encoding: "utf8" });
  if (git.status !== 0) return [];
  return git.stdout.split("\n").filter((p) => /(^|\/)__pycache__\/$/.test(p)).map((p) => join(root, p.slice(0, -1)));
}

// make install's scripts that run a program of this checkout which is not there (any more).
function broken(root, installDir, gone) {
  const out = [];
  for (const name of list(installDir)) {
    const p = join(installDir, name);
    if (!there(p).isFile() || there(p).size > 4096) continue;
    const text = readFileSync(p, "utf8");
    if (!text.includes(`# Installed by make install in ${root}\n`)) continue;
    const program = text.match(/^exec "([^"]+)"/m)?.[1];
    if (program && gone(program)) out.push(name);
  }
  return out;
}

function clean(opt) {
  const { root, dry, say } = opt;
  const build = join(root, "build");
  const lock = join(build, "session-start.lock");
  if (existsSync(lock) && spawnSync("flock", ["-n", lock, "true"]).status === 1) {
    say("make clean: the session start's build is running in build/; next: tools/session-start.sh --wait, then make clean.");
    return 1;
  }
  const dirs = [...list(build).map((n) => join(build, n)), join(root, "build-consumer")].filter((d) => there(d)?.isDirectory() && isBuild(d));
  const plan = dirs.map((d) => ({ dir: d, ...split(d) }));
  const kept = plan.flatMap((p) => p.keep.map((k) => join(p.dir, k)));
  for (const name of list(build)) if (!dirs.includes(join(build, name)) && !BESIDE.has(name)) kept.push(join(build, name));
  const deps = join(root, ".cache/deps");
  const show = (p) => relative(root, p);
  const line = (p) => {
    const m = measure(p);
    const dir = there(p).isDirectory();
    return `  ${show(p)}${dir ? "/" : ""}  (${dir ? `${m.files} file${m.files === 1 ? "" : "s"}, ` : ""}${size(m.bytes)})`;
  };
  if (opt.everything && !opt.yes) {
    say("make clean-everything removes all of build/ and the downloads, and with them these files no build makes again:");
    say(kept.length ? kept.map(line).join("\n") : "  (none here)");
    say("Nothing was removed. next: make clean-everything CONFIRM=yes, or make clean, which keeps them.");
    return 1;
  }
  const jobs = [];  // {what, paths, after}
  if (opt.everything) {
    for (const p of [build, join(root, "build-consumer"), deps]) if (there(p)) jobs.push({ what: `${show(p)}/`, paths: [p] });
  } else {
    for (const p of plan) {
      const marks = MARKS.map((m) => join(p.dir, m)).filter(there);
      jobs.push({ what: `${show(p.dir)}/${p.keep.length ? " (its build files)" : ""}`, paths: [...p.go.map((g) => join(p.dir, g)), ...marks], dir: p.dir });
    }
    const beside = [...BESIDE].map((n) => join(build, n)).filter(there);
    if (beside.length) jobs.push({ what: beside.map(show).join(", "), paths: beside });
    const old = opt.downloads ? (there(deps) ? [deps] : []) : oldDownloads(root);
    if (old.length) jobs.push({ what: opt.downloads ? ".cache/deps/ (the downloads)" : `downloads of old versions: ${old.map((p) => basename(p)).join(", ")}`, paths: old });
  }
  const python = pythonCaches(root);
  if (python.length) jobs.push({ what: "Python's caches (__pycache__)", paths: python });

  let total = 0;
  const lines = [];
  for (const j of jobs) {
    const bytes = j.paths.reduce((sum, p) => sum + measure(p).bytes, 0);
    total += bytes;
    lines.push(`  ${j.what}  ${size(bytes)}`);
  }
  const stops = broken(root, opt.installDir, (program) => (dry ? jobs.some((j) => j.paths.some((p) => program === p || program.startsWith(`${p}/`))) : false) || !existsSync(program));
  if (!dry) {
    for (const j of jobs) {
      for (const p of j.paths) remove(p);
      if (j.dir && there(j.dir)) prune(j.dir, new Set(kept));
    }
    if (there(build) && !readdirSync(build).length) rmdirSync(build);
  }
  const dead = dry ? stops : broken(root, opt.installDir, (program) => !existsSync(program));
  if (!jobs.length) say("make clean: no build files here.");
  else say(`${dry ? "make clean would remove" : "Removed"} (${size(total)}):\n${lines.join("\n")}`);
  if (kept.length && !opt.everything) say(`Kept, not made by the build (settings, recordings, a server's or a hub's files):\n${kept.map(line).join("\n")}`);
  if (!opt.everything && !opt.downloads && there(deps)) say(`Kept the libraries the next build needs: .cache/deps/ (${size(oldDownloads(root).reduce((s, p) => s - (dry ? measure(p).bytes : 0), measure(deps).bytes))}; make clean DOWNLOADS=1 removes them too, and the next build downloads them again).`);
  if (dead.length) {
    const targets = [...new Set(dead.map((n) => `install:${INSTALL[n] ?? n}`))].join(" ");
    say(`These installed commands ${dry ? "would stop" : "do not work"} until they are built again: ${dead.join(", ")}\nnext: make ${targets}`);
  }
  return 0;
}

// A made-up checkout with a used build folder, cleaned: the build's files go, the player's stay.
function selftest() {
  const root = mkdtempSync(join(tmpdir(), "ge-clean-"));
  let failed = 0;
  const check = (ok, what) => {
    if (!ok) failed++, console.error(`clean selftest: ${what}`);
  };
  const put = (path, text = "x") => {
    mkdirSync(dirname(join(root, path)), { recursive: true });
    writeFileSync(join(root, path), text);
  };
  const has = (path) => there(join(root, path)) !== undefined;
  const run = (...flags) => {
    const r = spawnSync(process.execPath, [SELF, `--root=${root}`, `--install-dir=${root}/bin`, ...flags], { encoding: "utf8" });
    return { rc: r.status, out: r.stdout + r.stderr };
  };
  const theirs = {};
  const player = (path, text) => (put(path, text), (theirs[path] = text));
  const whole = () => Object.entries(theirs).every(([p, t]) => has(p) && readFileSync(join(root, p), "utf8") === t);
  try {
    put("cmake/Fetch.cmake", "set(V 3.4.8)\nset(Z lzma2501.7z)\nset(D 67d4d6e64b0755d638f76549794692badfdbc8ab)\n");
    for (const d of ["SDL3-3.4.8/a", "SDL3-3.2.0/a", "dawn-67d4d6e64b0755d638f76549794692badfdbc8ab/a", "emsdk/a"]) put(`.cache/deps/${d}`);
    spawnSync("git", ["init", "-q", root]);
    spawnSync("git", ["-C", root, "add", "cmake"]);
    put(".cache/deps/lzma2501.7z");
    put("install/id1/pak0.pak", "the game");
    for (const dir of ["build/release", "build/debug", "build/release-q3", "build/web"]) {
      put(`${dir}/.ninja_log`, `# ninja log v6\n0\t1\t2\tse\tabc\n0\t1\t2\tkits/brush/old.o\tabc\n0\t1\t2\t${root}/${dir}/gen/a.hpp\tabc\n0\t1\t2\tgames/fall_line/fall_line\tabc\n`);
      for (const f of ["build.ninja", "CMakeCache.txt", ".ninja_deps", "se", "libge_core.a.cmake", "kits/brush/old.o", "kits/brush/cmake_install.cmake", "CMakeFiles/x/y.o", "_deps/sdl/data/z", "gen/a.hpp", "gen/leftover.hpp", "games/fall_line/fall_line", "games/fall_line/CMakeFiles/q.o"]) put(`${dir}/${f}`);
    }
    put("build/session-start.log");
    mkdirSync(join(root, "build/release/hub-archive/inbox"), { recursive: true });
    player("build/release/data/settings/config.cfg", "bind w +forward\n");
    player("build/release/data/q1/id1/saves/s0.sav", "a save");
    player("build/release/data/se", "a player's file named as a program is");
    player("build/release/hub-archive/d/one.ged", "a recording");
    player("build/release/server.cfg", "sv_hostname mine\n");
    player("build/release/games/fall_line/data/settings/config.cfg", "volume 0.5\n");
    player("build/release/games/fall_line/shot.png", "a picture");
    player("build/release-q3/screenshots/a.png", "another");
    player("build/my-maps/dm9.map", "a map");
    symlinkSync(join(root, "install"), join(root, "build/release/linked"));
    mkdirSync(join(root, "build/release/hub-content"));
    symlinkSync(join(root, "install"), join(root, "build/release/hub-content/q1"));
    mkdirSync(join(root, "bin"));
    writeFileSync(join(root, "bin/se"), `#!/bin/sh\n# Installed by make install in ${root}\nexec "${root}/build/release/se" "$@"\n`);
    writeFileSync(join(root, "bin/other"), `#!/bin/sh\n# Installed by make install in /elsewhere\nexec "/elsewhere/se" "$@"\n`);

    const dry = run("--dry");
    check(dry.rc === 0 && whole() && has("build/release/se") && has(".cache/deps/SDL3-3.2.0"), "--dry removed something");
    check(dry.out.includes("would stop") && dry.out.includes("make install:shooters_edge"), `--dry does not name the command that would stop:\n${dry.out}`);
    const ask = run("--everything");
    check(ask.rc === 1 && whole() && has("build/release/se") && ask.out.includes("build/release/data/"), "--everything without --yes did not stop and list the player's files");

    const r = run();
    check(r.rc === 0, `clean ended with ${r.rc}:\n${r.out}`);
    check(whole(), "a player's file is gone or changed");
    check(has("install/id1/pak0.pak"), "a link was followed into the game's install");
    check(has("build/release/hub-archive/inbox"), "an empty folder of the hub's is gone");
    check(has("build/release/linked"), "a link the build did not make is gone");
    for (const gone of ["build/debug", "build/web", "build/release/se", "build/release/kits", "build/release/gen", "build/release/_deps", "build/release/.ninja_log", "build/release/build.ninja", "build/release/hub-content", "build/release/games/fall_line/fall_line", "build/session-start.log", ".cache/deps/SDL3-3.2.0"]) check(!has(gone), `${gone} is still there`);
    for (const stays of ["SDL3-3.4.8", "dawn-67d4d6e64b0755d638f76549794692badfdbc8ab", "emsdk", "lzma2501.7z"]) check(has(`.cache/deps/${stays}`), `the download ${stays} is gone`);
    for (const said of ["build/release/data/", "build/release/hub-archive/", "build/release/server.cfg", "build/my-maps/", "next: make install:shooters_edge", "SDL3-3.2.0"]) check(r.out.includes(said), `the report does not say ${said}:\n${r.out}`);
    check(!r.out.includes("other"), "another checkout's command is named");

    const again = run();
    check(again.rc === 0 && whole() && again.out.includes("no build files here"), `a second clean is not a quiet one:\n${again.out}`);
    const all = run("--everything", "--yes");
    check(all.rc === 0 && !has("build") && !has(".cache/deps") && has("install/id1/pak0.pak"), `--everything --yes left build/ or the downloads, or followed a link:\n${all.out}`);
  } finally {
    remove(root);
  }
  console.log(failed ? `clean selftest: ${failed} failed; next: fix tools/clean.mjs` : "clean selftest: ok");
  return failed ? 1 : 0;
}

const args = process.argv.slice(2);
if (args[0] === "selftest") process.exit(selftest());
const value = (name) => args.find((a) => a.startsWith(`--${name}=`))?.slice(name.length + 3);
const known = /^--(dry|downloads|everything|yes|install-dir=.*|root=.*)$/;
const wrong = args.find((a) => !known.test(a));
if (wrong) {
  console.error(`clean: unknown argument ${wrong}; next: node tools/clean.mjs [--dry] [--downloads] [--everything --yes] [--install-dir=<dir>]`);
  process.exit(2);
}
process.exit(clean({
  root: resolve(value("root") ?? join(dirname(SELF), "..")),
  installDir: value("install-dir") || join(homedir(), ".local/bin"),
  dry: args.includes("--dry"),
  downloads: args.includes("--downloads"),
  everything: args.includes("--everything"),
  yes: args.includes("--yes"),
  say: (text) => console.log(text),
}));
