#!/usr/bin/env node
// WHICH TESTS STILL EARN THEIR KEEP, BY MEASUREMENT (`make test-coverage`, M97d, the `lean-tests`
// skill). Each test file is run alone in a Clang build with source coverage (llvm-cov), and the
// lines of the tree it reaches (tests/, fetched dependencies and generated files left out) are
// compared with every other file's of the same run. A file whose every reached line another file
// reaches too adds no coverage of its own: it is listed as a candidate to cut or fold, unless it
// holds a golden table, a digest or a pixel match (those guard bits, not lines) or it was skipped.
// Nothing is cut here: the list goes into the pull request that cuts, area by area.
//
//   node tools/test-coverage.mjs --groups=core,net      the tests of those executables
//                                                       (tests_<group>, build/<dir>/test-groups.txt)
//   node tools/test-coverage.mjs --tests=core_num_test  only these files (and still compared with
//                                                       every file measured before, kept in DIR/lines/)
//   --build=DIR    the coverage build (default build/coverage): configured on first use with
//                  clang++, -O0, -fprofile-instr-generate -fcoverage-mapping, no sanitizers, no GPU,
//                  no window (a GPU test is skipped there and counted as such)
//   --jobs=N       tests run at a time (default: the cores)
//   --out=FILE     the report (default DIR/test-coverage.tsv): one row a test file, the fewest
//                  lines of its own first
//
// The report's columns: test, the executable, lines reached, lines no other measured file
// reaches, guards (golden, digest, pixel or -), verdict (candidate, keep, skipped, failed).
// Compare only files measured together: a file's own lines are its own among those measured.
//
// ge:summary Per-test-file source coverage in a Clang build: the lines each test file alone
// ge:summary reaches, and the candidates to fold or cut
// ge:keywords coverage llvm-cov test-coverage lean-tests redundant-tests test-cuts profraw
// ge:skill lean-tests
import { execFileSync, spawn } from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

const root = path.resolve(path.dirname(new URL(import.meta.url).pathname), '..');
const args = Object.fromEntries(
  process.argv.slice(2).map((a) => {
    const m = /^--([a-z-]+)(?:=(.*))?$/.exec(a);
    if (!m) fail(`unknown argument ${a}`, 'pass --groups=a,b or --tests=x_test (see the header)');
    return [m[1], m[2] ?? '1'];
  }),
);
const build = path.resolve(root, args.build ?? 'build/coverage');
const jobs = Number(args.jobs ?? os.cpus().length);
const out = path.resolve(root, args.out ?? path.join(build, 'test-coverage.tsv'));
const linesDir = path.join(build, 'lines');

function fail(what, next) {
  console.error(`test-coverage: ${what}\nnext: ${next}`);
  process.exit(2);
}
function run(cmd, argv, opts = {}, hint = '') {
  try {
    return execFileSync(cmd, argv, { stdio: ['ignore', 'pipe', 'inherit'], maxBuffer: 1 << 30, ...opts });
  } catch (e) {
    if (!hint) throw e;
    fail(`${cmd} failed (exit ${e.status})`, hint);
  }
}
function tool(name) {
  for (const n of [name, `${name}-18`, `${name}-19`, `${name}-17`]) {
    try {
      run('which', [n]);
      return n;
    } catch {}
  }
  fail(`${name} is not on PATH`, `install LLVM's tools (apt install llvm) or put ${name} on PATH`);
}

// The coverage build, configured once.
function configure() {
  if (fs.existsSync(path.join(build, 'build.ninja'))) return;
  const flags = '-O0 -fprofile-instr-generate -fcoverage-mapping';
  console.error(`test-coverage: configuring ${path.relative(root, build)} (clang++, coverage, no GPU)`);
  run('cmake', [
    '-S', root, '-B', build, '-G', 'Ninja',
    '-DCMAKE_C_COMPILER=clang', '-DCMAKE_CXX_COMPILER=clang++', '-DCMAKE_BUILD_TYPE=',
    `-DCMAKE_C_FLAGS=${flags}`, `-DCMAKE_CXX_FLAGS=${flags}`,
    '-DCMAKE_EXE_LINKER_FLAGS=-fprofile-instr-generate',
    '-DCMAKE_SHARED_LINKER_FLAGS=-fprofile-instr-generate',
    '-DGE_SANITIZE=OFF', '-DGE_WERROR=OFF', '-DGE_GPU=OFF', '-DGE_PLATFORM=OFF', '-DGE_ENCODERS=OFF',
  ], { stdio: ['ignore', 'ignore', 'inherit'] }, 'the profile runtime may be missing: apt install libclang-rt-18-dev (the libclang_rt.profile of your clang)');
}

configure();
const groupsFile = path.join(build, 'test-groups.txt');
if (!fs.existsSync(groupsFile)) fail(`${groupsFile} is missing`, `delete ${build} and run again`);
const exeOf = new Map(
  fs.readFileSync(groupsFile, 'utf8').trim().split('\n').map((l) => l.split(' ')),
);
let tests;
if (args.tests) tests = args.tests.split(',');
else if (args.groups) {
  const want = new Set(args.groups.split(',').map((g) => (g.startsWith('tests_') ? g : `tests_${g}`)));
  tests = [...exeOf].filter(([, e]) => want.has(e)).map(([t]) => t);
} else fail('no tests named', 'pass --groups=core,net or --tests=core_num_test');
for (const t of tests) if (!exeOf.has(t)) fail(`no test ${t} in this build`, `see ${groupsFile}`);
if (!tests.length) fail('the groups name no test', `see ${groupsFile}`);

const exes = [...new Set(tests.map((t) => exeOf.get(t)))];
console.error(`test-coverage: building ${exes.length} executables for ${tests.length} test files`);
run('ninja', ['-C', build, ...exes.map((e) => `tests/${e}`)], { stdio: ['ignore', 'ignore', 'inherit'] });

const profdata = tool('llvm-profdata');
const cov = tool('llvm-cov');
fs.mkdirSync(linesDir, { recursive: true });
const raw = path.join(build, 'profraw');
fs.mkdirSync(raw, { recursive: true });

// One test file through CTest (its working directory, environment and skip code), its profile
// turned into the tree's lines it reached: "file:line" per line, written to DIR/lines/<test>.
function measure(t) {
  return new Promise((resolve) => {
    const prof = path.join(raw, `${t}.profraw`);
    fs.rmSync(prof, { force: true });
    const ct = spawn('ctest', ['--test-dir', build, '-R', `^${t}$`, '--output-on-failure'], {
      env: { ...process.env, LLVM_PROFILE_FILE: prof },
      stdio: ['ignore', 'pipe', 'pipe'],
    });
    let log = '';
    ct.stdout.on('data', (d) => (log += d));
    ct.stderr.on('data', (d) => (log += d));
    ct.on('close', () => {
      const status = /Not Run|Skipped|\*\*\*Skipped|^SKIP /m.test(log)
        ? 'skipped'
        : /tests passed, 0 tests failed/.test(log)
          ? 'ok'
          : 'failed';
      let lines = [];
      if (status === 'ok' && fs.existsSync(prof)) {
        const pd = prof.replace(/\.profraw$/, '.profdata');
        run(profdata, ['merge', '-sparse', prof, '-o', pd]);
        const lcov = run(cov, [
          'export', '-format=lcov', '-skip-functions', `-instr-profile=${pd}`,
          path.join(build, 'tests', exeOf.get(t)),
          '-ignore-filename-regex=(^|/)(tests|_deps|\\.cache|build)/',
        ]).toString();
        let file = '';
        for (const l of lcov.split('\n')) {
          if (l.startsWith('SF:')) file = path.relative(root, l.slice(3));
          else if (l.startsWith('DA:')) {
            const [n, c] = l.slice(3).split(',');
            if (c !== '0') lines.push(`${file}:${n}`);
          }
        }
        fs.rmSync(pd, { force: true });
      }
      fs.rmSync(prof, { force: true });
      fs.writeFileSync(path.join(linesDir, t), `${status}\n${lines.join('\n')}\n`);
      resolve();
    });
  });
}
let next = 0;
let done = 0;
await Promise.all(
  Array.from({ length: Math.min(jobs, tests.length) }, async () => {
    while (next < tests.length) {
      const t = tests[next++];
      await measure(t);
      if (++done % 25 === 0) console.error(`test-coverage: ${done}/${tests.length} measured`);
    }
  }),
);

// Every file measured so far (this run and earlier ones kept in DIR/lines/), compared together.
const measured = fs.readdirSync(linesDir);
const reach = new Map();
const status = new Map();
const count = new Map();
for (const t of measured) {
  const [s, ...ls] = fs.readFileSync(path.join(linesDir, t), 'utf8').trim().split('\n');
  status.set(t, s);
  const set = new Set(ls.filter(Boolean));
  reach.set(t, set);
  for (const l of set) count.set(l, (count.get(l) ?? 0) + 1);
}
function guards(t) {
  const src = path.join(root, 'tests', `${t}.cpp`);
  const text = fs.existsSync(src) ? fs.readFileSync(src, 'utf8') : '';
  const g = [];
  if (/golden/i.test(text)) g.push('golden');
  if (/digest/i.test(text)) g.push('digest');
  if (/pixel[_ -]?match/i.test(text)) g.push('pixel');
  return g.join(',') || '-';
}
const rows = measured.map((t) => {
  const set = reach.get(t);
  let own = 0;
  for (const l of set) if (count.get(l) === 1) own++;
  const g = guards(t);
  const s = status.get(t);
  const verdict = s !== 'ok' ? s : own === 0 && g === '-' ? 'candidate' : 'keep';
  return [t, exeOf.get(t) ?? '?', set.size, own, g, verdict];
});
rows.sort((a, b) => a[3] - b[3] || a[2] - b[2] || a[0].localeCompare(b[0]));
fs.writeFileSync(
  out,
  ['test\texecutable\tlines\town_lines\tguards\tverdict', ...rows.map((r) => r.join('\t'))].join('\n') + '\n',
);
const by = (v) => rows.filter((r) => r[5] === v).length;
console.log(
  `test-coverage: ${rows.length} test files compared (${reach.size ? count.size : 0} lines reached): ` +
    `${by('candidate')} candidates, ${by('keep')} keep, ${by('skipped')} skipped, ${by('failed')} failed -> ${path.relative(root, out)}`,
);
