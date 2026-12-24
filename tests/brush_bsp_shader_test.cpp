// THE BRUSH WORLD'S SHADER, CUT BY LOOK (kits/brush/app/bsp.wgsl, bsp_draw.hpp's
// `world_entries`): every pipeline of the world is compiled from an entry point that reaches only
// its own look's code, so the source a GPU's compiler is handed for one look holds nothing of
// another, and a look added to the shader grows no other look's pipeline. The shader compiler
// emits what an entry reaches and no more, so the walk here (engine/shader's `reach` over the
// embedded text, from each entry) is what each pipeline is made of. Held: every entry exists and
// its two stages pass the same values; no look reaches another's functions; the lit frame reaches
// no lightmap or rebake code and the lightmapped one no real-time lights; the rays' walks are in
// the text of the traced set alone; no pipeline is cut by a constant (a constant leaves the folded
// code in the source); each entry has its own `#budget` line in the shader and stays
// inside it; and the module a load makes for a look (the text pruned to the set's entries) holds
// no other look's code, a load asking for the set of the look in force alone.
//
// ge:summary Tests that each of the brush world's pipelines reaches only its own look's shader code
// ge:keywords test brush bsp shader wgsl entry-point call-graph reach look budget world_entries
// ge:keywords world_shader override pipeline-variant looks_for looks_of pruned set-a-look
// ge:skill brush testing
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "brush/app/bsp_draw.hpp"
#include "check.hpp"
#include "shader/features.hpp"
#include "shader/reach.hpp"

namespace {

namespace ba = ge::brush::app;
namespace sh = ge::shader;

// The world's shader as a pipeline's module is made from it: the directive lines gone, read
// into its declarations once.
struct World {
  sh::Declared declared;
  std::string text;
  sh::Module module;
};
const World& world() {
  static const World w = [] {
    World out;
    out.declared = sh::declared(ba::world_shader());
    out.text = sh::cut(ba::world_shader(), std::vector<std::string>{}).text;
    out.module = sh::parse_module(out.text);
    return out;
  }();
  return w;
}

using Names = std::set<std::string, std::less<>>;

// The functions `entry` reaches, itself among them.
Names reached(std::string_view entry) {
  const sh::Reach got = sh::reach(world().text, world().module, entry);
  return {got.functions.begin(), got.functions.end()};
}

size_t bytes_of(std::string_view entry) {
  return sh::reach(world().text, world().module, entry).bytes;
}

// Every function the shader declares.
Names functions() {
  Names out;
  for (const sh::Declaration& d : world().module.declarations)
    if (d.kind == sh::DeclKind::function) out.insert(d.name);
  return out;
}

// What stands between a function's name and its body: its parameters and what it returns.
std::string_view head_of(std::string_view name) {
  for (const sh::Declaration& d : world().module.declarations) {
    if (d.kind != sh::DeclKind::function || d.name != name) continue;
    const std::string_view all = std::string_view(world().text).substr(d.begin, d.end - d.begin);
    const size_t from = all.find(name) + name.size();
    return all.substr(from, all.find('{') - from);
  }
  return {};
}

// A function's whole text, its head and body.
std::string_view body_of(std::string_view name) {
  for (const sh::Declaration& d : world().module.declarations)
    if (d.kind == sh::DeclKind::function && d.name == name)
      return std::string_view(world().text).substr(d.begin, d.end - d.begin);
  return {};
}

bool word_char(char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_'; }

// The word after `mark` in `head`, e.g. the type after "->" or after the parameter's ':'.
std::string word_after(std::string_view head, std::string_view mark) {
  size_t at = head.rfind(mark);
  if (at == std::string_view::npos) return {};
  at += mark.size();
  while (at < head.size() && head[at] == ' ') ++at;
  size_t end = at;
  while (end < head.size() && word_char(head[end])) ++end;
  return std::string(head.substr(at, end - at));
}

// The entries of one set of the world's pipelines, as a load asks the shader for them.
std::vector<std::string_view> entries_of(uint32_t set) {
  std::vector<std::string_view> out;
  for (const ba::WorldEntry& e : ba::world_entries()) {
    if (ba::looks_of(e.look) != set) continue;
    out.emplace_back(e.vertex);
    out.emplace_back(e.fragment);
  }
  if (set == ba::kLooksSoft) {
    out.emplace_back("fs_ids");
    out.emplace_back("fs_ids_over");
  }
  if (set ==
      ba::kLooksModern) {  // the depth first, the faces a mover lights live, the figures' pass
    out.emplace_back("fs_view_depth");
    out.emplace_back("vs_baked");
    out.emplace_back("vs_live");
    out.emplace_back("fs_lit");
    out.emplace_back("fs_figure_at");
    out.emplace_back("vs_figures");
    out.emplace_back("fs_figures");
    out.emplace_back("fs_figures_dry");
    out.emplace_back("fs_figures_half");
    out.emplace_back("fs_figures_half_dry");
    out.emplace_back("fs_rays");
    out.emplace_back("fs_modern_sky");
    out.emplace_back("fs_modern_plain");
  }
  return out;
}

// The code of one look alone: what no pipeline of another look may reach.
const std::set<std::string_view> kSoftOnly = {
    "shade_soft", "soft_blend", "soft_blends", "soft_display_blended", "soft_index",
    "soft_knots", "soft_luxel", "soft_mip",    "soft_ripple",          "soft_ripple_at",
    "soft_scale", "soft_sky",   "soft_span",   "soft_texel",           "soft_frag"};
// (`gl_texel` is not here: the sky every look draws filters through it.)
const std::set<std::string_view> kGlOnly = {"shade_gl", "gl_filtered", "gl_ripple", "gl_frag"};
const std::set<std::string_view> kModernOnly = {
    "shade_lit",     "carried_out",   "compose_modern",  "modern_face", "modern_frag",
    "real_time",     "rebaked",       "lightmapped",     "teleport",    "parallax",
    "surf_bilinear", "relief_normal", "room_in_face",    "area_fog",    "area_fogged",
    "ggx",           "soft_shadow",   "lightmap_shadow", "capsule_one", "sun_casters_lit"};
// What the lit frame leaves out of the modern look: the lightmaps' and the rebake's.
const std::set<std::string_view> kNotLit = {"carried_out",   "rebaked",
                                            "lightmapped",   "directional_scale",
                                            "relief_normal", "lightmap_shadow"};

const std::set<std::string_view>& own_of(ba::WorldLook look) {
  if (look == ba::WorldLook::soft) return kSoftOnly;
  if (look == ba::WorldLook::gl) return kGlOnly;
  return kModernOnly;
}

TEST(the_shader_reads_whole) {
  CHECK(world().declared.faults.empty());
  CHECK(world().module.faults.empty());
}

TEST(every_pipeline_has_its_two_entries_and_they_pass_the_same_values) {
  const Names all = functions();
  CHECK(ba::world_entries().size() == size_t(7));
  for (const ba::WorldEntry& e : ba::world_entries()) {
    CHECK_MSG(all.contains(std::string_view(e.vertex)), e.vertex);
    CHECK_MSG(all.contains(std::string_view(e.fragment)), e.fragment);
    // What the vertex stage writes is the struct the fragment stage reads: no value is written
    // for a pipeline that drops it.
    const std::string wrote = word_after(head_of(e.vertex), "->");
    const std::string read = word_after(head_of(e.fragment), ":");
    CHECK_MSG(!wrote.empty() && wrote == read, e.label);
  }
}

TEST(a_look_s_pipeline_reaches_no_other_look_s_code) {
  const Names all = functions();
  for (const std::set<std::string_view>* set : {&kSoftOnly, &kGlOnly, &kModernOnly}) {
    for (std::string_view name : *set) CHECK_MSG(all.contains(name), std::string(name).c_str());
  }
  for (const ba::WorldEntry& e : ba::world_entries()) {
    for (const char* entry : {e.vertex, e.fragment}) {
      const Names got = reached(entry);
      for (const std::set<std::string_view>* other : {&kSoftOnly, &kGlOnly, &kModernOnly}) {
        if (other == &own_of(e.look)) continue;
        for (std::string_view name : *other) {
          CHECK_MSG(!got.contains(name),
                    (std::string(entry) + " reaches " + std::string(name)).c_str());
        }
      }
    }
  }
}

TEST(each_look_reaches_its_own_code) {
  // The lists above name live code: a look that stopped reaching its own would pass the test
  // before this one for nothing.
  CHECK(reached("fs_soft").contains("soft_texel"));
  CHECK(reached("fs_over_soft").contains("soft_blend"));
  CHECK(reached("fs_gl").contains("gl_filtered"));
  CHECK(reached("vs_gl").contains("gl_ripple"));
  CHECK(reached("fs_modern").contains("rebaked"));
  CHECK(reached("fs_lit").contains("real_time"));
}

TEST(every_look_s_solid_faces_write_how_they_moved_on_the_screen) {
  // What the temporal resolves and the made frames (vid_framegen) find the last frame by: with the
  // faces' motion left at nothing, a turning camera smears the whole world.
  for (const char* entry :
       {"fs_lit", "fs_modern", "fs_modern_sky", "fs_modern_plain", "fs_gl", "fs_soft"})
    CHECK_MSG(reached(entry).contains("screen_motion"), entry);
}

TEST(the_lit_frame_reaches_no_lightmap_or_rebake_code) {
  const Names all = functions();
  const Names got = reached("fs_lit");
  for (std::string_view name : kNotLit) {
    CHECK_MSG(all.contains(name), std::string(name).c_str());
    CHECK_MSG(!got.contains(name), ("fs_lit reaches " + std::string(name)).c_str());
  }
}

// Code a pixel never takes still costs it on a tiled GPU (docs/perf.md): the faces lit by their
// lightmaps are drawn by a pipeline with no light loop in it, and the faces lit live by fs_lit.
TEST(the_lightmapped_faces_reach_no_real_time_lights) {
  for (const char* entry : {"fs_modern", "fs_modern_sky", "fs_modern_plain", "fs_over_modern"})
    CHECK_MSG(!reached(entry).contains("real_time"), entry);
}

// The faces the cull parts by the light that can reach them (bsp_cull.hpp's FaceClass), each
// drawn by a shader without the code of the lights that cannot.
TEST(each_face_class_reaches_the_lights_that_can_reach_it_alone) {
  const Names whole = reached("fs_modern"), sky = reached("fs_modern_sky"),
              plain = reached("fs_modern_plain");
  CHECK(whole.contains("modern_dynamic_light") && whole.contains("sky_in_room"));
  CHECK(!sky.contains("modern_dynamic_light") && sky.contains("sky_in_room"));
  CHECK(!plain.contains("modern_dynamic_light") && !plain.contains("sky_in_room"));
  for (const char* name : {"soft_shadow", "across_pools", "bent_casters"})
    CHECK_MSG(!sky.contains(std::string_view(name)), name);
  CHECK(!plain.contains("ortho_lit"));
}

// The solid faces' own sets hold no other kind's code (the sky, a teleporter), a frame with no fog
// none of the fog's, a map with no polished material none of the finish's.
TEST(the_solid_faces_sets_leave_out_what_a_solid_face_never_is) {
  const auto in_set = [](const std::vector<std::string>& features, const char* entry) {
    const std::string text = sh::cut(ba::world_shader(), features).text;
    const sh::Module module = sh::parse_module(text);
    CHECK(module.faults.empty());
    const sh::Reach got = sh::reach(text, module, entry);
    return Names(got.functions.begin(), got.functions.end());
  };
  for (const char* entry : {"fs_modern", "fs_modern_sky", "fs_modern_plain"}) {
    const Names whole = reached(entry), solid = in_set({"solid"}, entry),
                clear = in_set({"solid", "clear"}, entry), dull = in_set({"solid", "dull"}, entry);
    for (std::string_view name : {"teleport", "map_sky", "fast_sky"})
      CHECK_MSG(whole.contains(name) && !solid.contains(name), entry);
    for (std::string_view name : {"area_fog", "flat_fog_at"})
      CHECK_MSG(solid.contains(name) && !clear.contains(name), entry);
    CHECK_MSG(solid.contains("finish_lit") && !dull.contains("finish_lit"), entry);
    // A half float is stored whole with or without the fog.
    for (const Names* set : {&whole, &solid, &clear, &dull})
      CHECK_MSG(set->contains("storable"), entry);
  }
}

TEST(the_rays_walks_are_in_the_traced_set_alone) {
  const std::string traced = sh::cut(ba::world_shader(), std::vector<std::string>{"rays"}).text;
  const sh::Module module = sh::parse_module(traced);
  CHECK(module.faults.empty());
  for (const char* entry : {"fs_modern", "fs_lit"}) {
    const sh::Reach got = sh::reach(traced, module, entry);
    CHECK_MSG(std::find(got.functions.begin(), got.functions.end(), "world_nearest") !=
                  got.functions.end(),
              entry);
    CHECK_MSG(!reached(entry).contains("world_nearest"), entry);
    CHECK_MSG(!reached(entry).contains("world_blocks"), entry);
  }
}

// The modern look's three light paths work out only their base light; what goes over it (the
// reflections, the finish) is added once, by `compose_modern`, so no path can leave one out.
TEST(the_modern_light_paths_add_their_extras_in_one_place) {
  const std::string_view composer = body_of("compose_modern");
  CHECK(composer.find("room_in_face(") != std::string_view::npos);
  CHECK(composer.find("finish_lit(") != std::string_view::npos);
  for (std::string_view path : {"real_time", "carried_out"}) {
    const std::string_view body = body_of(path);
    const std::string name(path);
    CHECK_MSG(!body.empty(), name.c_str());
    CHECK_MSG(body.find("return compose_modern(") != std::string_view::npos,
              (name + " returns past the composer").c_str());
    CHECK_MSG(body.find("room_in_face(") == std::string_view::npos,
              (name + " adds the reflections itself").c_str());
    CHECK_MSG(body.find("finish_lit(") == std::string_view::npos,
              (name + " adds the finish itself").c_str());
  }
}

// The living light's numbers are not a lightmap's, whose rule the finish is laid by: handed them as
// they are, a fire behind a carved face and a metal's shine go near black.
TEST(the_living_light_hands_the_finish_light_as_a_lightmap_holds_it) {
  const std::string_view body = body_of("fs_living");
  CHECK(!body.empty());
  CHECK(body.find("finish_lit(in, f, painted_light(") != std::string_view::npos);
}

// Nearly every pixel is a wall that stays: its shader holds no word of what lights a door.
TEST(a_still_walls_shader_holds_nothing_of_a_movers_light) {
  const auto living = [](const std::vector<std::string>& features) {
    const std::string text = sh::cut(ba::world_shader(), features).text;
    const size_t at = text.find("fn fs_living(");
    return at == std::string::npos ? std::string() : text.substr(at);
  };
  const std::string wall = living({"solid", "walls"}), other = living({"solid"});
  CHECK(wall.find("relight_surface(") != std::string::npos);
  CHECK(wall.find("mover_lights(") == std::string::npos);
  CHECK(wall.find("lightmap(") == std::string::npos);
  // A door at rest takes the light of the sheet it lies on, and its own as it moves off.
  CHECK(other.find("relight_surface(") != std::string::npos);
  CHECK(other.find("mover_lights(") != std::string::npos);
}

TEST(no_pipeline_is_cut_by_a_constant) {
  // An override folds its branches but leaves them in the source the GPU's compiler gets, and the
  // folded copy is new code to that compiler: a look is an entry point, never a constant.
  for (const sh::Declaration& d : world().module.declarations)
    CHECK_MSG(d.kind != sh::DeclKind::overridden, ("bsp.wgsl declares override " + d.name).c_str());
}

TEST(each_entry_has_its_budget_line_and_stays_inside_it) {
  // The lines are the shader's own (`#budget`, held by make shaders-check too): an entry with no
  // line of its own would be held only to the default every shader gets, far over what a classic
  // look's pipeline is.
  std::vector<std::string_view> entries;
  for (uint32_t set : {ba::kLooksModern, ba::kLooksGl, ba::kLooksSoft})
    for (std::string_view e : entries_of(set))
      if (std::find(entries.begin(), entries.end(), e) == entries.end()) entries.push_back(e);
  CHECK(entries.size() == size_t(24));
  for (std::string_view entry : entries) {
    const auto& lines = world().declared.budgets;
    const bool own = std::any_of(lines.begin(), lines.end(),
                                 [&](const sh::Budget& b) { return b.entry == entry; });
    CHECK_MSG(own, ("bsp.wgsl has no #budget line for " + std::string(entry)).c_str());
    const size_t budget = sh::budget_of(world().declared, "", entry);
    const size_t got = bytes_of(entry);
    CHECK_MSG(got > 0 && got <= budget, (std::string(entry) + " reaches " + std::to_string(got) +
                                         " bytes, its budget is " + std::to_string(budget))
                                            .c_str());
    CHECK_MSG(budget < sh::kDefaultBudgetBytes, std::string(entry).c_str());
  }
  // The classic looks are a fraction of the modern one: what the cut is for.
  CHECK(bytes_of("fs_gl") * 2 < bytes_of("fs_modern"));
  CHECK(bytes_of("fs_soft") * 2 < bytes_of("fs_modern"));
}

TEST(a_set_s_module_holds_its_own_look_alone) {
  // The text a load hands the GPU's compiler for one set: pruned to what the set's entries
  // reach, so no function of another look is in it at all, and a classic look's is well under
  // half the whole shader.
  const Names all = functions();
  for (uint32_t set : {ba::kLooksModern, ba::kLooksGl, ba::kLooksSoft}) {
    const std::vector<std::string_view> entries = entries_of(set);
    const std::string text = sh::pruned(world().text, entries);
    const sh::Module module = sh::parse_module(text);
    CHECK(module.faults.empty());
    Names kept;
    for (const sh::Declaration& d : module.declarations)
      if (d.kind == sh::DeclKind::function) kept.insert(d.name);
    Names wanted;
    for (std::string_view e : entries)
      for (const std::string& f : reached(e)) wanted.insert(f);
    CHECK_MSG(kept == wanted, ("set " + std::to_string(set)).c_str());
    for (const ba::WorldEntry& e : ba::world_entries()) {
      if (ba::looks_of(e.look) == set) continue;
      CHECK_MSG(!kept.contains(std::string_view(e.fragment)), e.fragment);
    }
    if (set != ba::kLooksModern) CHECK(text.size() * 2 < world().text.size());
    CHECK(text.size() < world().text.size());
  }
}

TEST(a_load_asks_for_the_set_of_the_look_in_force) {
  ba::Scene plain;  // no palette indices, no colourmap: the software look cannot be drawn
  ba::Scene indexed;
  indexed.palette_indices.levels.emplace_back(4, uint8_t{0});
  indexed.colormap.levels.emplace_back(4, uint8_t{0});
  CHECK(!ba::soft_scene(plain));
  CHECK(ba::soft_scene(indexed));
  ba::Options o;
  o.mode = ba::Mode::v2;
  o.software = true;  // read by the classic mode alone
  CHECK(ba::looks_for(o, indexed) == ba::kLooksModern);
  o.mode = ba::Mode::classic;
  CHECK(ba::looks_for(o, indexed) == ba::kLooksSoft);
  CHECK(ba::looks_for(o, plain) == ba::kLooksGl);
  o.software = false;
  CHECK(ba::looks_for(o, indexed) == ba::kLooksGl);
  // Traced rays ask for the modern look's second set, in the modern look alone.
  o.raytrace = 3;
  CHECK(ba::looks_for(o, indexed) == ba::kLooksGl);
  o.mode = ba::Mode::v2;
  CHECK((ba::looks_for(o, indexed) & ba::kLooksRays) != 0);
  // Every pipeline belongs to one set, and the three sets and the traced one are all there is.
  uint32_t seen = ba::kLooksRays;
  for (const ba::WorldEntry& e : ba::world_entries()) seen |= ba::looks_of(e.look);
  CHECK(seen == ba::kLooksAll);
  CHECK(ba::looks_of(ba::WorldLook::lit) == ba::looks_of(ba::WorldLook::modern));
  // A world not made yet has no set; asking for none is always answered.
  const ba::BspDraw none;
  CHECK(ba::world_looks_made(none, 0));
  CHECK(!ba::world_looks_made(none, ba::kLooksGl));
}

}  // namespace
