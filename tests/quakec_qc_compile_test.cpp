// Tests: the QC compiler. Programs compiled from source load through the checker and compute on
// the VM what their source says (arithmetic, recursion, loops with break and continue, vectors and
// their members, strings, entities and their fields, compound assignment, calls inside calls);
// every construct's bytecode is held by tests/golden/progs_qc_compile.txt (the disassembly of one
// program that uses them all); a build is the same bytes twice; a mistake stops the build with its
// file, its line and what to do.
//
// A deliberate change to the code the compiler emits moves the golden: rewrite it with
// `GE_GOLDEN_WRITE=1 build/<preset>/tests/quakec_qc_compile_test` and say why in the PR (skill:
// progs).
//
// ge:summary Tests: QC source compiled, run on the VM, its bytecode held golden, errors with lines
// ge:keywords test qc compiler compile golden disassembly recursion loops vectors fields
// ge:keywords diagnostics determinism compile_qc directives include ifdef string-escapes var
// ge:skill quakec testing
// ge:test tests/quakec_qc_compile_test.cpp
#include <cstdlib>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include "check.hpp"
#include "quakec/disasm.hpp"
#include "quakec/qc_compile.hpp"
#include "quakec/qc_lexer.hpp"
#include "quakec/sample.hpp"
#include "quakec/vm.hpp"

using namespace ge::quakec;

namespace {

// One byte of a string by its value, 0 to 255 (a constant cast to char past 127 is a warning
// under MSVC).
char byte(unsigned v) { return static_cast<char>(static_cast<unsigned char>(v)); }

constexpr const char* kGolden = "tests/golden/progs_qc_compile.txt";

// The sample program's builtins, as a QC source declares them.
constexpr const char* kBuiltins = R"(
string(float f) ftos = #1;
float(vector v) vlen = #2;
entity() spawn = #4;
void(string s, ...) print = #5;
)";

QcResult build(const std::string& text) {
  const QcSource src[] = {{"builtins.qc", kBuiltins}, {"test.qc", text}};
  return compile_qc(src);
}

std::string diagnostics(const QcResult& r) {
  std::string out;
  for (const QcDiagnostic& d : r.diagnostics) out += diagnostic_text(d) + "\n";
  return out;
}

// Compiles `text`, loads it through the checker, runs `fn` with float arguments and returns the
// float in the return slot (the printed text in `printed`).
float run(const std::string& text, const char* fn, std::initializer_list<float> args = {},
          std::string* printed = nullptr) {
  const QcResult r = build(text);
  CHECK_MSG(r.ok, diagnostics(r));
  if (!r.ok) return -1;
  const std::vector<uint8_t> bytes = write_progs(r.progs);
  Progs p;
  std::string error;
  LoadOptions o;
  o.any_crc = true;
  o.check_layout = false;
  CHECK_MSG(load_progs(bytes.data(), bytes.size(), p, error, o), error);
  Vm vm;
  create_vm(vm, p);
  SampleOutput out;
  vm.user = &out;
  install_sample_builtins(vm);
  int i = 0;
  for (float a : args) set_global_float(vm, parm(i++), a);
  CHECK_MSG(call_function(vm, find_function(p, fn)), fault_text(vm));
  if (printed) *printed = out.text;
  return global_float(vm, kGlobalReturn);
}

// One program that uses every construct, for the golden disassembly.
constexpr const char* kConstructs = R"(
float LIMIT = 3;
vector UP = '0 0 1';
string HELLO = "hello";
.float health;
.vector org;
float counter;

float(float a, float b) add = { return a + b; };
float sub(float a, float b) { return a - b; }
float(float n) fact = { if (n <= 1) return 1; return n * fact(n - 1); };

float(float n) loops = {
  local float i, sum;
  sum = 0;
  for (i = 0; i < n; i += 1) {
    if (i == 2) continue;
    if (i > 6) break;
    sum = sum + i;
  }
  while (sum > 10) sum -= 10;
  do { sum = sum * 2; } while (sum < 5);
  return sum;
};

float(vector v) vectors = {
  local vector w = v * 2 + UP;
  w.y = w_x - v.z;
  w = w / 4;
  return w * v + vlen(-w);
};

float(float x) logic = {
  if (!x || (x & 2) && x != LIMIT) return 1;
  else if (x >= 4 | 1) return 2;
  return -x;
};

void(entity e) fields = {
  e.health = e.health + 1;
  e.org = e.org + UP;
  e.org_x *= 2;
  e.org.y = add(e.org.x, sub(3, e.health));
  counter += 1;
};

void() strings = {
  if (HELLO == "hello") print(HELLO, " ", ftos(fact(LIMIT)), "\n");
};
)";

}  // namespace

TEST(arithmetic_and_recursion_compute) {
  const char* src = R"(
    float(float a, float b) add = { return a + b * 2; };
    float(float n) fact = { if (n <= 1) return 1; return n * fact(n - 1); };
    float(float n) fib = { if (n < 2) return n; return fib(n - 1) + fib(n - 2); };
    float(float x) nested = { return add(add(x, 1), add(2, x)); };
  )";
  CHECK(run(src, "add", {1, 3}) == 7);
  CHECK(run(src, "fact", {5}) == 120);
  CHECK(run(src, "fib", {10}) == 55);
  CHECK(run(src, "nested", {1}) == 11);  // add(add(1, 1), add(2, 1)) = add(3, 4) = 3 + 8
}

TEST(loops_break_and_continue) {
  const char* src = R"(
    float(float n) sum_to = { local float i, s; for (i = 1; i <= n; i += 1) s += i; return s; };
    float() skip = {
      float i = 0, s = 0;
      while (1) { i += 1; if (i > 10) break; if (i & 1) continue; s += i; }
      return s;
    };
    float(float n) halve = { local float k; do { n = n / 2; k += 1; } while (n >= 1); return k; };
  )";
  CHECK(run(src, "sum_to", {100}) == 5050);
  CHECK(run(src, "skip") == 30);  // 2 + 4 + 6 + 8 + 10
  CHECK(run(src, "halve", {8}) == 4);
  CHECK(run(src, "halve", {0.5f}) == 1);
}

TEST(vectors_members_and_products) {
  const char* src = R"(
    vector ONE = '1 2 3';
    float() dot = { return '1 1 1' * ONE; };
    float() members = { local vector v = ONE * 2; v.y = 10; v_z += 1; return v.x + v.y + v.z; };
    float() divided = { local vector v = '4 8 12' / 4; return v_x * 100 + v_y * 10 + v_z; };
    float() negated = { local vector v = -ONE; return v.x + v.y + v.z; };
    float() length = { return vlen('3 4 0'); };
    float() test = { if ('0 0 0') return 1; if (ONE) return 2; return 3; };
  )";
  CHECK(run(src, "dot") == 6);
  CHECK(run(src, "members") == 19);  // 2 + 10 + 7
  CHECK(run(src, "divided") == 123);
  CHECK(run(src, "negated") == -6);
  CHECK(run(src, "length") == 5);
  CHECK(run(src, "test") == 2);
}

TEST(entities_and_fields) {
  const char* src = R"(
    .float health;
    .vector org;
    .entity friend;
    .float(float x) twice;
    float(float x) double_it = { return x * 2; };
    float() go = {
      local entity a = spawn(), b = spawn();
      a.health = 5;
      a.health += 2;
      a.org = '1 2 3';
      a.org_y = 20;
      a.org.z += a.health;
      a.friend = b;
      a.friend.health = 100;
      a.twice = double_it;
      return a.health + a.org.x + a.org_y + a.org_z + b.health + a.twice(4) + (a.friend == b);
    };
  )";
  // 7 + 1 + 20 + 10 + 100 + 8 + 1
  CHECK(run(src, "go") == 147);
}

TEST(strings_compare_and_print) {
  const char* src = R"(
    string NAME = "edge";
    float(string s) same = { return s == NAME; };
    float() go = {
      print("frags: ", ftos(12), "\n");
      if (same("edge") && !same("other")) return 1;
      return 0;
    };
  )";
  std::string printed;
  CHECK(run(src, "go", {}, &printed) == 1);
  CHECK_MSG(printed == "frags: 12\n", printed);
}

TEST(the_constructs_compile_to_the_golden_bytecode) {
  const QcResult r = build(kConstructs);
  CHECK_MSG(r.ok, diagnostics(r));
  if (!r.ok) return;
  std::string got;
  for (size_t f = 1; f < r.progs.functions.size(); ++f) {
    got += function_text(r.progs, static_cast<int>(f));
  }
  if (std::getenv("GE_GOLDEN_WRITE") != nullptr) {
    std::ofstream(ge::test::root_path(kGolden))
        << "# The disassembly of tests/quakec_qc_compile_test.cpp's kConstructs; written by that "
           "test with GE_GOLDEN_WRITE=1\n"
        << got;
    return;
  }
  std::ifstream in(ge::test::root_path(kGolden));
  std::string want, line;
  while (std::getline(in, line)) {
    if (!line.empty() && line[0] == '#') continue;
    want += line + "\n";
  }
  CHECK_MSG(got == want, "the compiler's code moved:\n" + got + "\nIf it is meant, rewrite " +
                             kGolden + " with GE_GOLDEN_WRITE=1 and say why (skill: quakec)");
}

TEST(a_build_is_the_same_bytes_twice) {
  const QcResult a = build(kConstructs), b = build(kConstructs);
  CHECK(a.ok && b.ok);
  CHECK(write_progs(a.progs) == write_progs(b.progs));
  CHECK(a.progs.lines.size() == a.progs.statements.size());
}

TEST(mistakes_name_their_line) {
  const struct {
    const char* src;
    int line;
    const char* says;
  } cases[] = {
      {"float x;\nfloat() f = { return y; };", 2, "unknown name 'y'"},
      {"float x\nfloat y;", 2, "expected ';'"},
      {"\n\nfloat() f = { local string s = 1; return 0; };", 3, "wants string"},
      {"float() f;", 1, "never defined"},
      {"vector v;\nfloat() f = { return v; };", 2, "wants float"},
      {"float K = 1;\nvoid() f = { K = 2; };", 2, "cannot be assigned"},
      {"void() f = {\n  break;\n};", 2, "outside a loop"},
      {"float() f = { return 1 + \"a\"; };", 1, "does not take float and string"},
      {"void() f = { /* open", 1, "never closed"},
  };
  for (const auto& c : cases) {
    const QcResult r = build(c.src);
    CHECK_MSG(!r.ok, std::string("compiled: ") + c.src);
    if (r.ok || r.diagnostics.empty()) continue;
    const QcDiagnostic& d = r.diagnostics.back();
    CHECK_MSG(
        d.file == "test.qc" && d.line == c.line && d.message.find(c.says) != std::string::npos,
        diagnostic_text(d) + " (want line " + std::to_string(c.line) + ": " + c.says + ")");
  }
}

TEST(too_few_arguments_warn_and_build_too_many_refuse) {
  const QcResult r = build(
      "float(float a, float b) two = { return a + b; };\n"
      "float() f = { return two(3); };");
  CHECK_MSG(r.ok, diagnostics(r));
  CHECK(r.diagnostics.size() == 1u);
  if (r.diagnostics.size() == 1u) {
    CHECK(!r.diagnostics[0].error && r.diagnostics[0].line == 2);
    CHECK_MSG(r.diagnostics[0].message.find("got 1") != std::string::npos,
              diagnostic_text(r.diagnostics[0]));
  }
  const QcResult many = build(
      "float(float a) one = { return a; };\n"
      "float() f = { return one(1, 2); };");
  CHECK(!many.ok);
}

// The directives: names defined by the build, by one source for the next, kept and dropped lines
// nested, a branch of an if chain chosen inside a body, comments after a directive, and a
// directive-shaped line inside a block comment that is only a comment.
TEST(the_directives_keep_and_drop_lines) {
  const QcSource src[] = {
      {"builtins.qc", kBuiltins},
      {"defs.qc", "#define TEAMS // two sides\n#ifndef SOLO\n#define DUEL\n#endif\n"},
      {"test.qc", R"(
  #ifdef TEAMS
float sides = 2;
  #else
float sides = 1;
  #endif // TEAMS
/*
#endif
*/
float() go = {
  local float n = sides * 100;
#ifdef BUILD_FLAG
  n = n + 10;
#endif
  if (n < 0)
    return -1;
#ifdef DUEL
  else if (n > 0)
    return n + 1;
#else
  else if (n > 0)
    return n + 2;
#endif
  return 0;
};
)"}};
  QcOptions o;
  o.defines = {"BUILD_FLAG"};
  const QcResult r = compile_qc(src, o);
  CHECK_MSG(r.ok, diagnostics(r));
  if (!r.ok) return;
  const std::vector<uint8_t> bytes = write_progs(r.progs);
  Progs p;
  std::string error;
  LoadOptions lo;
  lo.any_crc = true;
  lo.check_layout = false;
  CHECK_MSG(load_progs(bytes.data(), bytes.size(), p, error, lo), error);
  Vm vm;
  create_vm(vm, p);
  CHECK_MSG(call_function(vm, find_function(p, "go")), fault_text(vm));
  CHECK(global_float(vm, kGlobalReturn) == 211);
}

// `#include` reads the file named from the including file's folder, in place, once per
// directive; a guard keeps a header's declarations from repeating; an error inside an included
// file names that file.
TEST(an_include_is_read_from_the_including_files_folder) {
  const std::map<std::string, std::string> disk = {
      {"common.qh", "#ifndef COMMON\n#define COMMON\nfloat BASE = 40;\n#endif\n"},
      {"maps/dm2.qc", "#include \"../common.qh\"\nfloat() dm2 = { return BASE + 2; };\n"},
      {"maps/bad.qc", "\n\nfloat() bad = { return \"x\\q\"; };\n"},
  };
  QcOptions o;
  std::vector<std::string> asked;
  o.read = [&](const std::string& name, std::string& text) {
    asked.push_back(name);
    const auto it = disk.find(name);
    if (it == disk.end()) return false;
    text = it->second;
    return true;
  };
  const QcSource ok[] = {{"main.qc",
                          "#include \"common.qh\"\n#include \"maps/dm2.qc\"\n"
                          "float() go = { return dm2() + BASE; };\n"}};
  const QcResult r = compile_qc(ok, o);
  CHECK_MSG(r.ok, diagnostics(r));
  CHECK((asked == std::vector<std::string>{"common.qh", "maps/dm2.qc", "common.qh"}));
  CHECK(include_path("a/b/c.qc", "../../d.qh") == "d.qh");
  CHECK(include_path("c.qc", "./x/./y.qh") == "x/y.qh");
  const QcSource bad[] = {{"main.qc", "#include \"maps/bad.qc\"\n"}};
  const QcResult b = compile_qc(bad, o);
  CHECK(!b.ok);
  if (!b.diagnostics.empty()) {
    const QcDiagnostic& d = b.diagnostics.back();
    CHECK_MSG(d.file == "maps/bad.qc" && d.line == 3 &&
                  d.message.find("unknown escape") != std::string::npos,
              diagnostic_text(d));
  }
  const QcSource missing[] = {{"main.qc", "#include \"nowhere.qc\"\n"}};
  const QcResult m = compile_qc(missing, o);
  CHECK(!m.ok && !m.diagnostics.empty() &&
        m.diagnostics.back().message.find("cannot read \"nowhere.qc\"") != std::string::npos);
}

// Every escape a string may hold, byte by byte: the high-bit toggle, the gold digits, the
// console's glyphs, a code by number in decimal and hexadecimal, two hexadecimal digits.
TEST(string_escapes_are_the_bytes_they_name) {
  const QcResult r = build(
      "string S = \"\\n\\t\\r\\a\\v\\f\\\"\\'\\\\|\\sAb \\sc|\\0\\9|\\[\\]\\.\\<\\-\\>\\(\\=\\)|"
      "\\{135}\\{x87}\\x41\\x4g\";");
  CHECK_MSG(r.ok, diagnostics(r));
  if (!r.ok) return;
  const Def* d = find_global(r.progs, "S");
  CHECK(d != nullptr);
  if (d == nullptr) return;
  const std::string s = progs_string(r.progs, static_cast<int32_t>(r.progs.globals[d->offset]));
  const std::string want = std::string("\n\t\r\a\v\f\"'\\|") + byte(193) + byte(226) + byte(160) +
                           "c|" + byte(18) + byte(27) + "|" + byte(16) + byte(17) + byte(28) +
                           byte(29) + byte(30) + byte(31) + byte(128) + byte(129) + byte(130) +
                           "|" + byte(135) + byte(135) + "A" + byte(4) + "g";
  CHECK_MSG(s == want, "got " + std::to_string(s.size()) + " bytes");
  for (const char* bad :
       {"string S = \"\\e\";", "string S = \"\\{0x87}\";", "string S = \"\\{300}\";"}) {
    const QcResult e = build(bad);
    CHECK_MSG(!e.ok, bad);
  }
}

// `var`: a global of a function's type that starts empty, is assigned at run time and is called
// through; a `var` float with a first value stays assignable.
TEST(a_var_function_global_is_assigned_and_called) {
  const char* src = R"(
    var float(float x) pick;
    var float bonus = 5;
    float(float x) twice = { return x * 2; };
    float(float x) thrice = { return x * 3; };
    float(float which) go = {
      if (pick) return -1;
      if (which) pick = thrice; else pick = twice;
      bonus = bonus + 1;
      return pick(10) + bonus;
    };
  )";
  CHECK(run(src, "go", {0}) == 26);
  CHECK(run(src, "go", {1}) == 36);
}

TEST(the_extended_dialects_constants_markers_and_void_returns) {
  const char* src = R"(
    .void fields_begin;
    .float speed;
    .void fields_end;
    float IT_A = 4, IT_B = 16, IT_C = 64;
    float IT_AB = IT_A | IT_B;
    float IT_ALL = (IT_AB | IT_C) - -1 * 2;
    float noted;
    void() note = { noted = noted + 1; };
    void() twice = { note(); return note(); };
    float(float which) go = {
      twice();
      if (which) return IT_ALL + noted;
      return IT_AB;
    };
  )";
  CHECK(run(src, "go", {0}) == 20);
  CHECK(run(src, "go", {1}) == 88);
  CHECK(!build("float x; float y = x | 1;").ok);  // a variable is no constant
}

TEST(directive_mistakes_say_what_to_write) {
  const struct {
    const char* src;
    int line;
    const char* says;
  } cases[] = {
      {"#ifdef A\nfloat x;\n", 1, "never closed"},
      {"float x;\n#endif\n", 2, "#endif without"},
      {"#if A > 1\n#endif\n", 1, "#ifdef NAME"},
      {"#ifdef A\n#else\n#else\n#endif\n", 3, "second #else"},
      {"#warp 9\n", 1, "unknown directive #warp"},
      {"#ifndef A\n#error the mod needs A\n#endif\n", 2, "#error the mod needs A"},
      {"#include defs.qc\n", 1, "in quotes"},
  };
  for (const auto& c : cases) {
    const QcResult r = build(c.src);
    CHECK_MSG(!r.ok, std::string("compiled: ") + c.src);
    if (r.ok || r.diagnostics.empty()) continue;
    const QcDiagnostic& d = r.diagnostics.back();
    CHECK_MSG(
        d.file == "test.qc" && d.line == c.line && d.message.find(c.says) != std::string::npos,
        diagnostic_text(d) + " (want line " + std::to_string(c.line) + ": " + c.says + ")");
  }
}
