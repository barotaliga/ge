// engine/shader/features.hpp: a dropped block is gone from the text, a kept one is whole, values
// become constants, sets and budgets are read as declared, and every mistake is a fault with its
// line.
//
// ge:summary Tests shader features: blocks kept and dropped, values, sets, budgets, faults
// ge:keywords test shader feature cut declared set budget fault expression
// ge:skill testing gpu
#include "shader/features.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::shader;

namespace {

constexpr std::string_view kShader = R"(#feature fog lightmaps
#value taps = 4
#set lit = fog
#set full = fog lightmaps taps=8
#budget * 9000
#budget fs_main 5000
#budget full:fs_main 7000
struct Frame {
  view: mat4x4f,
#if fog
  fog_colour: vec4f,
#endif
}
#if lightmaps
@group(1) @binding(0) var lightmap: texture_2d<f32>;
#endif
fn shade() -> vec3f {
#if fog && !lightmaps
  return vec3f(1.0);
#elif taps >= 8
  return vec3f(2.0);
#else
  return vec3f(0.0);
#endif
}
)";

bool has(const std::string& text, std::string_view what) {
  return text.find(what) != std::string::npos;
}

Cut cut_with(std::initializer_list<std::string_view> features) {
  const std::vector<std::string_view> list(features);
  return cut(kShader, std::span<const std::string_view>(list));
}

}  // namespace

TEST(the_empty_set_drops_every_block_and_every_directive) {
  const Cut c = cut_with({});
  CHECK(c.faults.empty());
  CHECK(!has(c.text, "#"));
  CHECK(!has(c.text, "fog_colour"));
  CHECK(!has(c.text, "lightmap"));
  CHECK(has(c.text, "const taps = 4;"));
  CHECK(has(c.text, "vec3f(0.0)") && !has(c.text, "vec3f(1.0)") && !has(c.text, "vec3f(2.0)"));
}

TEST(a_feature_keeps_its_fields_bindings_and_branch) {
  const Cut fog = cut_with({"fog"});
  CHECK(fog.faults.empty());
  CHECK(has(fog.text, "fog_colour") && !has(fog.text, "lightmap"));
  CHECK(has(fog.text, "vec3f(1.0)") && !has(fog.text, "vec3f(0.0)"));
  const Cut full = cut_with({"lightmaps", "taps=8", "fog"});
  CHECK(full.faults.empty());
  CHECK(has(full.text, "var lightmap") && has(full.text, "const taps = 8;"));
  CHECK(has(full.text, "vec3f(2.0)") && !has(full.text, "vec3f(1.0)"));
}

TEST(blocks_nest_and_an_outer_drop_drops_the_inner) {
  const std::string_view text =
      "#feature a b\n#if a\nA\n#if b\nAB\n#else\nA_only\n#endif\n#endif\nend\n";
  const std::vector<std::string_view> none, a{"a"}, b{"b"}, both{"a", "b"};
  CHECK(cut(text, std::span<const std::string_view>(none)).text == "end\n");
  CHECK(cut(text, std::span<const std::string_view>(b)).text == "end\n");
  CHECK(cut(text, std::span<const std::string_view>(a)).text == "A\nA_only\nend\n");
  CHECK(cut(text, std::span<const std::string_view>(both)).text == "A\nAB\nend\n");
}

TEST(expressions_compare_and_group) {
  const std::string_view text =
      "#feature a b\n#value n = 2\n#if (a || b) && n != 3\nyes\n#endif\n#if n < 2 || "
      "!a\nno_a\n#endif\n";
  const std::vector<std::string_view> a{"a"}, a3{"a", "n=3"}, none;
  CHECK(has(cut(text, std::span<const std::string_view>(a)).text, "yes"));
  CHECK(!has(cut(text, std::span<const std::string_view>(a)).text, "no_a"));
  CHECK(!has(cut(text, std::span<const std::string_view>(a3)).text, "yes"));
  CHECK(has(cut(text, std::span<const std::string_view>(none)).text, "no_a"));
}

TEST(declared_lists_features_values_sets_and_budgets) {
  const Declared d = declared(kShader);
  CHECK(d.faults.empty());
  CHECK(d.features.size() == 2 && d.features[1] == "lightmaps");
  CHECK(d.values.size() == 1 && d.values[0].name == "taps" && d.values[0].fallback == "4");
  CHECK(d.sets.size() == 2 && d.sets[1].name == "full" && d.sets[1].features.size() == 3);
  CHECK(budget_of(d, "lit", "fs_main") == 5000);
  CHECK(budget_of(d, "full", "fs_main") == 7000);
  CHECK(budget_of(d, "full", "vs_main") == 9000);
  CHECK(sets_of(d).size() == 2);
  const Declared plain = declared("fn f() {}\n");
  CHECK(sets_of(plain).size() == 1 && sets_of(plain)[0].name.empty());
  CHECK(budget_of(plain, "", "f") == kDefaultBudgetBytes);
}

TEST(mistakes_are_faults_at_their_lines) {
  const std::vector<std::string_view> none, wrong{"fgo"}, valued{"fog=2"}, bare{"taps"};
  auto first = [](const Cut& c) { return c.faults.empty() ? Fault{} : c.faults[0]; };
  CHECK(
      first(cut("#feature fog\n#if fgo\n#endif\n", std::span<const std::string_view>(none))).line ==
      2);
  CHECK(first(cut("#feature fog\n#if fog\n", std::span<const std::string_view>(none))).line == 2);
  CHECK(first(cut("#endif\n", std::span<const std::string_view>(none))).line == 1);
  CHECK(first(cut("#pragma once\n", std::span<const std::string_view>(none))).line == 1);
  CHECK(first(cut("#feature fog\n#else\n", std::span<const std::string_view>(none))).line == 2);
  CHECK(cut("#feature fog\n", std::span<const std::string_view>(wrong)).faults.size() == 1);
  CHECK(cut("#feature fog\n", std::span<const std::string_view>(valued)).faults.size() == 1);
  CHECK(cut("#value taps = 4\n", std::span<const std::string_view>(bare)).faults.size() == 1);
  CHECK(cut("#value taps = four\n", std::span<const std::string_view>(none)).faults.size() == 1);
  CHECK(declared("#feature fog\n#set a = fgo\n").faults.size() == 1);
  CHECK(declared("#budget nowhere:fs 10\n").faults.size() == 1);
  CHECK(declared("#feature fog\n#set a = fog\n#set a =\n").faults.size() == 1);
}

TEST(directives_are_found_only_at_a_line_start) {
  CHECK(has_directives("fn f() {}\n  #if x\n"));
  CHECK(has_directives("#feature a\n"));
  CHECK(!has_directives("fn f() {} // #if\n"));
  CHECK(!has_directives("fn f() {}\n"));
}

TEST(a_set_key_is_sorted) {
  const std::vector<std::string_view> f{"taps=8", "fog"};
  CHECK(set_key(std::span<const std::string_view>(f)) == "fog+taps=8");
  CHECK(set_key({}).empty());
}
