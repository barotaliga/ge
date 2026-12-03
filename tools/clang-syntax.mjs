#!/usr/bin/env node
// CLANG'S WARNINGS, WITHOUT A CLANG BUILD (`make clang-syntax`, precheck's `clang-syntax` gate, CI's
// `clang-syntax` job). The tree is built with GCC before a push and in the merge queue, and with
// Apple Clang and MSVC only on main, so a warning only Clang gives (an unused constant in a
// source file, a float read as a bool, a bitwise operator between bools) reached main as a broken
// macOS build. This runs Clang's front end alone (`-fsyntax-only`: parse and check, no code, no
// link) over the files a change reaches, with the flags the build compiles each file with, so
// the tree's warnings and -Werror hold under Clang too. About a second a file.
//
//   node tools/clang-syntax.mjs build/clang              every .cpp of the tree in the build
//   node tools/clang-syntax.mjs build/clang --base=REF   what a change since REF reaches: each
//                                                      changed .cpp, and for each changed header
//                                                      the nearest .cpp that includes it (through
//                                                      other headers when none does directly)
//   --configure   first configure build/clang (`cmake --preset clang`), or bring it up to date
//                 when it exists (a new source file, a changed CMake file)
//   --list        print the files it would check and stop
//   --generate    first make the headers the build generates, those that need no compiled
//                 program (embedded shaders, stamps), so a directory that was only configured
//                 can be checked (CI on a pull request)
//   --headers-from=DIR  read the generated headers from another build directory, one that
//                 is built (precheck's and the queue's GCC build): they are text any compiler
//                 reads alike, so every file can be checked with no Clang build
//   --jobs=N      how many at a time (default: the cores; JOBS in the environment too)
//   CLANGXX=...   the compiler (default clang++)
//
// BUILD_DIR is a directory CONFIGURED FOR CLANG (`cmake --preset clang`, build/clang): the flags
// must be the ones a Clang build compiles with, since the build gives some targets flags by
// compiler (a warning turned off for Clang alone). It needs only its compile database
// (compile_commands.json) and the headers the build generates; nothing has to be compiled. A file that includes a
// generated header this directory does not hold (one a compiled program writes) is counted as
// not checked, never as a failure: precheck and the merge queue run this after a whole build,
// where every header exists. The includers of a header are found by reading the tree's own
// #include lines, so no build's dependency files are needed.
// Each file's command is the database's with the compiler swapped for Clang and what only a
// build of objects needs taken out (the output, the dependency files, debug info, sanitizers);
// a warning flag only GCC knows is ignored. A file the build does not compile (the GPU's in a
// build without it) has no flags and is left to a build that has them.
//
// A change to this script checks every file, since any file's answer can move.
//
// ge:summary Runs Clang's front end (-fsyntax-only, -Werror) over the files a change reaches
// ge:keywords ci precheck clang clang-syntax fsyntax-only werror apple-clang warnings changed-files
// ge:keywords compile-database include-graph unused-const-variable bitwise-instead-of-logical
// ge:skill build
import { execFileSync, spawn } from "node:child_process";
import { existsSync, readFileSync } from "node:fs";
import { cpus } from "node:os";
import { dirname, join, relative, resolve } from "node:path";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const args = process.argv.slice(2);
const flag = (name) => args.find((a) => a.startsWith(`--${name}=`))?.slice(name.length + 3);
const build = args.find((a) => !a.startsWith("--"));
if (!build) {
  console.error("clang-syntax: usage: node tools/clang-syntax.mjs BUILD_DIR [--base=REF] [--list] [--jobs=N]");
  process.exit(2);
}
const base = flag("base") ?? "";
const jobs = Number(flag("jobs") ?? process.env.JOBS ?? cpus().length) || 1;
const clang = process.env.CLANGXX || "clang++";
// THE LIBRARY IS THE GCC BUILD'S. On Linux, Clang reads the standard library of the newest GCC
// installed, which may be newer than the one `g++` builds the tree with, and a newer library's
// headers include less of each other: a file then fails here that every build compiles. The check
// is of the compiler's warnings, so it reads the same library the GCC build does.
const gccLibrary = (() => {
  if (process.platform !== "linux") return [];
  try {
    const libgcc = execFileSync("g++", ["-print-libgcc-file-name"], { encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] }).trim();
    return libgcc ? [`--gcc-install-dir=${dirname(libgcc)}`] : [];
  } catch {
    return [];
  }
})();
const headersFrom = flag("headers-from") ? resolve(flag("headers-from")) : "";
const buildAbs = resolve(build);
const dbPath = join(buildAbs, "compile_commands.json");
const hasClang = () => {
  try {
    execFileSync(clang, ["--version"], { stdio: "ignore" });
    return true;
  } catch {
    console.error(`clang-syntax: no ${clang} on the PATH; next: run \`make setup\` (it installs Clang), or set CLANGXX to one.`);
    process.exit(2);
  }
};
if (args.includes("--configure") && hasClang()) {
  const quiet = { cwd: ROOT, stdio: ["ignore", "pipe", "pipe"], encoding: "utf8", maxBuffer: 1 << 28 };
  try {
    // An existing directory regenerates itself when its inputs moved; a new one is configured.
    if (existsSync(dbPath)) execFileSync("ninja", ["-C", buildAbs, "build.ninja"], quiet);
    else execFileSync("cmake", ["--preset", "clang"], quiet);
  } catch (e) {
    process.stdout.write(`${e.stdout ?? ""}${e.stderr ?? ""}`);
    console.error(`clang-syntax: ${build} did not configure (above); next: run \`cmake --preset clang\` and fix what it names.`);
    process.exit(2);
  }
}
if (!existsSync(dbPath)) {
  console.error(`clang-syntax: ${dbPath} missing; next: run \`cmake --preset clang\` first (or \`make clang-syntax\`, which does).`);
  process.exit(2);
}

const git = (...a) => execFileSync("git", a, { cwd: ROOT, encoding: "utf8", maxBuffer: 1 << 28 });
const lines = (s) => s.split("\n").filter(Boolean);

// A command line as the database holds it, cut into arguments (quotes and backslashes as a
// shell reads them).
function words(command) {
  const out = [];
  let cur = "";
  let quote = "";
  let any = false;
  for (let i = 0; i < command.length; i++) {
    const c = command[i];
    if (quote) {
      if (c === quote) quote = "";
      else if (c === "\\" && quote === '"' && i + 1 < command.length) cur += command[++i];
      else cur += c;
    } else if (c === '"' || c === "'") {
      quote = c;
      any = true;
    } else if (c === "\\" && i + 1 < command.length) {
      cur += command[++i];
      any = true;
    } else if (c === " " || c === "\t" || c === "\n") {
      if (cur !== "" || any) out.push(cur);
      cur = "";
      any = false;
    } else {
      cur += c;
    }
  }
  if (cur !== "" || any) out.push(cur);
  return out;
}

// The database's command for one file as Clang's front end takes it.
const DROP_WITH_VALUE = new Set(["-o", "-MF", "-MT", "-MQ"]);
const DROP = /^(-c|-MD|-MMD|-MP|-g.*|-fsanitize=.*|-fno-sanitize.*|-fdebug-prefix-map=.*|-fno-omit-frame-pointer|-flto.*|-fno-fat-lto-objects|-fdiagnostics-color.*)$/;
function frontEnd(entry) {
  const all = entry.arguments ?? words(entry.command);
  // The compiler, behind any launcher (ccache): everything before the first option.
  let i = all.findIndex((a) => a.startsWith("-"));
  if (i < 0) i = all.length;
  const out = ["-fsyntax-only", "-Wno-unknown-warning-option", "-fno-color-diagnostics", ...gccLibrary];
  for (; i < all.length; i++) {
    const a = all[i];
    if (DROP_WITH_VALUE.has(a)) i++;
    else if (!DROP.test(a)) {
      out.push(a);
      // A generated header this directory lacks is read from the built one.
      if (headersFrom && a.startsWith(`-I${buildAbs}/`)) {
        const other = headersFrom + a.slice(2 + buildAbs.length);
        if (existsSync(other)) out.push(`-I${other}`);
      }
    }
  }
  return out;
}

// The generated headers no compiled program stands behind, made now (--generate).
if (args.includes("--generate")) {
  const ninja = (...a) => execFileSync("ninja", ["-C", resolve(build), ...a], { encoding: "utf8", maxBuffer: 1 << 28 });
  const cheap = [];
  for (const line of lines(ninja("-t", "targets", "all"))) {
    const [target, rule] = line.split(": ");
    if (rule !== "CUSTOM_COMMAND" || target.startsWith("/") || !/\.(hpp|h|inc)$/.test(target)) continue;
    if (!lines(ninja("-t", "inputs", target)).some((i) => /\.(o|obj)$/.test(i))) cheap.push(target);
  }
  if (cheap.length) {
    try {
      execFileSync("ninja", ["-C", resolve(build), ...cheap], { stdio: ["ignore", "pipe", "inherit"], maxBuffer: 1 << 28 });
    } catch {
      console.error("clang-syntax: the generated headers did not build (above); next: run that ninja step by hand and fix what it names.");
      process.exit(2);
    }
  }
  console.log(`clang-syntax: ${cheap.length} generated headers made.`);
}

const db = JSON.parse(readFileSync(dbPath, "utf8"));
const commands = new Map(); // tree-relative .cpp -> its entry
const roots = new Set([""]); // tree-relative directories an #include "..." is read from
for (const e of db) {
  const file = relative(ROOT, resolve(e.directory, e.file));
  if (file.startsWith("..") || !file.endsWith(".cpp")) continue;
  if (!commands.has(file)) commands.set(file, e);
}
const tracked = new Set(lines(git("ls-files", "--cached", "--others", "--exclude-standard", "*.cpp", "*.hpp", "*.h", "*.inc")));
for (const e of commands.values()) {
  const all = e.arguments ?? words(e.command);
  for (let i = 0; i < all.length; i++) {
    const dir = all[i] === "-I" || all[i] === "-isystem" ? all[++i] : all[i].startsWith("-I") ? all[i].slice(2) : "";
    if (!dir) continue;
    const rel = relative(ROOT, resolve(e.directory, dir));
    if (!rel.startsWith("..")) roots.add(rel);
  }
}

let files = [...commands.keys()].filter((f) => tracked.has(f)).sort();
const total = files.length;

if (base) {
  let from = base;
  try {
    from = git("merge-base", base, "HEAD").trim();
  } catch {
    // A shallow clone has no merge base; the ref itself is the best there is.
  }
  let changed;
  try {
    changed = [...lines(git("diff", "--name-only", "--diff-filter=d", from, "--")), ...lines(git("ls-files", "--others", "--exclude-standard"))];
  } catch {
    console.error(`clang-syntax: cannot diff against ${base} (a shallow clone? fetch it first); checking every file.`);
    changed = null;
  }
  if (changed && changed.includes("tools/clang-syntax.mjs")) {
    console.log(`clang-syntax: the check itself changed since ${base}; checking all ${total} files.`);
  } else if (changed) {
    // Who includes whom, from the tree's own text: each file's quoted includes, read from its
    // own directory and then from every include root the build names.
    const includers = new Map(); // header -> files that include it
    for (const f of tracked) {
      let text;
      try {
        text = readFileSync(join(ROOT, f), "utf8");
      } catch {
        continue;
      }
      for (const m of text.matchAll(/^[ \t]*#[ \t]*include[ \t]*"([^"]+)"/gm)) {
        const hit = [dirname(f), ...roots].map((r) => join(r, m[1])).find((p) => tracked.has(p));
        if (!hit) continue;
        if (!includers.has(hit)) includers.set(hit, []);
        includers.get(hit).push(f);
      }
    }
    const pick = new Set();
    for (const c of changed) {
      if (commands.has(c)) {
        pick.add(c);
        continue;
      }
      if (!/\.(hpp|h|inc)$/.test(c) || !tracked.has(c)) continue;
      // The nearest source file this build compiles that reads the header.
      const seen = new Set([c]);
      let level = [c];
      let found = "";
      while (level.length && !found) {
        const next = [];
        for (const h of level) {
          for (const f of (includers.get(h) ?? []).sort()) {
            if (seen.has(f)) continue;
            seen.add(f);
            if (commands.has(f)) {
              found ||= f;
            } else {
              next.push(f);
            }
          }
        }
        level = next;
      }
      if (found) pick.add(found);
    }
    files = files.filter((f) => pick.has(f));
    const left = changed.filter((c) => c.endsWith(".cpp") && tracked.has(c) && !commands.has(c)).length;
    console.log(`clang-syntax: ${files.length} of ${total} files reach the change since ${base}.`);
    if (left) console.log(`clang-syntax: ${left} changed files are not in this build (${build}); a build with every feature on checks them.`);
  }
}

if (args.includes("--list")) {
  for (const f of files) console.log(f);
  process.exit(0);
}
if (!files.length) {
  console.log("clang-syntax: nothing to check.");
  process.exit(0);
}
hasClang();

console.log(`clang-syntax: ${clang} -fsyntax-only over ${files.length} files, ${jobs} at a time.`);
const failed = [];
const unmade = []; // files that include a generated header this directory does not hold
// A failure that is only a missing header of the build's own making.
function onlyUnmade(text) {
  const errors = text.split("\n").filter((l) => /(?:fatal )?error: /.test(l));
  if (errors.length !== 1) return false;
  const m = errors[0].match(/fatal error: '([^']+)' file not found/);
  if (!m) return false;
  // The tree's own headers are all on disk, so a quoted include that is missing is the build's.
  return ![...roots].some((r) => existsSync(join(ROOT, r, m[1]))) && !existsSync(join(buildAbs, m[1])) && /\.(hpp|h|inc)$/.test(m[1]);
}
let next = 0;
function one() {
  if (next >= files.length) return Promise.resolve();
  const file = files[next++];
  const e = commands.get(file);
  return new Promise((done) => {
    const p = spawn(clang, frontEnd(e), { cwd: e.directory, stdio: ["ignore", "pipe", "pipe"] });
    let text = "";
    p.stdout.on("data", (d) => (text += d));
    p.stderr.on("data", (d) => (text += d));
    p.on("error", (err) => {
      text += String(err);
    });
    p.on("close", (code) => {
      if (code !== 0 && onlyUnmade(text)) {
        unmade.push(file);
      } else if (code !== 0) {
        failed.push(file);
        process.stdout.write(text.endsWith("\n") || !text ? text : text + "\n");
      }
      done();
    });
  }).then(one);
}
await Promise.all(Array.from({ length: Math.min(jobs, files.length) }, one));

if (failed.length) {
  console.error(
    `clang-syntax: Clang refuses ${failed.length} of ${files.length} files (above): ${failed.sort().slice(0, 20).join(" ")}${failed.length > 20 ? " ..." : ""}.\n` +
      "next: fix each at its file and line; the flag in [-W...] names the rule, and GCC does not have it, so only this check and the macOS build see it.",
  );
  process.exit(1);
}
if (unmade.length) {
  console.log(
    `clang-syntax: ${unmade.length} files include a header this directory has not generated (${build} is not built); the check after a whole build (precheck, the merge queue) covers them.`,
  );
}
console.log(`clang-syntax: ${files.length - unmade.length} files clean.`);
