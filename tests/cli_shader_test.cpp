// engine/cli/ge/shader.hpp: `ge shader sizes` measures every set and entry and fails one past its
// budget, `cut` prints a set's text pruned to entries, and `check` (where the build has Tint)
// compiles every set and names the set an error is in.
//
// ge:summary Tests ge shader: sizes against budgets, a cut's text, the per-set Tint check
// ge:keywords test cli shader sizes cut check budget set tint
// ge:skill testing agent-interface gpu
#include "cli/ge/shader.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include "check.hpp"
#include "temp_dir.hpp"

namespace fs = std::filesystem;
using namespace ge::cli;

namespace {

constexpr const char* kShader =
    "#feature tint broken\n"
    "#set plain =\n"
    "#set tinted = tint\n"
    "#budget fs_main 400\n"
    "fn red() -> vec4f { return vec4f(1.0, 0.0, 0.0, 1.0); }\n"
    "#if broken\n"
    "fn nonsense( -> {}\n"
    "#endif\n"
    "#if tint\n"
    "fn shade() -> vec4f { return red(); }\n"
    "#else\n"
    "fn shade() -> vec4f { return vec4f(0.0); }\n"
    "#endif\n"
    "@fragment fn fs_main() -> @location(0) vec4f { return shade(); }\n"
    "@vertex fn vs_main() -> @builtin(position) vec4f { return vec4f(0.0); }\n";

fs::path fresh_repo(const char* name) {
  const fs::path repo = fs::temp_directory_path() / name;
  ge::test::clear_dir(repo);
  fs::create_directories(repo / "gen");
  return repo;
}

bool has(const std::string& text, std::string_view what) {
  return text.find(what) != std::string::npos;
}

}  // namespace

TEST(sizes_lists_every_set_and_entry_and_holds_the_budget) {
  const fs::path repo = fresh_repo("ge_cli_shader_sizes_test");
  std::ofstream(repo / "gen" / "demo.wgsl") << kShader;
  std::ofstream(repo / "gen" / "demo.wgsl.hpp") << "// generated\n";
  std::ofstream(repo / "gen" / "stray.wgsl") << "fn not_a_resolved_shader() {}\n";
  const Outcome o = run_shader_sizes(repo, {}, "gen", 0);
  CHECK(exit_of(o) == 0);
  CHECK(has(o.text, "demo [tinted] fs_main (fragment)"));
  CHECK(has(o.text, "demo [plain] vs_main (vertex)"));
  CHECK(!has(o.text, "stray"));
  CHECK(has(o.summary, "1 shaders, 4 entry points"));
  CHECK(has(o.result, "\"functions\":[\"fs_main\",\"red\",\"shade\"]"));
  // A budget the tinted set's fragment entry is past: one error, naming the set.
  std::string tight(kShader);
  tight.replace(tight.find("#budget fs_main 400"), 19, "#budget tinted:fs_main 50");
  std::ofstream(repo / "gen" / "demo.wgsl") << tight;
  const Outcome over = run_shader_sizes(repo, {"gen/demo.wgsl"}, "", 30);
  CHECK(exit_of(over) == 1);
  CHECK(over.findings.size() == 1 && has(over.findings[0].what, "of the set tinted reaches"));
  CHECK(exit_of(run_shader_sizes(repo, {}, "nowhere", 30)) == 1);
  ge::test::clear_dir(repo);
}

TEST(cut_prints_a_sets_text_pruned_to_entries) {
  const fs::path repo = fresh_repo("ge_cli_shader_cut_test");
  std::ofstream(repo / "demo.wgsl") << kShader;
  const Outcome tinted = run_shader_cut(repo, {"demo.wgsl", "tinted", "", "", ""});
  CHECK(exit_of(tinted) == 0);
  CHECK(has(tinted.text, "return red();") && !has(tinted.text, "#") &&
        !has(tinted.text, "nonsense"));
  const Outcome vertex = run_shader_cut(repo, {"demo.wgsl", "", "tint", "vs_main", "out.wgsl"});
  CHECK(exit_of(vertex) == 0 && vertex.written.size() == 1);
  std::ifstream in(repo / "out.wgsl");
  const std::string written((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  CHECK(has(written, "fn vs_main") && !has(written, "fs_main") && !has(written, "fn red"));
  CHECK(exit_of(run_shader_cut(repo, {"demo.wgsl", "missing", "", "", ""})) == 1);
  CHECK(exit_of(run_shader_cut(repo, {"demo.wgsl", "", "tnit", "", ""})) == 1);
  CHECK(exit_of(run_shader_cut(repo, {"demo.wgsl", "", "", "fs_missing", ""})) == 1);
  ge::test::clear_dir(repo);
}

#ifdef GE_TINT_PATH
TEST(check_compiles_every_set_and_names_the_set_that_fails) {
  const fs::path repo = fresh_repo("ge_cli_shader_check_test");
  std::ofstream(repo / "demo.wgsl") << kShader;
  const Outcome good = run_shader_check(repo, "demo.wgsl", GE_TINT_PATH, "");
  CHECK_MSG(exit_of(good) == 0, good.findings.empty() ? "exit" : good.findings[0].what);
  CHECK(has(good.summary, "8 compiles"));  // two sets, two entries, whole and pruned
  CHECK(fs::exists(repo / "demo.wgsl.check" / "demo.tinted.fs_main.wgsl"));
  // The same shader with a set that turns the broken block on: only that set fails.
  std::string bad(kShader);
  bad.replace(bad.find("#set tinted = tint"), 18, "#set tinted = tint broken");
  std::ofstream(repo / "demo.wgsl") << bad;
  const Outcome o = run_shader_check(repo, "demo.wgsl", GE_TINT_PATH, "out");
  CHECK(exit_of(o) == 1);
  CHECK(!o.findings.empty() && has(o.findings[0].what, "in the set 'tinted' does not compile"));
  for (const Finding& f : o.findings) CHECK(!has(f.what, "'plain'"));
  ge::test::clear_dir(repo);
}
#endif
