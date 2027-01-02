// THE PLUGIN CONTRACT's check (docs/architecture.md § Plugins; run by `make agents-check`).
// Reads each genres/<name>/, kits/<name>/ and games/<game>/kits/<name>/CMakeLists.txt's one `ge_add_genre(<name> ENGINE ... PLUGINS ...)`
// call (and its APP list, the engine targets the plugin's app/ half links) and holds the tree to
// it:
//   - the name is one lower-case word, equal to the directory, and shadows no engine/ directory;
//   - every plugin has its skill at .agents/skills/<name>/, and every tagged file in the plugin
//     names that skill in its ge:skill line;
//   - every #include "<root>/..." in a plugin reaches only itself, an engine directory whose
//     target it lists under ENGINE, or a plugin it lists under PLUGINS (and from app/, an engine
//     directory whose target it lists under APP; from cli/, the game CLI's engine/cli/game too);
//     never games/ or tools/;
//   - the PLUGINS graph has no cycle;
//   - nothing under engine/ includes a plugin, and no plugin's name is a games/ directory;
//   - THE LICENCE LINE: a plugin or game whose directory holds a LICENSE.md naming
//     GPL-2.0-or-later is GPL; everything else is MPL-2.0 (README § License). An MPL plugin never
//     lists a GPL plugin, and an MPL game never includes one, so no MPL binary links GPL code.
//   - THE LICENCE TIERS: every file's tier is its nearest LICENSE.md's (MPL-2.0 below
//     GPL-2.0-or-later below GPL-3.0-or-later; no LICENSE.md, or one naming neither GPL, is
//     MPL-2.0), and no file includes a file of a higher tier, so nothing GPL-2.0-or-later depends on
//     GPL-3.0 code. A GAME MODULE is a directory games/<game>/games/<id>/ with a LICENSE.md of its own
//     (one classic game's code, picked at build time: cmake/Licence.cmake), and no module
//     includes another module's files, its defs/ excepted (a module's numbers and pure functions,
//     which remix reads from another game);
//   - A GAME'S LOWER LAYER: games/<game>/classic/ and every games/<game>/games/<id>/defs/ include
//     nothing else of the game.
//   - ONE MODULE SHAPE (warnings for now, row M93e): every classic game's folder
//     games/shooters_edge/games/<id>/ (one with a defs/) is held to docs/porting-games.md § One shape for
//     every game: its LICENSE.md, its folders, a `<id>_module.cpp` in each folder that registers
//     rows, its cvars files, its menu on the `OwnLook` seam, its classic-enhance effects file, its
//     recordings' conversion and TV in net/. `--shape-table` prints the seams by game as a table.
//   - THE SHELL IS THE DEFAULT (M106): no shared folder of games/shooters_edge defaults or falls
//     back to a game's enum value, id or folder; the ones there are today are KNOWN_DEFAULTS.
//
// ge:summary Checks the plugin contract: names, skills, declared dependencies, no cycles
// ge:keywords plugin plugins check depends include direction engine-plugin-game ge_add_genre
// ge:skill plugins write-code
import { execFileSync } from "node:child_process";
import { existsSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";

const ROOT = new URL("..", import.meta.url).pathname;
const errors = [];
const err = (msg) => errors.push(msg);
const dirs = (p) =>
  existsSync(join(ROOT, p))
    ? readdirSync(join(ROOT, p), { withFileTypes: true }).filter((d) => d.isDirectory()).map((d) => d.name)
    : [];
const files = (p) =>
  execFileSync("git", ["ls-files", "--cached", "--others", "--exclude-standard", p], { cwd: ROOT, encoding: "utf8" })
    .split("\n")
    .filter((f) => f && existsSync(join(ROOT, f)));
// The folders of engine/ that hold several modules each (cli/, the command lines; hops/, forward
// and proxy): a module there is named "<group>/<module>", as its headers are.
const ENGINE_GROUPS = dirs("engine").filter((d) => !existsSync(join(ROOT, "engine", d, "module.cmake")) &&
  dirs(`engine/${d}`).some((c) => existsSync(join(ROOT, "engine", d, c, "module.cmake"))));
const includes = (f) => [...readFileSync(join(ROOT, f), "utf8").matchAll(/^\s*#\s*include\s+"([^"/]+)\/(?:([^"/]+)\/)?/gm)]
  .map((m) => (m[2] && ENGINE_GROUPS.includes(m[1]) ? `${m[1]}/${m[2]}` : m[1]));

// Which engine target each engine/ directory is built into: each engine/<module>/module.cmake's
// ge_module(ge_<target> [DIRS <dir>...]) calls (cmake/Modules.cmake), the file's own directory
// when it names none.
const ENGINE_TARGET = {};
const engineDirs = dirs("engine").flatMap((d) => (ENGINE_GROUPS.includes(d) ? dirs(`engine/${d}`).map((c) => `${d}/${c}`) : [d]));
for (const d of engineDirs) {
  const mc = join("engine", d, "module.cmake");
  if (!existsSync(join(ROOT, mc))) continue;
  const text = readFileSync(join(ROOT, mc), "utf8").replace(/#.*$/gm, "");
  for (const call of text.matchAll(/ge_module\s*\(([^)]*)\)/g)) {
    const words = call[1].split(/\s+/).filter(Boolean);
    const target = words[0].replace(/^ge_/, "");
    const at = words.indexOf("DIRS");
    const owned = [];
    if (at >= 0) for (const w of words.slice(at + 1)) { if (/^[A-Z_]+$/.test(w)) break; owned.push(w); }
    for (const o of owned.length ? owned : [d]) ENGINE_TARGET[o] ??= target;
  }
}
for (const d of engineDirs) {
  if (!ENGINE_TARGET[d]) err(`engine/${d}/ is built into no target: add engine/${d}/module.cmake ending in ge_module(ge_${d} ...), or name it in another module's DIRS (cmake/Modules.cmake).`);
}

const plugins = new Map();
// A plugin is genres/<name>/ (a genre: shooter, racing), kits/<name>/ (a kit) or
// games/<game>/kits/<name>/ (a kit one game owns).
const PLUGIN_ROOTS = ["genres", "kits", ...dirs("games").map((g) => `games/${g}/kits`)];
const pluginDirs = PLUGIN_ROOTS.flatMap((top) => dirs(top).map((name) => ({ name, dir: `${top}/${name}` })));
for (const { name, dir } of pluginDirs) {
  if (pluginDirs.find((p) => p.name === name).dir !== dir) err(`${dir} has the same name as ${pluginDirs.find((p) => p.name === name).dir}/: "${name}/x.hpp" would be ambiguous. Rename one.`);
  const cm = join(dir, "CMakeLists.txt");
  if (!existsSync(join(ROOT, cm))) {
    err(`${dir}/ has no CMakeLists.txt. Add one ge_add_genre(${name} ENGINE core) call (skill: plugins).`);
    continue;
  }
  const call = readFileSync(join(ROOT, cm), "utf8").replace(/#.*$/gm, "").match(/ge_add_genre\s*\(([^)]*)\)/);
  if (!call) {
    err(`${cm} has no ge_add_genre(...) call. A plugin's CMakeLists.txt is that one call (skill: plugins).`);
    continue;
  }
  const words = call[1].split(/\s+/).filter(Boolean);
  const decl = { name: words[0], dir, engine: [], plugins: [], app: [] };
  let list = null;
  for (const w of words.slice(1)) {
    if (w === "ENGINE") list = decl.engine;
    else if (w === "PLUGINS") list = decl.plugins;
    else if (w === "APP") list = decl.app;
    else if (list) list.push(w);
    else err(`${cm}: '${w}' is outside an ENGINE, PLUGINS or APP list.`);
  }
  if (decl.name !== name) err(`${cm} declares '${decl.name}'; a plugin's name is its directory's ('${name}').`);
  if (!/^[a-z][a-z0-9]*$/.test(name)) err(`${dir}: a plugin name is one lower-case word (skill: plugins).`);
  if (engineDirs.includes(name) || ENGINE_GROUPS.includes(name)) err(`${dir} shadows engine/${name}/: "${name}/x.hpp" would be ambiguous. Rename the plugin.`);
  if (existsSync(join(ROOT, "games", name))) err(`${dir} has the same name as games/${name}/. Rename the plugin.`);
  plugins.set(name, decl);
}

for (const [name, decl] of plugins) {
  const engineTargets = new Set(Object.values(ENGINE_TARGET));
  for (const t of [...decl.engine, ...decl.app]) {
    if (!engineTargets.has(t)) err(`${decl.dir} lists ENGINE ${t}, which is not an engine target (${[...engineTargets].join(", ")}).`);
  }
  for (const p of decl.plugins) {
    if (!plugins.has(p)) err(`${decl.dir} lists PLUGINS ${p}, which is not a directory in genres/, kits/ or games/<game>/kits/.`);
  }
  if (!existsSync(join(ROOT, ".agents/skills", name, "SKILL.md"))) {
    err(`${decl.dir} has no skill: add .agents/skills/${name}/SKILL.md (skill: plugins, § Add a plugin).`);
  }
  const allowed = new Set([name, ...decl.plugins, ...engineDirs.filter((d) => decl.engine.includes(ENGINE_TARGET[d]))]);
  const appAllowed = new Set([...allowed, ...engineDirs.filter((d) => decl.app.includes(ENGINE_TARGET[d]))]);
  for (const f of files(decl.dir)) {
    if (/\.(cpp|hpp|h)$/.test(f)) {
      // A plugin's labs/ is built into the `labs` executable, not the plugin (docs/labs.md), so
      // it may also include the lab framework; its assets/ (a model's data set, engine/assets/
      // data.hpp) into the `assets` executable, so it may include the assets library.
      const isLab = f.startsWith(`${decl.dir}/labs/`);
      const isAsset = f.startsWith(`${decl.dir}/assets/`);
      const isApp = f.startsWith(`${decl.dir}/app/`);
      // Its cli/ is built into ge_<name>_cli, which links the game CLI's module (engine/cli/game).
      const isCli = f.startsWith(`${decl.dir}/cli/`);
      const may = isApp || isLab || isAsset ? appAllowed : allowed;
      for (const root of includes(f)) {
        if (!may.has(root) && !(isLab && root === "lab") && !(isAsset && root === "assets") &&
            !(isCli && root === "cli/game")) {
          err(`${f} includes "${root}/...", which ${decl.dir} does not declare. Add it to ENGINE, ` +
            `PLUGINS or (for app/) APP in ${decl.dir}/CMakeLists.txt if the dependency is right; a plugin never ` +
            `includes a game (skill: plugins).`);
        }
      }
      const skills = readFileSync(join(ROOT, f), "utf8").split("\n", 64).filter((l) => /ge:skill\s/.test(l)).join(" ");
      if (skills && !new RegExp(`ge:skill\\b.*\\b${name}\\b`).test(skills)) {
        err(`${f}: ge:skill must name the plugin's skill '${name}' (first), so make find and the index route here.`);
      }
    }
  }
}

// No cycle in the PLUGINS graph (depth-first, three colours).
const state = new Map();
const visit = (n, path) => {
  if (state.get(n) === 1) return err(`plugin dependency cycle: ${[...path, n].join(" -> ")}. Move the shared part into a plugin both depend on.`);
  if (state.get(n) === 2 || !plugins.has(n)) return;
  state.set(n, 1);
  for (const d of plugins.get(n).plugins) visit(d, [...path, n]);
  state.set(n, 2);
};
for (const n of plugins.keys()) visit(n, []);

// The licence line: MPL-2.0 code never depends on GPL-2.0-or-later code.
const isGpl = (dir) => {
  const f = join(ROOT, dir, "LICENSE.md");
  return existsSync(f) && readFileSync(f, "utf8").includes("GPL-2.0-or-later");
};
const gplPlugins = new Set([...plugins.keys()].filter((n) => isGpl(plugins.get(n).dir)));
for (const [name, decl] of plugins) {
  if (gplPlugins.has(name)) continue;
  for (const p of decl.plugins) {
    if (gplPlugins.has(p)) err(`${decl.dir} (MPL-2.0) lists the GPL plugin ${p}: an MPL binary would link GPL code. Move the shared part into an MPL plugin, or make ${decl.dir} GPL with a LICENSE.md (README § License).`);
  }
}
for (const game of dirs("games")) {
  if (isGpl(`games/${game}`)) continue;
  for (const f of files(`games/${game}`)) {
    if (!/\.(cpp|hpp|h)$/.test(f)) continue;
    for (const root of includes(f)) {
      if (gplPlugins.has(root)) err(`${f} includes the GPL plugin "${root}/" from an MPL-2.0 game. Keep the game free of GPL code, or make games/${game} GPL with a LICENSE.md (README § License).`);
    }
  }
}

// The licence tiers: no file includes one of a higher tier, and no game module another's files.
const TIERS = ["MPL-2.0", "GPL-2.0-or-later", "GPL-3.0-or-later"];
const tierCache = new Map();
const licenceFile = (dir) => {
  // The nearest directory at or above `dir` (repository-relative) holding a LICENSE.md, or "".
  for (let d = dir; ; d = d.includes("/") ? d.slice(0, d.lastIndexOf("/")) : "") {
    if (d && existsSync(join(ROOT, d, "LICENSE.md"))) return d;
    if (!d) return "";
  }
};
const tierOf = (dir) => {
  if (tierCache.has(dir)) return tierCache.get(dir);
  const at = licenceFile(dir);
  let tier = 0;
  if (at) {
    const text = readFileSync(join(ROOT, at, "LICENSE.md"), "utf8");
    tier = text.includes("GPL-3.0-or-later") ? 2 : text.includes("GPL-2.0-or-later") ? 1 : 0;
  }
  tierCache.set(dir, tier);
  return tier;
};
const moduleOf = (dir) => {
  const at = licenceFile(dir);
  return /^games\/[^/]+\/games\/[^/]+$|^games\/[^/]+\/(?!games\/|kits\/)[^/]+$/.test(at) ? at : "";
};
const dirOf = (f) => (f.includes("/") ? f.slice(0, f.lastIndexOf("/")) : "");
const fullIncludes = (f) => [...readFileSync(join(ROOT, f), "utf8").matchAll(/^\s*#\s*include\s+"([^"]+\/[^"]+)"/gm)].map((m) => m[1]);
const resolveInclude = (from, inc) => {
  for (const base of [dirOf(from), "engine", ...PLUGIN_ROOTS, "games", ""]) {
    const p = base ? `${base}/${inc}` : inc;
    if (existsSync(join(ROOT, p))) return p;
  }
  return "";
};
for (const f of [...files("engine"), ...files("genres"), ...files("kits"), ...files("games"), ...files("bot")]) {
  if (!/\.(cpp|hpp|h)$/.test(f)) continue;
  const myTier = tierOf(dirOf(f)), myModule = moduleOf(dirOf(f));
  for (const inc of fullIncludes(f)) {
    const target = resolveInclude(f, inc);
    if (!target) continue;
    const theirTier = tierOf(dirOf(target)), theirModule = moduleOf(dirOf(target));
    if (theirTier > myTier) err(`${f} (${TIERS[myTier]}) includes ${target} (${TIERS[theirTier]}): a lower licence tier never depends on a higher one. Move the shared part down a tier, or move ${f} up (README § License).`);
    // A module's defs/ (its numbers and pure functions) is what another game may read, for remix.
    if (myModule && theirModule && myModule !== theirModule && !/\/defs\//.test(target)) err(`${f} (game module ${myModule}) includes ${target} from the module ${theirModule}: no module includes another's files outside its defs/. Move the shared part into the game's classic layer, the module's defs/ or a genre module (docs/goals/M60.md).`);
  }
}

// A GAME'S LOWER LAYER: games/<game>/classic/ (what its game modules share) and every
// games/<game>/games/<id>/defs/ (a module's numbers and pure functions) sit below the rest of the game,
// so they include the engine, the genre modules, the layer and the defs, and nothing else of the game.
for (const f of files("games")) {
  if (!/\.(cpp|hpp|h)$/.test(f)) continue;
  const m = f.match(/^games\/([^/]+)\/(classic\/|games\/[^/]+\/defs\/)/);
  if (!m || f.includes("/labs/")) continue;
  for (const inc of fullIncludes(f)) {
    if (!inc.startsWith(`${m[1]}/`)) continue;
    if (!new RegExp(`^${m[1]}/(classic/|games/[^/]+/defs/)`).test(inc)) err(`${f} includes "${inc}": the game's classic layer and a module's defs/ sit below the rest of the game and include only the engine, the genre modules, the layer and the defs. Move the piece it needs down, or the caller up (docs/architecture.md § Plugins).`);
  }
}

// ONE MODULE SHAPE: what each classic game's module holds, by the pattern each area follows
// (docs/porting-games.md § One shape for every game), held by KNOWN_GAPS below (M93e).
const SE = "games/shooters_edge";
const MODULES = `${SE}/games`;  // the game modules' folder
const ls = (p) => (existsSync(join(ROOT, p)) ? readdirSync(join(ROOT, p)) : []);
const SHAPE = [
  ["licence", "a LICENSE.md of its own", (id) => ls(`${MODULES}/${id}`).includes("LICENSE.md")],
  ...["defs", "net", "server", "client", "hud", "menu", "bots"].map((d) => [
    `${d}/`, `its ${d}/ folder`, (id) => ls(`${MODULES}/${id}/${d}`).length > 0]),
  ...["net", "server", "client", "bots"].map((d) => [
    `${d} rows`, `${d}/${"<id>"}_module.cpp registering the folder's rows`,
    (id) => ls(`${MODULES}/${id}/${d}`).some((f) => f.startsWith(`${id}_`) && f.endsWith("_module.cpp"))]),
  ["cvars", "client/<id>_cvars.cpp", (id) => ls(`${MODULES}/${id}/client`).includes(`${id}_cvars.cpp`)],
  ["net cvars", "<id>_net_cvars.cpp apart from the other cvars",
    (id) => ["client", "net"].some((d) => ls(`${MODULES}/${id}/${d}`).includes(`${id}_net_cvars.cpp`))],
  ["OwnLook", "a menu/ page drawn through the OwnLook seam (menu/own_look.hpp)",
    (id) => ls(`${MODULES}/${id}/menu`).some((f) => readFileSync(join(ROOT, MODULES, id, "menu", f), "utf8").includes("OwnLook"))],
  ["effects row", "client/<id>_world_fx.cpp: its row of the effect loop's table (client/effects/world_fx.hpp's FxModule), what only it draws",
    (id) => ls(`${MODULES}/${id}/client`).includes(`${id}_world_fx.cpp`) &&
      readFileSync(join(ROOT, MODULES, id, "client", `${id}_world_fx.cpp`), "utf8").includes("FxModule")],
  ["TV in net/", "all of TV in net/ (served, relayed, the face), none in client/",
    (id) => ls(`${MODULES}/${id}/net`).some((f) => /_tv[._]/.test(f)) &&
      !ls(`${MODULES}/${id}/client`).some((f) => /_tv[._]/.test(f))],
];
// THE KNOWN GAPS: each gap a game has today, with the row that closes it. A gap not listed here
// fails the check (a game may not fall behind the shape); a listed gap that now passes fails too,
// until its line is taken out (so the list only shrinks). Listed gaps print as warnings.
// A game still being filled in (STILL_FILLING) only warns when a listed gap closes, so the pull
// request that adds a system's folder lands without touching this file; whoever edits this file
// next takes the line out.
const KNOWN_GAPS = {
  // Return to Castle Wolfenstein, still being filled in: each line names the row that closes it.
  rtcw: {
    "bots/": "M77k (its bots play a match from server/ today; the seam that seats them elsewhere is left)",
    "bots rows": "M77k",
    "net cvars": "M77j",
  },
  // Doom, still being filled in.
  doom: {
    "net/": "M61u",
    "net rows": "M61u",
    "net cvars": "M61u",
    "server/": "M61l",
    "server rows": "M61l",
    "hud/": "M61j",
    "menu/": "M61r",
    "cvars": "M61r",
    "OwnLook": "M61r",
    "bots/": "M61w",
    "bots rows": "M61w",
    "effects row": "M61i",
    "TV in net/": "M61v",
  },
};
// The games being ported now: a line left behind for a closed gap warns. A game leaves this set with
// its last line in KNOWN_GAPS (held below), and from then on is held like the others. Its folder may
// still be on its way: its lines stand here before the pull request that adds it.
const STILL_FILLING = new Set(["rtcw", "doom"]);
const games = ls(MODULES).filter((id) => ls(`${MODULES}/${id}/defs`).length > 0).sort();
const shape = games.map((id) => SHAPE.map(([, , ok]) => ok(id)));
if (process.argv.includes("--shape-table")) {
  console.log(`| Seam | ${games.map((g) => `\`${g}\``).join(" | ")} |`);
  console.log(`| --- |${games.map(() => " --- |").join("")}`);
  SHAPE.forEach(([name], i) => console.log(`| ${name} | ${shape.map((r) => (r[i] ? "yes" : "**no**")).join(" | ")} |`));
  process.exit(0);
}
let shapeWarnings = 0;
const shapeDoc = "docs/porting-games.md § One shape for every game";
games.forEach((id, g) => SHAPE.forEach(([name, what], i) => {
  const known = KNOWN_GAPS[id]?.[name];
  const lacks = what.replaceAll("<id>", id);
  if (shape[g][i]) {
    if (!known) return;
    const closed = `${MODULES}/${id} now has ${lacks}: take "${name}" out of ${id}'s KNOWN_GAPS in tools/check-plugins.mjs and mark the cell in ${shapeDoc}.`;
    if (!STILL_FILLING.has(id)) return void err(closed);
    shapeWarnings++;
    console.warn(`warn  check-plugins: ${closed} Only a warning while ${id} is in STILL_FILLING: a later pull request may do it.`);
    return;
  }
  if (!known) {
    err(`${MODULES}/${id} lacks ${lacks} (${shapeDoc}). Every game module holds the whole shape: add it, following the area's Best example; only a gap with a roadmap row closing it may be listed in KNOWN_GAPS.`);
    return;
  }
  shapeWarnings++;
  console.warn(`warn  check-plugins: ${MODULES}/${id} lacks ${lacks} (${shapeDoc}); known gap, row ${known}`);
}));
for (const [id, gaps] of Object.entries(KNOWN_GAPS)) {
  for (const name of Object.keys(gaps)) {
    if ((!games.includes(id) && !STILL_FILLING.has(id)) || !SHAPE.some(([n]) => n === name)) err(`KNOWN_GAPS in tools/check-plugins.mjs lists "${name}" for ${id}, which is not a game module or not a seam of SHAPE: take the line out.`);
  }
}

for (const id of STILL_FILLING) {
  if (!Object.keys(KNOWN_GAPS[id] ?? {}).length) err(`STILL_FILLING in tools/check-plugins.mjs lists ${id}, which has no line left in KNOWN_GAPS: take it out, the game holds the whole shape.`);
}

// THE SHELL IS THE DEFAULT (M106): a shared folder of Shooter's Edge (anything but a game module,
// labs/ and bots/) never makes a game its default: no member or argument defaulting to a game's
// enum value, id or folder (`FlashGame game = FlashGame::quake`, `std::string game = "id1"`), and
// no fallback arm naming one (`... ? "q2" : "q1"`, `value_or("qw")`). What nothing names is the
// shell's own; a game's answer lives in its module and reaches shared code through its row
// (docs/porting-games.md § The shell is the default). KNOWN_DEFAULTS lists each one there is
// today, with the row that ends it or why it is not a default: a hit not listed fails, and so
// does a listed one that is gone, until its line is taken out (the list only shrinks).
const GAME_WORD = "(?:quake|q1|qw|nq|q2|q3|rtcw|doom|quake2|quake3|quakeworld)";
const GAME_TEXT = '"(?:q1|qw|nq|q2|q3|rtcw|doom|quake|quake2|quake3|quakeworld|id1|baseq2|baseq3)"';
const GAME_DEFAULTS = [
  ["a default naming a game", new RegExp(`\\b[\\w:<>]+[\\s*&]+\\w+\\s*=\\s*(?:\\w+::${GAME_WORD}|${GAME_TEXT})\\s*[;,)]`)],
  ["a fallback naming a game", new RegExp(`(?:\\?[^:;]*:\\s*|value_or\\(\\s*)(?:\\w+::${GAME_WORD}|${GAME_TEXT})\\s*[;)]`)],
  ["a fallback naming a game", /\bgame_or_quake\b/],
];
// A function's last word naming a game (its `return` right before the function's closing brace):
// what every other case falls back to.
const LAST_RETURN = new RegExp(`^\\s*return\\s+(?:\\w+::${GAME_WORD}|${GAME_TEXT})\\s*;`);
const SHARED_SKIP = new Set(["games", "labs", "bots", "assets", "content", "mods"]);
const KNOWN_DEFAULTS = [
  ["classic/flash_blend.hpp", "game = FlashGame::quake", "not a default: the flash is Quake's and QuakeWorld's alone (its enum names only those two)"],
  ["classic/weapon_predict.hpp", "WeaponRules::quake", "not a default: the prediction is Quake's and its mission packs' alone (its enum names only those)"],
  ["classic/weapon_predict.cpp", "R::quake", "not a default: the prediction is Quake's and its mission packs' alone (its enum names only those)"],
  ["client/remix/remix.cpp", 'kVoice = "q3"', "not a default: the one game with an announcer and awards, which remix lends the others"],
  ["client/remix/remix_voice.cpp", 'kVoiceGame = "q3"', "not a default: the one game with an announcer and awards, which remix lends the others"],
];
const knownSeen = new Set();
for (const f of files(SE)) {
  const rel = f.slice(SE.length + 1);
  if (!/\.(cpp|hpp|h)$/.test(f) || SHARED_SKIP.has(rel.split("/")[0])) continue;
  const lines = readFileSync(join(ROOT, f), "utf8").split("\n");
  lines.forEach((line, i) => {
    const code = line.replace(/\/\/.*$/, "");
    const last = LAST_RETURN.test(code) && /^\}/.test(lines[i + 1] ?? "");
    const hit = last ? ["a fallback naming a game (a function's last return)"] : GAME_DEFAULTS.find(([, re]) => re.test(code));
    if (!hit) return;
    const k = KNOWN_DEFAULTS.findIndex(([p, snip]) => p === rel && code.includes(snip));
    if (k >= 0) return void knownSeen.add(k);
    err(`${f}:${i + 1} has ${hit[0]} (${code.trim()}). The shell is the default (docs/porting-games.md § The shell is the default): leave the value empty, or the shell's own, and let the game's row in its module give the game's answer.`);
  });
}
KNOWN_DEFAULTS.forEach(([p, snip], k) => {
  if (!knownSeen.has(k)) err(`KNOWN_DEFAULTS in tools/check-plugins.mjs lists "${snip}" in ${SE}/${p}, which is no longer there: take the line out (and its line in docs/goals/M106.md's audit, if the row is done).`);
});

// A FILE THAT BUILDS WITHOUT A MODULE NAMES NONE OF ITS HEADERS, GUARDED OR NOT (M121). A single-game
// build (SE_GAMES) drops every source that includes a left-out module's headers
// ("shooters_edge/games/<id>/...", its defs/ excepted), whatever #if is round the include
// (CMakeLists.txt's ge_without_off_modules greps the lines, it does not preprocess). So a test or a
// lab that guards with SE_BUILT_<ID> because it means to build without the game, and registers a
// TEST or GE_LAB where the game may be off (outside a positive guard), must not include the
// module's headers at all: it would vanish from that build without a word. Reach the game through
// a shared seam, or split the part that needs the module into a file of its own.
const GUARDED_IDS = ["q1", "q2", "q3", "rtcw", "doom"];
for (const f of files(".").filter((p) => /\.cpp$/.test(p) && !p.startsWith("build/"))) {
  const text = readFileSync(join(ROOT, f), "utf8");
  if (!/\bSE_BUILT_[A-Z0-9]+\b/.test(text)) continue;
  for (const id of GUARDED_IDS) {
    const macro = `SE_BUILT_${id.toUpperCase()}`;
    if (f.startsWith(`${MODULES}/${id}/`) || !new RegExp(`\\b${macro}\\b`).test(text)) continue;
    // Walk the conditionals: a registration is built only with the module on when some enclosing
    // block is the positive branch of a test of the macro (`#if SE_BUILT_Q3`, or the #else of
    // `#if !SE_BUILT_Q3`).
    const stack = [];
    let loose = 0;
    text.split("\n").forEach((line, i) => {
      const pp = line.match(/^\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)$/);
      if (pp) {
        const [, kw, rest] = pp;
        const names = new RegExp(`\\b${macro}\\b`).test(rest);
        const neg = kw === "ifndef" || new RegExp(`!\\s*(?:defined\\s*\\(?\\s*)?${macro}\\b`).test(rest);
        if (kw.startsWith("if")) stack.push({ names, neg, inElse: false });
        else if (kw === "elif" && stack.length) Object.assign(stack.at(-1), { names: stack.at(-1).names || names, neg, inElse: false });
        else if (kw === "else" && stack.length) stack.at(-1).inElse = true;
        else if (kw === "endif") stack.pop();
        return;
      }
      if (loose || !/^\s*(?:TEST|GE_LAB)\s*\(/.test(line)) return;
      if (!stack.some((s) => s.names && s.neg === s.inElse)) loose = i + 1;
    });
    if (!loose) continue;
    const header = new RegExp(`^#include "shooters_edge/games/${id}/(?!defs/)[^"]*"`, "m");
    const own = f.replace(/\.cpp$/, ".hpp");
    const hit = [f, own].filter((p) => existsSync(join(ROOT, p))).map((p) => readFileSync(join(ROOT, p), "utf8").match(header)).find(Boolean);
    if (hit) err(`${f}:${loose} registers a test or lab where ${macro} may be off, yet names the module's header (${hit[0]}). A single-game build leaves out every file that names a left-out module's header, guarded or not (CMakeLists.txt's ge_without_off_modules), so it vanishes from that build without a word: reach the game through a shared seam, or move the part that needs the module into a file of its own.`);
  }
}

// The engine never reaches up into a plugin.
for (const f of files("engine")) {
  if (!/\.(cpp|hpp|h)$/.test(f)) continue;
  for (const root of includes(f)) {
    if (plugins.has(root)) err(`${f} includes the plugin "${root}/". The engine never depends on a plugin: move the code it needs into engine/ or the caller into the plugin.`);
  }
}

if (errors.length) {
  for (const e of errors) console.error(`check-plugins: ${e}`);
  process.exit(1);
}
console.log(`check-plugins: ok (${plugins.size} plugins; ${shapeWarnings} module-shape warning(s), --shape-table for the table; ${KNOWN_DEFAULTS.length} known shared defaults naming a game)`);
