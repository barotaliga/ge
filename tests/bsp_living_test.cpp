// kits/bsp/living.hpp and map_scene.hpp: the fixture's scene holds only the brush model that
// stays, the map's own lightmap answers for a point of its faces, the living light lights them from
// the map's lamps, and a lamp follows its light style.
//
// ge:summary Test: a brush map's living light: its scene, the lightmap's mood, the lamps' levels
// ge:keywords test bsp brush relight living-light map_scene map_mood lamp_levels light-style
// ge:skill testing bsp
#include "bsp/living.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <map>
#include <span>
#include <string>
#include <vector>

#include "bsp/living_lamps.hpp"
#include "bsp/living_lean.hpp"
#include "bsp/map_scene.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "check.hpp"

namespace {

using namespace ge::bsp;

Map fixture_map() {
  std::vector<uint8_t> bytes;
  std::string err;
  CHECK(write_bsp(sample_fixture(), Family::v29, &bytes, &err));
  Map m;
  CHECK(read_bsp(bytes, &m, &err));
  return m;
}

LivingInput input_of(const Map& m) {
  LivingInput in;
  for (const Entity& e : m.entities) {
    if (e.get("classname") != "light") continue;
    float p[3] = {0, 0, 0};
    std::sscanf(e.get("origin").c_str(), "%f %f %f", &p[0], &p[1], &p[2]);
    ge::bake::Light l;
    to_engine(p, l.pos);
    l.colour[0] = l.colour[1] = l.colour[2] = 4;
    l.radius = 0.2;
    in.light.lights.push_back(l);
    in.style.push_back(int(in.style.size()));
  }
  return in;
}

void middle_of(const MapScene& w, size_t tri, double out[3]) {
  for (size_t k = 0; k < 3; k++) {
    out[k] = 0;
    for (size_t i = 0; i < 3; i++)
      out[k] += double(w.scene.positions[size_t{w.scene.indices[tri * 3 + i]} * 3 + k]) / 3;
  }
}

}  // namespace

// The scene of what stays holds the first brush model's triangles and no other's.
Entity light_at(const std::string& origin, const std::string& level, const std::string& style) {
  Entity e;
  e.pairs = {{"classname", "light"}, {"origin", origin}, {"light", level}, {"style", style}};
  return e;
}

// A lit panel lights what is in front of it; a flame drawn on a face shines all round, on the wall
// behind it and the skull it burns in.
TEST(living_lamps_a_flames_face_shines_all_round) {
  Map m = fixture_map();
  m.family = Family::v46;
  m.entities.clear();
  MaterialLights lights;
  lights.by_texture.resize(m.textures.size());
  const uint32_t texture = m.surfaces[0].texture;
  lights.by_texture[texture].strength = 400;
  for (const bool flame : {false, true}) {
    m.textures[texture].fire = flame;
    const LivingInput in = living_lamps(m, {}, {}, &lights, std::nullopt);
    CHECK(!in.light.lights.empty());
    for (const ge::bake::Light& l : in.light.lights)
      CHECK(l.kind == (flame ? ge::bake::LightKind::point : ge::bake::LightKind::spot));
  }
}

// Lights piled into one lamp are one lamp, as bright as they were together; another style's, and
// one a step away, stay their own.
TEST(living_lamps_one_lamp_is_one_light) {
  Map m = fixture_map();
  std::erase_if(m.entities, [](const Entity& e) { return e.get("classname") == "light"; });
  const auto lamps = [&m] { return living_lamps(m, {}, {}, nullptr, std::nullopt); };
  const size_t none = lamps().light.lights.size();
  m.entities.push_back(light_at("0 0 40", "200", "0"));
  const LivingInput one = lamps();
  CHECK(one.light.lights.size() == none + 1);
  m.entities.push_back(light_at("0 0 44", "200", "0"));
  const LivingInput two = lamps();
  CHECK(two.light.lights.size() == none + 1);
  CHECK(two.style.size() == two.light.lights.size());
  CHECK(std::abs(two.light.lights[none].colour[0] - 2 * one.light.lights[none].colour[0]) < 1e-9);
  m.entities.push_back(light_at("0 0 42", "200", "5"));
  m.entities.push_back(light_at("0 0 80", "200", "0"));
  CHECK(lamps().light.lights.size() == none + 3);
}

TEST(living_scene_world_only) {
  const Map m = fixture_map();
  const MapScene all = map_scene(m, input_of(m).light);
  const MapScene still = map_scene(m, input_of(m).light, {.world_only = true});
  CHECK(!m.models.empty());
  CHECK(still.surface.size() <= all.surface.size());
  CHECK(still.scene.indices.size() == still.surface.size() * 3);
  for (const uint32_t s : still.surface) {
    CHECK(s >= uint32_t(m.models[0].first_surface));
    CHECK(s < uint32_t(m.models[0].first_surface) + uint32_t(m.models[0].surface_count));
  }
}

// A version 47 map's lamp models are left out where asked, and nothing else is.
TEST(living_scene_passes_the_lamps_models) {
  Map m = fixture_map();
  m.surfaces[0].kind = SurfaceKind::mesh;
  m.textures.push_back({});
  m.textures.back().name = "models/mapobjects/light/pendant2";
  m.surfaces[0].texture = uint32_t(m.textures.size() - 1);
  const auto holds = [&](int version) {
    m.version = version;
    const MapScene w = map_scene(m, input_of(m).light, {.pass_lamps = true});
    CHECK(std::find(w.surface.begin(), w.surface.end(), 1u) != w.surface.end());
    return std::find(w.surface.begin(), w.surface.end(), 0u) != w.surface.end();
  };
  CHECK(holds(46));
  CHECK(!holds(47));
}

// A face whose texture has holes names its picture and where its corners lie in it; the rest of the
// scene is whole, and a map with no such texture carries nothing.
TEST(living_scene_tells_a_fence_from_a_board) {
  const Map m = fixture_map();
  LightInput in = input_of(m).light;
  CHECK(map_scene(m, in).scene.tri_holes.empty());
  const uint32_t worn = m.surfaces[0].texture;
  in.holes.resize(worn + 1);
  in.holes[worn].picture = {.width = 2, .height = 1, .stops = {1, 0}, .open = 0.5f};
  in.holes[worn].per_st[0] = 0.25f;
  in.holes[worn].per_st[1] = 0.5f;
  const MapScene w = map_scene(m, in);
  CHECK(w.scene.holes.size() == size_t{1});
  CHECK(w.scene.tri_holes.size() == w.surface.size());
  for (size_t t = 0; t < w.surface.size(); t++) {
    const Surface& s = m.surfaces[w.surface[t]];
    const bool plain = s.kind != SurfaceKind::sky && s.kind != SurfaceKind::liquid;
    CHECK(w.scene.tri_holes[t] == (s.texture == worn && plain ? 0u : ge::bake::kNoHoles));
    if (w.scene.tri_holes[t] != 0) continue;
    CHECK(w.scene.holes_of(t) != nullptr);
    const size_t v = w.scene.indices[t * 3];
    CHECK(w.scene.uvs[v * 2] == m.vertices[v].st[0] * 0.25f);
    CHECK(w.scene.uvs[v * 2 + 1] == m.vertices[v].st[1] * 0.5f);
  }
}

// An even lightmap answers its own brightness, 128 the light's 1, at every flat face's middle.
TEST(living_mood_reads_the_lightmap) {
  Map m = fixture_map();
  CHECK(!m.light_rgb.empty());
  for (uint8_t& b : m.light_rgb) b = 64;
  const MapScene w = map_scene(m, input_of(m).light, {.world_only = true});
  const ge::relight::MoodSample mood = map_mood(m, w, 2);
  int read = 0;
  for (size_t t = 0; t < w.surface.size(); t++) {
    const Surface& s = m.surfaces[w.surface[t]];
    double p[3];
    float rgb[3] = {0, 0, 0};
    middle_of(w, t, p);
    if (!mood(uint32_t(t), p, rgb)) continue;
    CHECK(s.lightmap >= 0);
    CHECK(std::fabs(rgb[0] - std::pow(float(s.styles > 1 ? s.styles : 1), 2.2f)) < 1e-3);
    read++;
  }
  CHECK(read > 0);
}

// The lamps light the fixture's faces, and each lamp follows the level of its style.
TEST(living_light_of_the_fixture) {
  const Map m = fixture_map();
  LivingInput in = input_of(m);
  CHECK(!in.light.lights.empty());
  ge::relight::Spec spec;
  spec.spacing = 0.25;
  spec.lamp_samples = 8;
  spec.gather = 16;
  spec.bounces = 2;
  spec.mood = 0;
  spec.workers = 2;
  const LivingLight light = living_light(m, in, spec);
  CHECK(!light.field.tiles.empty());
  CHECK(light.field.tri_sheet.size() == light.world.surface.size());
  double most = 0;
  for (size_t t = 0; t < light.world.surface.size(); t++) {
    if (light.field.tri_sheet[t] == ge::relight::kNone) continue;
    double p[3];
    float rgb[3] = {0, 0, 0};
    middle_of(light.world, t, p);
    ge::relight::field_light(light.field, light.world.scene, uint32_t(t), p, nullptr, rgb);
    CHECK(rgb[0] >= 0);
    most = rgb[0] > most ? rgb[0] : most;
  }
  CHECK(most > 0);

  std::vector<float> levels;
  const float styles[] = {0.5f};
  lamp_levels(light, styles, &levels);
  CHECK(levels.size() == in.light.lights.size());
  CHECK(std::fabs(levels[0] - std::pow(0.5f, 2.2f)) < 1e-6f);  // half as bright as shown
  for (size_t i = 1; i < levels.size(); i++) CHECK(levels[i] == 1.0f);
}

// The light leaned on its lamps is as bright and of the same hue, with less of it soft; at 0 not a
// bit moves, and a face no lamp reaches keeps what it had.
TEST(living_light_leaned_on_its_lamps) {
  const Map m = fixture_map();
  LivingInput in = input_of(m);
  ge::relight::Spec spec;
  spec.spacing = 0.25;
  spec.lamp_samples = 8;
  spec.gather = 32;
  spec.bounces = 2;
  spec.workers = 2;
  const LivingLight plain = living_light(m, in, spec);
  LivingLight same = plain;
  lean_on_lamps(same.field, same.world.scene, 0);
  CHECK(same.field.rest == plain.field.rest);
  in.lean = 1;
  const LivingLight leaned = living_light(m, in, spec);
  const std::vector<float> out(in.light.lights.size(), 0.0f);  // every lamp out: the soft light
  double before[3] = {}, after[3] = {}, soft_before = 0, soft_after = 0;
  for (size_t t = 0; t < plain.world.surface.size(); t++) {
    if (plain.field.tri_sheet[t] == ge::relight::kNone) continue;
    double p[3];
    middle_of(plain.world, t, p);
    const auto lit = [&](const LivingLight& l, const float* levels) {
      std::array<float, 3> rgb{};
      ge::relight::field_light(l.field, l.world.scene, uint32_t(t), p, levels, rgb.data());
      return rgb;
    };
    const auto a = lit(plain, nullptr), b = lit(leaned, nullptr);
    const auto sa = lit(plain, out.data()), sb = lit(leaned, out.data());
    for (size_t c = 0; c < 3; c++) {
      before[c] += double{a[c]};
      after[c] += double{b[c]};
      CHECK(sb[c] >= 0 && sb[c] <= sa[c]);
    }
    if (a[1] == sa[1] && a[1] > 0) CHECK(b[1] > 0);
    soft_before += double{sa[1]};
    soft_after += double{sb[1]};
  }
  CHECK(soft_before > 0 && soft_after < 0.9 * soft_before);
  for (size_t c = 0; c < 3; c++) CHECK(std::fabs(after[c] / before[c] - 1) < 0.05);
}

// A field is worked out once for one scene and Spec, read back after, and never for another's.
TEST(living_light_is_kept) {
  const Map m = fixture_map();
  const LivingInput in = input_of(m);
  ge::relight::Spec spec;
  spec.spacing = 0.5;
  spec.lamp_samples = 4;
  spec.gather = 8;
  spec.bounces = 1;
  spec.workers = 2;
  std::map<std::string, std::vector<uint8_t>> kept;
  FieldStore store;
  store.read = [&](const std::string& key, std::vector<uint8_t>* bytes) {
    const auto it = kept.find(key);
    if (it == kept.end()) return false;
    *bytes = it->second;
    return true;
  };
  store.write = [&](const std::string& key, std::span<const uint8_t> bytes) {
    kept[key].assign(bytes.begin(), bytes.end());
  };
  const LivingLight first = living_light(m, in, spec, nullptr, &store);
  CHECK(!first.kept);
  CHECK(kept.size() == 1);
  const LivingLight again = living_light(m, in, spec, nullptr, &store);
  CHECK(again.kept);
  CHECK(again.field.tiles.size() == first.field.tiles.size());

  LivingInput dimmer = in;
  dimmer.light.lights[0].colour[1] *= 0.5;
  CHECK(!living_light(m, dimmer, spec, nullptr, &store).kept);
  spec.fill = 2;
  CHECK(!living_light(m, in, spec, nullptr, &store).kept);
  CHECK(kept.size() == 3);

  for (auto& [key, bytes] : kept) bytes.resize(bytes.size() / 2);  // cut short: worked out again
  CHECK(!living_light(m, in, spec, nullptr, &store).kept);
}

// A lamp hung where the lightmap knew none counts as painted on the faces it sees near it, and on
// no other: the wall behind one, and all that is far, keep the paint they had.
TEST(living_hung_lamp_counts_as_painted) {
  const Map m = fixture_map();
  const MapScene w = map_scene(m, input_of(m).light, {.world_only = true});
  const ge::bake::Bvh tree = ge::bake::build_bvh(w.scene);
  const auto paint = map_mood(m, w);
  size_t lit = 0, dark = 0;
  for (size_t t = 0; t < w.surface.size(); t++) {
    const Surface& s = m.surfaces[w.surface[t]];
    double p[3], out[3];
    float was[3], now[3];
    middle_of(w, t, p);
    if (!paint(uint32_t(t), p, was)) continue;
    const Vertex& v = m.vertices[w.scene.indices[t * 3]];
    to_engine(v.nrm, out);
    for (const double side : {0.3, -0.3, kHungPoolM + 0.1}) {
      ge::bake::Light l;
      for (size_t k = 0; k < 3; k++) l.pos[k] = p[k] + out[k] / kUnitM * side;
      l.colour[0] = l.colour[1] = l.colour[2] = 1;
      l.core = 0.5;
      const std::vector<ge::bake::Light> hung = {l};
      CHECK(mood_with_hung(paint, w, tree, hung)(uint32_t(t), p, now));
      if (side > kHungPoolM) {
        CHECK(now[0] == was[0]);
        dark++;
      } else if (side > 0 && s.kind == SurfaceKind::planar) {
        CHECK(now[0] > was[0] + 1);
        lit++;
      }
    }
  }
  CHECK(lit > 0);
  CHECK(dark > 0);
}

// A light put out takes its own light off the paint of what it saw, never more than its share
// beside the lights that stay; with none put out the paint is untouched.
TEST(living_light_put_out_leaves_the_paint) {
  const Map m = fixture_map();
  const MapScene w = map_scene(m, input_of(m).light, {.world_only = true});
  const ge::bake::Bvh tree = ge::bake::build_bvh(w.scene);
  const auto paint = map_mood(m, w);
  size_t seen = 0;
  for (size_t t = 0; t < w.surface.size(); t++) {
    double p[3], out[3];
    float was[3], gone[3], shared[3];
    middle_of(w, t, p);
    if (!paint(uint32_t(t), p, was) || was[0] <= 0) continue;
    if (m.surfaces[w.surface[t]].kind != SurfaceKind::planar) continue;
    to_engine(m.vertices[w.scene.indices[t * 3]].nrm, out);
    ge::bake::Light l;
    for (size_t k = 0; k < 3; k++) l.pos[k] = p[k] + out[k] / kUnitM * 0.3;
    l.colour[0] = l.colour[1] = l.colour[2] = 100;
    l.core = 0.5;
    const std::vector<ge::bake::Light> off = {l}, none;
    CHECK(mood_without(paint, w, tree, off, none)(uint32_t(t), p, gone));
    CHECK(mood_without(paint, w, tree, off, off)(uint32_t(t), p, shared));
    CHECK(gone[0] < 1e-3f * was[0]);
    CHECK(std::fabs(shared[0] - was[0] / 2) < 1e-3f * was[0]);
    seen++;
  }
  CHECK(seen > 0);
}

// A strong light aimed at a wall a step away lights it softly and no brighter than kBeamMost; one
// that points down a room, a panel's and a bulb are left as the map has them.
TEST(living_aimed_light_close_to_a_wall_is_eased) {
  ge::bake::Scene s;
  s.positions = {-9, -9, 0, 9, -9, 0, 0, 9, 0};
  s.indices = {0, 1, 2};
  s.tri_material = {0};
  s.tri_chart = {ge::bake::kNoChart};
  s.materials.push_back({});
  const ge::bake::Bvh tree = ge::bake::build_bvh(s);
  const auto aimed = [](double off, double value) {
    ge::bake::Light l;
    l.kind = ge::bake::LightKind::spot;
    l.pos[2] = off;
    l.dir[0] = l.dir[1] = 0;
    l.dir[2] = -1;
    l.core = 9;
    l.reach = 38;
    l.colour[0] = l.colour[1] = l.colour[2] = value;
    l.cone_cos[0] = l.cone_cos[1] = 0.94;
    return l;
  };
  std::vector<ge::bake::Light> l = {aimed(0.8, 900), aimed(1.75, 900), aimed(4, 900),
                                    aimed(0.8, 20),  aimed(0.8, 900),  aimed(0.8, 900)};
  l[4].cone_cos[0] = 1, l[4].cone_cos[1] = 0;
  l[5].kind = ge::bake::LightKind::point;
  ease_near_beams(tree, l);
  const auto gives = [&l](size_t i, double d) {
    return l[i].colour[0] * ge::relight::lamp_fall(l[i], d);
  };
  CHECK(std::fabs(gives(0, 0.8) - kBeamMost) < 1e-4);
  CHECK(l[0].cone_cos[0] > 0.999 && l[0].cone_cos[1] < 0.2);
  CHECK(l[1].colour[0] < 900 && l[1].colour[0] > l[0].colour[0]);  // between the two
  CHECK(l[1].cone_cos[1] < 0.94 && l[1].cone_cos[1] > l[0].cone_cos[1]);
  CHECK(l[2].colour[0] == 900 && l[2].cone_cos[1] == 0.94);
  CHECK(l[3].colour[0] == 20 && l[3].cone_cos[1] < 0.2);  // a dim one only opens
  CHECK(l[4].colour[0] == 900 && l[5].colour[0] == 900);
}

// A map met for the first time is lit roughly at once, by a light of far fewer tiles and about the
// same brightness that is never kept; one whose light is kept has no use for it.
TEST(living_light_drafts_a_new_map_first) {
  const Map m = fixture_map();
  const LivingInput in = input_of(m);
  ge::relight::Spec spec;
  spec.spacing = 0.1;
  spec.lamp_samples = 8;
  spec.gather = 16;
  spec.bounces = 2;
  spec.workers = 2;
  std::map<std::string, std::vector<uint8_t>> kept;
  FieldStore store;
  store.read = [&](const std::string& key, std::vector<uint8_t>* bytes) {
    const auto it = kept.find(key);
    if (it == kept.end()) return false;
    *bytes = it->second;
    return true;
  };
  store.write = [&](const std::string& key, std::span<const uint8_t> bytes) {
    kept[key].assign(bytes.begin(), bytes.end());
  };
  const auto lit = [](const LivingLight& l) {
    double sum = 0;
    for (size_t t = 0; t < l.world.surface.size(); t++) {
      if (l.field.tri_sheet[t] == ge::relight::kNone) continue;
      double p[3];
      float rgb[3] = {0, 0, 0};
      middle_of(l.world, t, p);
      ge::relight::field_light(l.field, l.world.scene, uint32_t(t), p, nullptr, rgb);
      sum += rgb[0];
    }
    return sum;
  };
  int drafts = 0;
  size_t rough_tiles = 0;
  double rough_lit = 0;
  const auto draft = [&](const LivingLight& rough) {
    drafts++;
    rough_tiles = rough.field.tiles.size();
    rough_lit = lit(rough);
    CHECK(kept.empty());
  };
  const LivingLight whole = living_light(m, in, spec, nullptr, &store, draft);
  CHECK(drafts == 1);
  CHECK(kept.size() == 1);
  CHECK(rough_tiles > 0 && rough_tiles * 2 < whole.field.tiles.size());
  CHECK(rough_lit > 0.8 * lit(whole) && rough_lit < 1.25 * lit(whole));
  CHECK(living_light(m, in, spec, nullptr, &store, draft).kept);
  CHECK(drafts == 1);
}

// A map that goes away while its light is worked out waits for nothing, and leaves no field behind
// that the next visit would read.
TEST(living_light_told_to_stop_keeps_nothing) {
  const Map m = fixture_map();
  std::atomic<bool> stop{false};
  ge::relight::Spec spec;
  spec.stop = &stop;
  int written = 0;
  FieldStore store;
  store.read = [&](const std::string&, std::vector<uint8_t>*) {
    stop = true;  // the map goes away here, after the work began
    return false;
  };
  store.write = [&](const std::string&, std::span<const uint8_t>) { written++; };
  CHECK(living_light(m, input_of(m), spec, nullptr, &store).field.tiles.empty());
  CHECK(written == 0);
}

// A shut door stops light as its box would: solid on every side. Seen through, or with a side of
// its box less than half filled, it does not.
TEST(living_door_fills_its_box) {
  // A box of 8 x 64 x 96 units, its faces six squares of two triangles.
  Map m;
  m.textures.emplace_back();
  m.textures[0].name = "door01";
  const float size[3] = {8, 64, 96};
  for (int axis = 0; axis < 3; ++axis)
    for (int side = 0; side < 2; ++side) {
      Surface s;
      s.texture = 0;
      s.first = uint32_t(m.indices.size());
      s.count = 6;
      const int u = (axis + 1) % 3, v = (axis + 2) % 3;
      const float corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
      for (const float* c : corner) {
        Vertex p{};
        p.pos[axis] = side == 0 ? 0 : size[axis];
        p.pos[u] = c[0] * size[u];
        p.pos[v] = c[1] * size[v];
        m.indices.push_back(uint32_t(m.vertices.size()));
        m.vertices.push_back(p);
      }
      m.surfaces.push_back(s);
    }
  m.models.emplace_back();
  m.models[0].first_surface = 0;
  m.models[0].surface_count = 6;
  CHECK(fills_its_box(m, 0));

  // The same as a door built round a point of its own: the box it fills when it is shut. A wall
  // that may go is no door, and a grate holds nothing back.
  m.models.push_back(m.models[0]);
  CHECK(shut_doors(m).model.empty());
  Entity e;
  e.pairs = {{"classname", "func_door_rotating"}, {"model", "*1"}, {"origin", "100 0 10"}};
  m.entities.push_back(e);
  const ShutDoors shut = shut_doors(m);
  CHECK(shut.model == std::vector<uint32_t>{1} && shut.boxes.size() == 1);
  const float low[3] = {100, 10, 0}, high[3] = {108, 106, 64};
  for (size_t k = 0; k < 3 && !shut.boxes.empty(); ++k) {
    CHECK(std::fabs(shut.boxes[0].low[k] - low[k] * float(kUnitM)) < 1e-4f);
    CHECK(std::fabs(shut.boxes[0].high[k] - high[k] * float(kUnitM)) < 1e-4f);
  }
  m.entities[0].pairs[0].second = "func_wall";
  CHECK(shut_doors(m).model.empty());
  m.entities[0].pairs[0].second = "func_door";

  m.textures[0].name = "{grate";
  CHECK(shut_doors(m).model.empty());
  CHECK(!fills_its_box(m, 0));
  m.textures[0].name = "door01";
  m.surfaces[3].alpha = 0.5f;
  CHECK(!fills_its_box(m, 0));
  m.surfaces[3].alpha = -1;
  CHECK(fills_its_box(m, 0));

  // Both broad sides a third as tall: the light passes over them.
  for (uint32_t i = 0; i < 12; ++i)
    if (m.vertices[i].pos[2] > 0) m.vertices[i].pos[2] = 32;
  CHECK(!fills_its_box(m, 0));
}

// A brush model that waits where the map says is in the living light's scene there, on open
// triangles: a door where it is drawn, a lift at its foot. A trigger, a train and one built round a
// point of its own are not.
TEST(living_scene_holds_models_at_rest) {
  Map m;
  m.textures.emplace_back();
  // The world and five brush models, a level square each at z 100 (a lift has its foot at 0 too).
  const auto square = [&m](float z) {
    Surface s;
    s.texture = 0;
    s.first = uint32_t(m.indices.size());
    s.count = 6;
    const float corner[6][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 0}, {1, 1}, {0, 1}};
    for (const float* c : corner) {
      Vertex p{};
      p.pos[0] = c[0] * 64;
      p.pos[1] = c[1] * 64;
      p.pos[2] = z;
      p.nrm[2] = 1;
      m.indices.push_back(uint32_t(m.vertices.size()));
      m.vertices.push_back(p);
    }
    m.surfaces.push_back(s);
  };
  const char* kinds[] = {"", "func_door", "func_plat", "trigger_once", "func_train", "func_wall"};
  for (size_t i = 0; i < std::size(kinds); ++i) {
    Model model;
    model.first_surface = uint32_t(m.surfaces.size());
    square(100);
    if (i == 2) square(0);
    model.surface_count = uint32_t(m.surfaces.size()) - model.first_surface;
    m.models.push_back(model);
    if (i == 0) continue;
    Entity e;
    e.pairs = {{"classname", kinds[i]}, {"model", "*" + std::to_string(i)}};
    if (i == 5) e.pairs.emplace_back("origin", "8 0 0");
    m.entities.push_back(e);
  }

  const MapScene w = map_scene(m, {}, {.world_only = true, .resting = true});
  CHECK(w.surface.size() == 8);  // the world's two, the door's two, the lift's four
  CHECK(w.scene.tri_open.size() == w.surface.size());
  for (size_t t = 0; t < w.surface.size(); ++t) {
    const size_t model = model_of(m, w.surface[t]);
    CHECK(model < 3);
    CHECK(w.scene.tri_open[t] == (model == 0 ? 0 : 1));
    double p[3];
    middle_of(w, t, p);
    // The lift waits all of its own height but 8 under where it is drawn.
    const double z = w.surface[t] == 3 ? -92 : model == 2 ? 8 : 100;
    CHECK(std::fabs(p[1] - z * kUnitM) < 1e-4);
  }

  m.entities[1].pairs.emplace_back("targetname", "t1");  // called: it waits at its top
  CHECK(models_at_rest(m)[2].known && models_at_rest(m)[2].off[1] == 0);
  m.entities[1].pairs.emplace_back("height", "40");
  m.family = Family::v46;
  CHECK(std::fabs(models_at_rest(m)[2].off[1] + 40 * float(kUnitM)) < 1e-5f);

  const MapScene still = map_scene(m, {}, {.world_only = true});
  CHECK(still.surface.size() == 2 && still.scene.tri_open.empty());
}
