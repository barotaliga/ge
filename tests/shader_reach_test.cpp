// engine/shader/reach.hpp: the declarations of a shader's text, what each entry point reaches
// (functions, bindings, overrides, bytes), and the pruned text holding only that.
//
// ge:summary Tests shader reach: declarations split, the walk from an entry, bindings, pruned text
// ge:keywords test shader reach call-graph entry bindings overrides pruned declarations
// ge:skill testing gpu
#include "shader/reach.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge::shader;

namespace {

constexpr std::string_view kShader = R"(enable f16;
// A comment with fn fake() {} in it.
struct Frame { view: mat4x4f, fog: vec4f, }
alias Colour = vec3f;
const kGain: f32 = 1.5e-1;
override quality: u32 = 2u;
@group(0) @binding(0) var<uniform> frame: Frame;
@group(1) @binding(2) var lightmap: texture_2d<f32>;
@group(1) @binding(3) var palette: texture_2d<f32>;
var<private> scratch: f32;
fn tone(c: Colour) -> Colour { return c * kGain; }
fn lit(uv: vec2f) -> Colour {
  let size = textureDimensions(lightmap);
  return tone(vec3f(uv, f32(size.x)));
}
fn soft(uv: vec2f) -> Colour { /* nested /* comment */ fn */ return textureLoad(palette, vec2i(uv), 0).rgb; }
struct VsOut { @builtin(position) pos: vec4f, @location(0) uv: vec2f, };
@vertex fn vs_main(@location(0) p: vec3f) -> VsOut {
  var o: VsOut;
  o.pos = frame.view * vec4f(p, 1.0);
  o.uv = p.xy;
  return o;
}
@fragment fn fs_lit(i: VsOut) -> @location(0) vec4f {
  if (quality > 1u) { return vec4f(lit(i.uv), 1.0); }
  return vec4f(0.0);
}
@fragment
fn fs_soft(i: VsOut) -> @location(0) vec4f { return vec4f(soft(i.uv), frame.fog.a); }
@compute @workgroup_size(8, 8) fn cs_main() { scratch = 1.0; }
)";

bool in(const std::vector<std::string>& list, std::string_view what) {
  return std::find(list.begin(), list.end(), what) != list.end();
}

}  // namespace

TEST(the_text_splits_into_its_declarations) {
  const Module m = parse_module(kShader);
  CHECK(m.faults.empty());
  CHECK(m.declarations.size() == 17);
  CHECK(m.declarations[0].kind == DeclKind::directive);
  CHECK(m.declarations[1].name == "Frame" && m.declarations[1].kind == DeclKind::structure);
  CHECK(m.declarations[5].name == "frame" && m.declarations[5].group == 0);
  CHECK(m.declarations[6].name == "lightmap" && m.declarations[6].binding == 2);
  const std::vector<EntryPoint> entries = entry_points(m);
  CHECK(entries.size() == 4);
  CHECK(entries[0].name == "vs_main" && entries[0].stage == Stage::vertex);
  CHECK(entries[2].name == "fs_soft" && entries[2].stage == Stage::fragment);
  CHECK(entries[3].name == "cs_main" && entries[3].stage == Stage::compute);
}

TEST(an_entry_reaches_its_own_functions_bindings_and_overrides) {
  const Reach lit = reach(kShader, "fs_lit");
  CHECK(lit.found && lit.stage == Stage::fragment);
  CHECK(lit.functions.size() == 3 && lit.functions[0] == "fs_lit");
  CHECK(in(lit.functions, "lit") && in(lit.functions, "tone") && !in(lit.functions, "soft"));
  CHECK(lit.bindings.size() == 1 && lit.bindings[0].name == "lightmap");
  CHECK(lit.bindings[0].group == 1 && lit.bindings[0].binding == 2);
  CHECK(lit.overrides.size() == 1 && lit.overrides[0] == "quality");
  CHECK(in(lit.names, "kGain") && in(lit.names, "Colour") && in(lit.names, "VsOut"));
  const Reach soft = reach(kShader, "fs_soft");
  CHECK(in(soft.functions, "soft") && !in(soft.functions, "lit") && !in(soft.functions, "tone"));
  CHECK(soft.bindings.size() == 2);  // frame and palette: `.fog` is a field, not the struct
  CHECK(soft.overrides.empty());
  CHECK(soft.bytes < lit.bytes + 200 && soft.bytes > 0);
  CHECK(!reach(kShader, "fs_missing").found);
}

TEST(a_field_after_a_dot_is_not_a_use) {
  const std::string_view text =
      "fn fog() -> f32 { return 1.0; }\n"
      "struct F { fog: f32, }\n"
      "@fragment fn fs(f: F) -> @location(0) vec4f { return vec4f(f.fog); }\n";
  const Reach r = reach(text, "fs");
  CHECK(r.functions.size() == 1);
}

TEST(pruned_text_holds_only_what_the_entries_reach) {
  const std::vector<std::string_view> entries{"vs_main", "fs_lit"};
  const std::string text = pruned(kShader, std::span<const std::string_view>(entries));
  auto has = [&](std::string_view what) { return text.find(what) != std::string::npos; };
  CHECK(has("enable f16;") && has("override quality"));
  CHECK(has("fn lit(") && has("fn tone(") && has("var lightmap"));
  CHECK(!has("fn soft(") && !has("palette") && !has("cs_main") && !has("scratch"));
  CHECK(!has("fake"));
  // Pruning what is already pruned changes nothing, and everything left is still reached.
  CHECK(pruned(text, std::span<const std::string_view>(entries)) == text);
  const Reach vs = reach(text, "vs_main");
  const Reach fs = reach(text, "fs_lit");
  CHECK(vs.found && fs.found);
  // An override is kept though nothing reaches it: a pipeline may still set it by name.
  const std::vector<std::string_view> only_soft{"fs_soft"};
  CHECK(pruned(kShader, std::span<const std::string_view>(only_soft)).find("override quality") !=
        std::string::npos);
}

TEST(text_that_is_no_declaration_is_kept_and_reported) {
  const std::string_view text = "fn a() {}\nwhat is this;\nfn b() {}\n";
  const Module m = parse_module(text);
  CHECK(m.faults.size() == 1);
  const std::vector<std::string_view> entries{"a"};
  CHECK(pruned(text, std::span<const std::string_view>(entries)).find("what is this") !=
        std::string::npos);
}
