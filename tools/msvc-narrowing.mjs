#!/usr/bin/env node
// THE NUMBER CONVERSIONS ONLY WINDOWS REFUSES (`make clang-syntax`, precheck's `narrowing` gate,
// CI's `clang-syntax` job). `return on ? 5 : 10;` in a function that returns a float is a warning
// in MSVC (C4244), and the tree's warnings are errors; GCC and Clang see that every value fits a
// float and say nothing, under -Wconversion and -Weverything alike. So it broke main's Windows
// build after the merge. This asks Clang's syntax tree instead (clang-query): an integer of 32
// bits or more, worked out while the program runs, that becomes a float with no cast where it is
// returned, assigned, passed or used to initialise something. Left alone, since MSVC accepts them
// too: a constant, a byte or a short on its own, an operand of arithmetic with a float (and
// `x += on ? 5 : 10`), one side of a `? :` whose other side is a float.
//
// It finds three more that broke main the same way:
// - an element of an array of integers, passed or kept as a float or a smaller integer:
//   `f(kTable[1])` for a `void f(int16_t)`. GCC and Clang read the value out of a constexpr table and
//   see that it fits; MSVC reads the type. (An integer in a smaller one is GCC's own -Wconversion
//   otherwise, and MSVC takes `on ? 1 : 0` in a byte.)
// - an integer given to a std::pair or std::tuple that keeps a float: `open.push({0, start})`.
// - std::transform whose function answers with an int, written to bytes, shorts or floats.
// In the last two the conversion is made inside the standard library's own header, where GCC and
// Clang say nothing.
//
// And one that MSVC compiles without a word and then runs wrong (twice, an illegal memory access that
// only Windows had): `const auto [first, count] = runs[i]`, an element of an array copied and bound by
// two names, both 32 bits, the first an integer. At release its optimiser loads the copy as one
// 64-bit word and uses the whole of it as the index. Left alone: a reference (`const auto&
// [first, count] = runs[i]`), a pair a function returns, a loop over the pairs, three numbers or
// more, and pairs of other sizes; none of those has been seen to go wrong.
//
//   node tools/msvc-narrowing.mjs build/clang              every .cpp of the tree in the build
//   node tools/msvc-narrowing.mjs build/clang --base=REF   what a change since REF reaches (the
//                                                        files clang-syntax.mjs picks)
//   node tools/msvc-narrowing.mjs build/clang FILE...      these files
//   --headers-from=DIR  read the generated headers from a built directory (as clang-syntax.mjs)
//   --jobs=N            how many at a time (default: the cores; JOBS in the environment too)
//   CLANG_QUERY=...     the program (default clang-query, else clang-query-18)
//
// BUILD_DIR is build/clang, configured (tools/clang-syntax.mjs --configure). About two seconds a
// file. A file that misses a generated header is left to the check after a whole build. With no
// clang-query on the PATH it says so and passes, except in CI, which always has it.
//
// ge:summary Finds the code MSVC refuses (C4244) or compiles wrong and GCC and Clang accept
// ge:keywords ci precheck msvc windows narrowing conversion c4244 int-to-float int-to-short
// ge:keywords clang-query warnings implicit-conversion changed-files structured-binding
// ge:keywords array-pair optimiser miscompile
// ge:skill build
import { execFileSync, spawn } from "node:child_process";
import { existsSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { cpus, tmpdir } from "node:os";
import { dirname, join, relative, resolve } from "node:path";

const ROOT = resolve(new URL("..", import.meta.url).pathname);
const args = process.argv.slice(2);
const flag = (name) => args.find((a) => a.startsWith(`--${name}=`))?.slice(name.length + 3);
const [build, ...named] = args.filter((a) => !a.startsWith("--"));
if (!build) {
  console.error("msvc-narrowing: usage: node tools/msvc-narrowing.mjs BUILD_DIR [FILE...] [--base=REF] [--headers-from=DIR] [--jobs=N]");
  process.exit(2);
}
const base = flag("base") ?? "";
const jobs = Number(flag("jobs") ?? process.env.JOBS ?? cpus().length) || 1;
const buildAbs = resolve(build);
const headersFrom = flag("headers-from") ? resolve(flag("headers-from")) : "";
if (!existsSync(join(buildAbs, "compile_commands.json"))) {
  console.error(`msvc-narrowing: ${build} is not configured; next: run \`make clang-syntax\`, which configures it.`);
  process.exit(2);
}

const works = (program) => {
  try {
    execFileSync(program, ["--version"], { stdio: "ignore" });
    return true;
  } catch {
    return false;
  }
};
const query = (process.env.CLANG_QUERY ? [process.env.CLANG_QUERY] : ["clang-query", "clang-query-18"]).find(works);
if (!query) {
  console.log("msvc-narrowing: no clang-query on the PATH, so nothing was checked here (CI checks it); next: run `make setup` to install it.");
  process.exit(process.env.CI ? 2 : 0);
}

let files = named.map((f) => relative(ROOT, resolve(f)));
if (!files.length) {
  const list = execFileSync(process.execPath, [join(ROOT, "tools/clang-syntax.mjs"), build, "--list", ...(base ? [`--base=${base}`] : [])], {
    encoding: "utf8",
    maxBuffer: 1 << 28,
  });
  files = list.split("\n").filter((l) => l.endsWith(".cpp") && !l.includes(" "));
}
if (!files.length) {
  console.log("msvc-narrowing: nothing to check.");
  process.exit(0);
}

const types = (...names) => `hasType(hasCanonicalType(anyOf(${names.flatMap((n) => [n, `const ${n}`]).map((n) => `asString("${n}")`).join(",")})))`;
const smalls = ["char", "signed char", "unsigned char", "short", "unsigned short"];
const literal = ROOT.replace(/[.*+?^${}()|[\]\\]/g, "\\\\$&");
// One command a line, as clang-query reads a file.
const QUERY = [
  "set bind-root false",
  "set output diag",
  // The integers that may not fit a float's 24 bits, by their type alone, which is all MSVC reads.
  `let wide ${types("int", "unsigned int", "long", "unsigned long", "long long", "unsigned long long")}`,
  // A byte or a short read as an int: its own type fits.
  `let small implicitCastExpr(hasCastKind("CK_IntegralCast"),hasSourceExpression(${types("bool", "char", "signed char", "unsigned char", "short", "unsigned short")}))`,
  // Something read while the program runs; without one the whole expression is a constant.
  "let varies anyOf(declRefExpr(to(varDecl(unless(isConstexpr()),unless(allOf(hasType(isConstQualified()),hasInitializer(ignoringParenImpCasts(anyOf(integerLiteral(),constantExpr())))))))),callExpr(),memberExpr(),cxxThisExpr())",
  // MSVC takes an operand of arithmetic, a comparison or `x += ...` as it is, and one side of a
  // `? :` whose other side is a float.
  'let operand anyOf(hasParent(binaryOperator(unless(hasAnyOperatorName("=",",")))),hasParent(conditionalOperator()))',
  `let ours isExpansionInFileMatching("^${literal}/(engine|games|genres|kits|tests|bot)/")`,
  `match implicitCastExpr(ours,hasCastKind("CK_IntegralToFloating"),${types("float")},hasSourceExpression(expr(wide,unless(small),anyOf(varies,hasDescendant(expr(varies)))).bind("x")),unless(hasParent(explicitCastExpr())),unless(operand))`,
  // An array's element: to a smaller integer, and to a float where the array is a constant.
  `let tofloat allOf(hasCastKind("CK_IntegralToFloating"),${types("float")})`,
  `let tosmall allOf(hasCastKind("CK_IntegralCast"),${types(...smalls)})`,
  "let element expr(wide,ignoringParenImpCasts(arraySubscriptExpr()))",
  'match implicitCastExpr(ours,anyOf(tosmall,tofloat),hasSourceExpression(expr(element).bind("x")),unless(hasParent(explicitCastExpr())),unless(operand))',
  // Inside the standard library's headers, told at the line that asks for it.
  'match cxxConstructExpr(ours,hasDeclaration(cxxConstructorDecl(ofClass(hasAnyName("::std::pair","::std::tuple")),hasAnyConstructorInitializer(withInitializer(implicitCastExpr(tofloat,hasSourceExpression(wide))))))).bind("x")',
  'match callExpr(ours,callee(functionDecl(hasName("::std::transform"),hasDescendant(implicitCastExpr(anyOf(tosmall,tofloat),hasSourceExpression(wide)))))).bind("x")',
  // A copied pair of 32-bit numbers, the first an integer: MSVC's optimiser, not its type check.
  `let whole ${types("int", "unsigned int")}`,
  `let word ${types("int", "unsigned int", "float")}`,
  'let picked ignoringParenImpCasts(anyOf(arraySubscriptExpr(),cxxOperatorCallExpr(hasOverloadedOperatorName("[]"))))',
  'match decompositionDecl(ours,unless(hasType(referenceType())),hasBinding(0,bindingDecl(whole)),hasBinding(1,bindingDecl(word)),unless(hasBinding(2,anything())),hasInitializer(ignoringImplicit(cxxConstructExpr(argumentCountIs(1),hasArgument(0,picked))))).bind("pair")',
].join("\n");
const asked = QUERY.split("\n").filter((l) => l.startsWith("match ")).length;
const scratch = mkdtempSync(join(tmpdir(), "narrowing-"));
const queryFile = join(scratch, "query");
writeFileSync(queryFile, `${QUERY}\n`);

// What clang-syntax.mjs also gives Clang: the GCC build's standard library, and the generated
// headers of a built directory after this one's own.
const extra = ["-Wno-everything"];
if (process.platform === "linux" && works("g++")) {
  extra.push(`--gcc-install-dir=${dirname(execFileSync("g++", ["-print-libgcc-file-name"], { encoding: "utf8" }).trim())}`);
}
if (headersFrom) {
  const dirs = new Set(readFileSync(join(buildAbs, "compile_commands.json"), "utf8").match(new RegExp(`-I${buildAbs.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")}/[^ "\\\\]+`, "g")) ?? []);
  for (const d of dirs) {
    const other = headersFrom + d.slice(2 + buildAbs.length);
    if (existsSync(other)) extra.push(`-I${other}`);
  }
}

console.log(`msvc-narrowing: ${query} over ${files.length} files, ${jobs} at a time.`);
const hits = new Set();
const pairs = new Set();
const unmade = [];
const broken = [];
let next = 0;
function one() {
  if (next >= files.length) return Promise.resolve();
  const file = files[next++];
  return new Promise((done) => {
    const p = spawn(query, ["-p", buildAbs, "-f", queryFile, ...extra.map((e) => `--extra-arg=${e}`), join(ROOT, file)], { cwd: ROOT, stdio: ["ignore", "pipe", "pipe"] });
    let text = "";
    p.stdout.on("data", (d) => (text += d));
    p.stderr.on("data", (d) => (text += d));
    p.on("error", (err) => (text += String(err)));
    p.on("close", () => {
      for (const m of text.matchAll(/^(\S+?:\d+:\d+): note: "x" binds here/gm)) hits.add(relative(ROOT, m[1]));
      for (const m of text.matchAll(/^(\S+?:\d+:\d+): note: "pair" binds here/gm)) pairs.add(relative(ROOT, m[1]));
      // "N matches." ends every answer; fewer than the questions and one of them did not run.
      if (/fatal error: '[^']+' file not found/.test(text)) unmade.push(file);
      else if ((text.match(/^\d+ match(es)?\.$/gm) ?? []).length !== asked) broken.push(`${file}: ${text.trim().split("\n").find((l) => !/^\d+ match|^$/.test(l)) ?? "no answer"}`);
      done();
    });
  }).then(one);
}
await Promise.all(Array.from({ length: Math.min(jobs, files.length) }, one));
rmSync(scratch, { recursive: true });

if (broken.length) {
  console.error(`msvc-narrowing: ${query} gave no answer for ${broken.length} files, the first: ${broken[0]}\nnext: run it on that file by hand; a new Clang may have renamed a matcher in this script.`);
  process.exit(2);
}
if (unmade.length) {
  console.log(`msvc-narrowing: ${unmade.length} files include a header this directory has not generated; the check after a whole build (precheck, the merge queue) covers them.`);
}
if (hits.size) {
  for (const h of [...hits].sort()) console.error(`${h}: error: an integer becomes a float or a smaller integer with no cast; MSVC refuses it (C4244).`);
  console.error(
    `msvc-narrowing: ${hits.size} conversions Windows refuses (above), which GCC and Clang accept.\n` +
      "next: write each as a float (`on ? 5.0f : 10.0f`, `{0.0f, start}`), or static_cast to the type it becomes (in std::transform, inside its function).",
  );
}
if (pairs.size) {
  for (const h of [...pairs].sort()) console.error(`${h}: error: an array's pair of 32-bit numbers copied into two names; MSVC's optimiser reads both as one index.`);
  console.error(
    `msvc-narrowing: ${pairs.size} pairs Windows may read wrong at release (above): it compiles them, then crashes.\n` +
      "next: read the two apart (`const uint32_t first = runs[i][0], count = runs[i][1];`).",
  );
}
if (hits.size || pairs.size) process.exit(1);
console.log(`msvc-narrowing: ${files.length - unmade.length} files clean.`);
