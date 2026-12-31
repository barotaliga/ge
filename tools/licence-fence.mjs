#!/usr/bin/env node
// Keeps searches out of the GPL-3.0 directories of this tree (a game module such as
// games/shooters_edge/games/rtcw/, its bots' half, its tests, its porting data) in a session that has not said it works
// there. A search over all of games/shooters_edge/ otherwise prints GPL-3.0 code, and a session
// that has read a line of it may write no GPL-2.0 and no MPL code (AGENTS.md, ONE LICENCE PER SESSION).
//
//   node tools/licence-fence.mjs on       put the fence up; left down when this checkout read GPL-3.0 source
//   node tools/licence-fence.mjs off      take it down: the session that works in the GPL-3.0 module
//   node tools/licence-fence.mjs status   what is fenced, and whether the fence is up
//   node tools/licence-fence.mjs selftest a tiny tree searched with the fence up and down
//
// The fence is a .gitignore beside each fenced directory, which names it and itself: an agent
// shell's `grep` and `rg` read those files and git never sees them. It is written here and never
// committed: git would hide the module's own new files from the session that adds them. The
// tracked .ignore at the root says the same to rg in every checkout, with nothing run; the selftest
// holds the two together. A search that NAMES the directory still searches it, by both.
// tools/session-start.sh and `lift.mjs read GPL-2.0-or-later` put it up, `lift.mjs read
// GPL-3.0-or-later` takes it down. NOT held by it: `git grep`, `git diff`, `git log -p`, `find`
// with `cat` or `xargs`, and the plain grep binary (`timeout grep`, `xargs grep`, a script's grep: only
// the agent shell's own `grep` reads ignore files): leave the directory out of those by hand.
//
// ge:summary Keeps an agent's searches out of the tree's GPL-3.0 directories until it says that it
// ge:summary works there
// ge:keywords licence, gpl, fence, search, grep, ripgrep, ignore, rtcw, stray-lines, one-licence
// ge:skill lift
import { execFileSync, spawnSync } from "node:child_process";
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, unlinkSync, writeFileSync } from "node:fs";
import { tmpdir } from "node:os";
import { basename, dirname, join, resolve } from "node:path";
import { reads } from "./lift.mjs";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const MARK = "# written by tools/licence-fence.mjs, never committed: GPL-3.0 code a search must name";

// The fenced paths, relative to the root: every directory whose LICENSE.md is GPL-3.0-or-later,
// and a game module's tests, which take its licence by their names (tests/<module>_*).
export function fenced(root = ROOT) {
  const dirs = execFileSync("git", ["ls-files", "--cached", "--", "*/LICENSE.md"], { cwd: root, encoding: "utf8" })
    .split("\n").filter((f) => f && existsSync(join(root, f)) &&
      readFileSync(join(root, f), "utf8").match(/\bGPL-[23]\.0-or-later\b/)?.[0] === "GPL-3.0-or-later").map(dirname);
  return [...dirs.map((d) => `${d}/`), ...dirs.filter((d) => d.startsWith("games/")).map((d) => `tests/${basename(d)}_*`)].sort();
}
// What to add to a command the fence does not hold.
export const outWords = (list = fenced()) => list.filter((p) => !p.startsWith("porting/")).map((p) => `':!${p.replace(/\/$/, "")}'`).join(" ");

function byParent(root) {
  const out = new Map();
  for (const p of fenced(root)) {
    const at = dirname(p.replace(/\/$/, ""));
    out.set(at, [...(out.get(at) ?? []), `/${basename(p)}${p.endsWith("/") ? "/" : ""}`]);
  }
  return out;
}
const ours = (f) => existsSync(f) && readFileSync(f, "utf8").startsWith(MARK);
export function fenceOn(root = ROOT) {
  for (const [at, names] of byParent(root)) {
    const f = join(root, at, ".gitignore");
    if (existsSync(f) && !ours(f)) { console.error(`licence-fence: ${at}/.gitignore is somebody's own file, so ${names.join(", ")} there is not fenced from grep; next: leave it out of a search by hand`); continue; }
    writeFileSync(f, `${MARK}\n/.gitignore\n${names.join("\n")}\n`);
  }
}
export function fenceOff(root = ROOT) {
  for (const at of byParent(root).keys()) if (ours(join(root, at, ".gitignore"))) unlinkSync(join(root, at, ".gitignore"));
}
export const fenceUp = (root = ROOT) => [...byParent(root).keys()].some((at) => ours(join(root, at, ".gitignore")));
// The module's files git cannot see while the fence is up, or [].
export function hiddenFiles(root = ROOT) {
  if (!fenceUp(root)) return [];
  return execFileSync("git", ["ls-files", "--others", "--ignored", "--exclude-standard", "--", ...fenced(root)], { cwd: root, encoding: "utf8" })
    .split("\n").filter(Boolean);
}
// What a session that must stay out is told.
export const warning = (list = fenced()) => !list.length ? "" :
  `STAY OUT of ${list.join(", ")}: GPL-3.0 code, and one line of it read ends what this session may write. grep and rg now pass over them unless a command names them; ` +
  `timeout grep, xargs grep, find with cat, git grep, git diff and git log -p do not: end the git ones with -- . ${outWords(list)}`;

function selftest() {
  let ok = true;
  const want = (what, got, exp) => { if (got !== exp) { ok = false; console.error(`licence-fence selftest: ${what}: got "${got}", want "${exp}"; next: fix tools/licence-fence.mjs`); } };
  const t = mkdtempSync(join(tmpdir(), "ge-fence-"));
  try {
    const put = (f, text) => { mkdirSync(dirname(join(t, f)), { recursive: true }); writeFileSync(join(t, f), text); };
    put("games/g/LICENSE.md", "GPL-2.0-or-later"); put("games/g/two/a.cpp", "needle\n");
    put("games/g/three/LICENSE.md", "GPL-3.0-or-later, over GPL-2.0-or-later code"); put("games/g/three/b.cpp", "needle\n");
    put("tests/three_b_test.cpp", "needle\n"); put("tests/two_a_test.cpp", "needle\n");
    const git = (...a) => execFileSync("git", a, { cwd: t, encoding: "utf8" });
    git("init", "-q"); git("add", ".");
    want("what is fenced", fenced(t).join(" "), "games/g/three/ tests/three_*");
    const rg = (...a) => (spawnSync("rg", ["-l", "--sort", "path", "needle", ...a], { cwd: t, encoding: "utf8" }).stdout ?? "").trim().split("\n").join(" ");
    const has = spawnSync("rg", ["--version"]).status === 0;
    const all = "games/g/three/b.cpp games/g/two/a.cpp tests/three_b_test.cpp tests/two_a_test.cpp";
    if (has) want("a search with no fence", rg("games", "tests"), all);
    fenceOn(t);
    want("the fence is up", fenceUp(t), true);
    want("git does not see the fence", git("status", "--short", "-uall").split("\n").filter((l) => l.startsWith("??")).join(" "), "");
    put("games/g/three/new.cpp", "x\n");
    want("a new file behind it is named", hiddenFiles(t).join(" "), "games/g/three/new.cpp");
    if (has) {
      want("a search over everything", rg("games", "tests"), "games/g/two/a.cpp tests/two_a_test.cpp");
      want("a search over the game", rg("games/g"), "games/g/two/a.cpp");
      want("a search that names the module", rg("games/g/three"), "games/g/three/b.cpp");
    }
    fenceOff(t);
    want("the fence is down", fenceUp(t), false);
    if (has) want("a search with the fence down", rg("games", "tests"), all);
  } finally { rmSync(t, { recursive: true, force: true }); }
  const tracked = readFileSync(join(ROOT, ".ignore"), "utf8").split("\n").filter((l) => l && !l.startsWith("#")).map((l) => l.slice(1)).sort();
  want(".ignore lists every GPL-3.0 path of the tree", tracked.join(" "), fenced().join(" "));
  if (ok) console.log("licence-fence selftest: ok");
  return ok;
}

if (process.argv[1] && resolve(process.argv[1]) === resolve(new URL(import.meta.url).pathname)) {
  const cmd = process.argv[2];
  if (cmd === "on") {
    if (reads().some((r) => r.licence.startsWith("GPL-3.0"))) console.log("licence-fence: left down: this checkout has read GPL-3.0 source (.cache/lift/read.json), so its session works there");
    else { fenceOn(); console.log(`licence-fence: up. ${warning()}. The session that works there: node tools/lift.mjs read GPL-3.0-or-later --source=ge takes it down`); }
  } else if (cmd === "off") { fenceOff(); console.log("licence-fence: down; grep searches every directory (rg still passes over them unless the command names one)"); }
  else if (cmd === "status") console.log(`licence-fence: ${fenceUp() ? "up" : "down"}: ${fenced().join(", ") || "no GPL-3.0 directory in this tree"}`);
  else if (cmd === "selftest") process.exit(selftest() ? 0 : 1);
  else { console.error("licence-fence: unknown command; next: node tools/licence-fence.mjs on (or off, status, selftest)"); process.exit(2); }
}
