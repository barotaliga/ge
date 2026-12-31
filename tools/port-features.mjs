// THE PORTING CHECKLIST's check and a game's list of gaps. docs/porting/features.md is the one page
// of every feature the classic games share, and docs/porting/hooks.md names every member of every
// row a game fills; both are only worth going down while they are whole.
//   node tools/port-features.mjs              the check (run by `make agents-check`):
//     - every finished row docs/goals/M<n>.md from M146 on (the page's start) is named on the page;
//     - every `Type::member` there, of a row type hooks.md documents, is a member hooks.md names
//       (another type, as ServerGame, is not a row a game fills and is passed over);
//     - every `<name>_test` there is a file, tests/<name>_test.cpp;
//     - every table has the five columns, and every row of it five cells with something in each.
//   node tools/port-features.mjs --game=<id>  the hook members the page names that the game's module
//     never writes, by feature. It reads names in code (comments and strings left out), so it says
//     where to look, never that a feature works; it always exits 0 on a game that is there. It prints
//     member and file names only, never a line of a module: any session may run it, whatever licence
//     the module has.
//
// ge:summary Holds the porting checklist to the finished rows; lists the hooks a game leaves empty
// ge:keywords porting checklist features hooks gaps port-features missing unfilled member
// ge:keywords classic-game check
// ge:skill port-game
import { existsSync, readFileSync, readdirSync } from "node:fs";
import { join } from "node:path";

const ROOT = new URL("..", import.meta.url).pathname;
const PAGE = "docs/porting/features.md";
const HOOKS = "docs/porting/hooks.md";
const GAMES = "games/shooters_edge/games";
const FIRST = 146;  // the first milestone the page was held to
const COLUMNS = ["Feature", "Shared", "A game connects it by", "See that it works", "Default"];
const read = (path) => readFileSync(join(ROOT, path), "utf8");

// A table line's cells, split on the pipes outside backticks.
const cells = (line) => {
  const out = [""];
  let tick = false;
  for (const ch of line.trim().replace(/^\|/, "").replace(/\|$/, "")) {
    if (ch === "`") tick = !tick;
    if (ch === "|" && !tick) out.push("");
    else out[out.length - 1] += ch;
  }
  return out.map((s) => s.trim());
};

// The row types of hooks.md, each with the members its section names. A `## ` heading names the
// section's types; a paragraph that opens with "`Type` (`its/header.hpp`)" is that type's alone.
// `shared` holds the types whose row is written in a shared header, so never in a game's module.
const readHooks = () => {
  const types = new Map();
  const shared = new Set();
  const add = (names, text) => {
    for (const [, member] of text.matchAll(/`([a-z]\w*)`/g)) for (const t of names) types.get(t).add(member);
  };
  let section = [];
  let now = [];
  for (const line of read(HOOKS).split("\n")) {
    const row = line.startsWith("|") ? cells(line) : null;
    if (row && /shared table/.test(row[1] ?? "")) {
      for (const [, t] of row[0].matchAll(/`([A-Z]\w*)`/g)) shared.add(t);
    }
    if (line.startsWith("## ")) section = now = [...line.matchAll(/`([A-Z]\w*)`/g)].map((m) => m[1]);
    else if (line.trim() === "") now = section;
    const own = /^`([A-Z]\w*)` \(`[^`]*\.hpp`\)/.exec(line);
    if (own) now = [own[1]];
    for (const t of now) if (!types.has(t)) types.set(t, new Set());
    add(now, row ? row[0] : line);
  }
  return { types, shared };
};

// The page: its feature rows, and every hook member and test it names, each with its line.
const readPage = (types) => {
  const page = { text: read(PAGE), rows: [], members: [], tests: [], tables: 0, errors: [] };
  const lines = page.text.split("\n");
  lines.forEach((line, k) => {
    const at = `${PAGE}:${k + 1}`;
    const members = [...line.matchAll(/\b([A-Z]\w*)::(\w+)/g)]
      .filter((m) => types.has(m[1]))
      .map((m) => ({ at, type: m[1], member: m[2] }));
    page.members.push(...members);
    for (const [, test] of line.matchAll(/`(\w+_test)`/g)) page.tests.push({ at, test });
    if (!line.startsWith("|")) return;
    const c = cells(line);
    if (!lines[k - 1]?.startsWith("|")) {
      page.tables++;
      if (c.join("|") !== COLUMNS.join("|")) {
        page.errors.push(`${at}: a table with the columns \`${c.join(" | ")}\`; next: make them \`${COLUMNS.join(" | ")}\``);
      }
      return;
    }
    if (c.every((s) => /^:?-+:?$/.test(s))) return;
    if (c.length !== COLUMNS.length) {
      page.errors.push(
        `${at}: the row "${c[0]}" has ${c.length} cells, not ${COLUMNS.length}; next: write one for each of ` +
          `\`${COLUMNS.join(" | ")}\` (a pipe inside a cell goes in backticks)`,
      );
    }
    c.slice(0, COLUMNS.length).forEach((s, i) => {
      if (s !== "") return;
      page.errors.push(
        `${at}: the row "${c[0]}" says nothing under \`${COLUMNS[i]}\`; next: fill it in ("nothing" where a game ` +
          "has nothing to hand in, `-` where there is no default)",
      );
    });
    page.rows.push({ feature: c[0], members });
  });
  return page;
};

const check = () => {
  const { types } = readHooks();
  const page = readPage(types);
  const errors = page.errors;
  let done = 0;
  for (const f of readdirSync(join(ROOT, "docs/goals")).sort()) {
    const n = Number(/^M(\d+)\.md$/.exec(f)?.[1] ?? 0);
    if (n < FIRST || !/^Status: done\s*$/m.test(read(`docs/goals/${f}`).split("\n")[0])) continue;
    done++;
    if (new RegExp(`\\bM${n}\\b`).test(page.text)) continue;
    errors.push(
      `docs/goals/M${n}.md: the row is done and ${PAGE} never names M${n}, so the next game ported misses it; next: in ` +
        `this pull request add its feature's row to ${PAGE} with (M${n}), or a line under "Nothing to connect" when a ` +
        "new game has nothing to do",
    );
  }
  for (const { at, type, member } of page.members) {
    if (types.get(type).has(member)) continue;
    errors.push(
      `${at}: \`${type}::${member}\` is no member that ${HOOKS} names under \`${type}\`; next: correct the name here, ` +
        `or add the member to its section of ${HOOKS}`,
    );
  }
  for (const { at, test } of page.tests) {
    if (existsSync(join(ROOT, `tests/${test}.cpp`))) continue;
    errors.push(
      `${at}: \`${test}\` has no file tests/${test}.cpp; next: name the test that shows the feature now ` +
        '(`make find Q="<feature>"`), or the lab when the test was retired',
    );
  }
  if (errors.length) {
    for (const e of errors) console.error(`port-features: ${e}`);
    console.error(`port-features: ${errors.length} problem(s). Fix each as it says (${PAGE}'s introduction).`);
    process.exit(1);
  }
  console.log(
    `port-features: ok (${page.rows.length} features in ${page.tables} tables, ${page.members.length} hook members and ` +
      `${page.tests.length} tests named, ${done} finished rows from M${FIRST} on)`,
  );
};

// Every word a module's code writes, its comments and strings (an #include's path too) left out.
const NOT_CODE =
  /\/\/[^\n]*|\/\*[\s\S]*?\*\/|R"([^\s()\\]*)\([\s\S]*?\)\1"|"(?:\\[\s\S]|[^"\\\n])*"|(?<!\w)'(?:\\[^\n]|[^'\\\n])+'/g;
const words = (dir) => {
  const out = new Set();
  for (const f of readdirSync(join(ROOT, dir), { recursive: true })) {
    if (!/\.(cpp|hpp|h|inc)$/.test(f)) continue;
    for (const [w] of read(join(dir, f)).replace(NOT_CODE, " ").matchAll(/[A-Za-z_]\w*/g)) out.add(w);
  }
  return out;
};

const gaps = (id) => {
  const ids = readdirSync(join(ROOT, GAMES), { withFileTypes: true }).filter((d) => d.isDirectory()).map((d) => d.name).sort();
  if (!ids.includes(id)) {
    console.error(
      `port-features: --game=${id}: no module ${GAMES}/${id}/; next: give one of ${ids.join(", ")} (q1 holds Quake and QuakeWorld)`,
    );
    process.exit(1);
  }
  const { types, shared } = readHooks();
  const code = words(`${GAMES}/${id}`);
  const named = readPage(types).rows.filter((r) => r.members.length);
  const empty = new Set();
  const asked = new Set();
  const tables = new Set();
  let short = 0;
  for (const r of named) {
    const missing = new Set();
    for (const { type, member } of r.members) {
      const name = `${type}::${member}`;
      if (shared.has(type)) tables.add(name);
      else asked.add(name);
      if (!shared.has(type) && !code.has(member)) missing.add(name);
    }
    if (!missing.size) continue;
    short++;
    for (const m of missing) empty.add(m);
    console.log(`${r.feature}: ${[...missing].join(", ")} not filled`);
  }
  console.log(
    `port-features: ${id}: ${empty.size} of ${asked.size} hook members not filled, in ${short} of the ${named.length} ` +
      `features that name one`,
  );
  if (tables.size) console.log(`Filled in a shared table, not in the module, so look there (${HOOKS}): ${[...tables].join(", ")}.`);
  console.log(
    "This sees names only: a member found may still do nothing, the features that name no member still have to be " +
      `looked at (${PAGE}), and a member may be left out with a reason, written in the game's row file.`,
  );
};

const args = process.argv.slice(2);
const game = /^--game=(.*)$/.exec(args[0] ?? "");
if (args.length > 1 || (args.length === 1 && !game)) {
  console.error(`port-features: cannot read \`${args.join(" ")}\`; next: give nothing (the check) or --game=<id> (a game's gaps)`);
  process.exit(1);
}
if (game) gaps(game[1]);
else check();
