// The classic BSP families: the sample fixture written as a map of every family reads back into
// the one view with its rooms, faces, leaves, visibility, lightmaps and entities; the bytes and the
// view hold golden (tests/golden/brush_read.txt); every triangle faces into its room; each
// family's reader marks the sky, the liquids' kinds and the frames' chain alike; and the reader
// refuses what it cannot read with a reason and a next step.
//
// A deliberate change to a writer or a reader moves the golden: rewrite it with
// `GE_GOLDEN_WRITE=1 build/<preset>/tests/brush_read_test`, run the `bsp` lab before and after
// (`--tag=before`, `--compare=before`) and say in the PR why the bits moved.
//
// ge:summary Test: fixture maps of every BSP family read back, hold golden, face in, refuse damage
// ge:keywords test brush bsp v29 bsp2 v38 v46 v47 fixture read write golden leaf cluster pvs refuse
// ge:keywords sky liquid-kind texture-mark next-frame
// ge:skill brush testing
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "golden.hpp"

namespace {

namespace br = ge::brush;
constexpr const char* kGolden = "tests/golden/brush_read.txt";
constexpr br::Family kFamilies[] = {br::Family::v29, br::Family::bsp2, br::Family::v38,
                                    br::Family::v46};

bool env_set(const char* name) {
#ifdef _MSC_VER
  char* v = nullptr;
  size_t n = 0;
  const bool set = _dupenv_s(&v, &n, name) == 0 && v != nullptr;
  std::free(v);
  return set;
#else
  return std::getenv(name) != nullptr;
#endif
}

std::vector<uint8_t> written(br::Family f) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(br::sample_fixture(), f, &bytes, &error));
  if (!error.empty()) std::printf("  %s\n", error.c_str());
  return bytes;
}

br::Map read(br::Family f) {
  br::Map map;
  std::string error;
  const bool ok = br::read_bsp(written(f), &map, &error);
  if (!ok) std::printf("  %s\n", error.c_str());
  CHECK(ok);
  return map;
}

uint64_t fnv(const std::vector<uint8_t>& b) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (uint8_t c : b) h = (h ^ c) * 0x100000001b3ull;
  return h;
}

bool refused(std::vector<uint8_t> bytes, const char* expect) {
  br::Map map;
  std::string error;
  if (br::read_bsp(bytes, &map, &error)) return false;
  const bool ok =
      error.find(expect) != std::string::npos && error.find("next:") != std::string::npos;
  if (!ok) std::printf("  refusal was: %s\n", error.c_str());
  return ok;
}

}  // namespace

TEST(every_family_reads_the_fixture_back) {
  const br::Fixture fx = br::sample_fixture();
  for (br::Family f : kFamilies) {
    const br::Map m = read(f);
    CHECK(m.family == f);
    CHECK(m.leaves.size() == fx.rooms.size() + 1);
    CHECK(m.clusters == int32_t(fx.rooms.size()));
    CHECK(m.models.size() == 1);
    CHECK(m.triangles() > 80);
    CHECK(m.entities.size() == 2 + fx.lights.size());
    CHECK(m.entities[0].get("classname") == "worldspawn");
    CHECK(m.entities[0].get("message") == fx.message);
    CHECK(m.entities[1].get("classname") == "info_player_start");
    CHECK(m.patches == (f == br::Family::v46 ? 1u : 0u));
    for (const br::Surface& s : m.surfaces) {
      CHECK(s.count % 3 == 0);
      CHECK(s.lightmap >= 0);
    }
  }
}

TEST(a_46_map_keeps_the_flares_its_compiler_left_at_its_lights) {
  br::Fixture fx = br::sample_fixture();
  br::Flare lamp;
  lamp.origin[0] = 32, lamp.origin[1] = -16, lamp.origin[2] = 96;
  lamp.colour[0] = 1, lamp.colour[1] = 0.5f, lamp.colour[2] = 0.25f;
  lamp.normal[2] = -1;
  fx.flares = {lamp, br::Flare{}};
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK(br::write_bsp(fx, br::Family::v46, &bytes, &error));
  br::Map m;
  CHECK(br::read_bsp(bytes, &m, &error));
  CHECK(m.billboards == 2);
  CHECK(m.flares.size() == 2);
  if (m.flares.size() == 2) {
    CHECK(m.flares[0].origin[0] == 32 && m.flares[0].origin[1] == -16 &&
          m.flares[0].origin[2] == 96);
    CHECK(m.flares[0].colour[1] == 0.5f && m.flares[0].colour[2] == 0.25f);
    CHECK(m.flares[0].normal[2] == -1);
    CHECK(m.flares[1].normal[0] == 0 && m.flares[1].normal[2] == 0);
  }
  CHECK(read(br::Family::v46).flares.empty());  // the plain fixture has none
}

TEST(a_47_map_reads_as_the_46_family_keeping_its_version) {
  std::vector<uint8_t> bytes = written(br::Family::v46);
  bytes[4] = 47;  // the header's version word, low byte first
  br::Map m;
  std::string error;
  CHECK(br::read_bsp(bytes, &m, &error));
  CHECK(m.family == br::Family::v46);
  CHECK(m.version == 47);
  bool known = false;
  CHECK(br::family_of(bytes, &known) == br::Family::v46 && known);
  const br::Map m46 = read(br::Family::v46);
  CHECK(m46.version == 46);
  CHECK(m.triangles() == m46.triangles());
  CHECK(m.patches == m46.patches);
  CHECK(m.brushes.size() == m46.brushes.size());
}

// A 46 map compiled without its light keeps its faces' page numbers and has no pages (Team Arena's
// texturegrab): it plays, lit by its vertices.
TEST(a_46_map_without_its_light_is_lit_by_its_vertices) {
  std::vector<uint8_t> bytes = written(br::Family::v46);
  constexpr size_t kLightmaps = 8 + 14 * 8 + 4;  // the lump's length in the directory
  for (size_t i = 0; i < 4; ++i) bytes[kLightmaps + i] = 0;
  br::Map m;
  std::string error;
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  CHECK(m.lightmaps.empty());
  CHECK(m.triangles() == read(br::Family::v46).triangles());
  for (const br::Surface& s : m.surfaces) CHECK(s.lightmap == -1);
}

TEST(a_room_s_centre_is_its_leaf_and_outside_is_solid) {
  const br::Fixture fx = br::sample_fixture();
  for (br::Family f : kFamilies) {
    const br::Map m = read(f);
    for (size_t r = 0; r < fx.rooms.size(); ++r) {
      float p[3];
      for (int k = 0; k < 3; ++k) p[k] = float(fx.rooms[r].min[k] + fx.rooms[r].max[k]) / 2;
      const uint32_t leaf = br::leaf_at(m, p);
      CHECK(leaf == r + 1);
      CHECK(!m.leaves[leaf].solid);
      CHECK(m.leaves[leaf].cluster == int32_t(r));
    }
    const float outside[3] = {-40, -40, 10}, inside_wall[3] = {600, 20, 20};
    CHECK(m.leaves[br::leaf_at(m, outside)].solid);
    CHECK(m.leaves[br::leaf_at(m, inside_wall)].solid);
  }
}

TEST(a_leaf_carries_its_ambient_levels) {
  br::Fixture fx = br::sample_fixture();
  fx.rooms[0].ambient[br::kAmbientSky] = 200;
  fx.rooms[2].ambient[br::kAmbientWater] = 90;
  fx.rooms[2].ambient[br::kAmbientLava] = 7;
  for (br::Family f : kFamilies) {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_bsp(fx, f, &bytes, &error), error);
    br::Map m;
    CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
    const bool stores = f == br::Family::v29 || f == br::Family::bsp2;
    for (size_t r = 0; r < fx.rooms.size(); ++r) {
      for (int k = 0; k < 4; ++k) {
        CHECK(m.leaves[r + 1].ambient[k] == (stores ? fx.rooms[r].ambient[k] : 0));
      }
    }
    for (uint8_t a : m.leaves[0].ambient) CHECK(a == 0);  // the solid leaf hears nothing
  }
}

TEST(the_visibility_reaches_two_doorways_deep) {
  for (br::Family f : kFamilies) {
    const br::Map m = read(f);
    // hall 0, east door 1, side room 2, north door 3, corridor 4, vault door 5, vault 6.
    CHECK(br::cluster_sees(m, 0, 2) && br::cluster_sees(m, 2, 0));
    CHECK(br::cluster_sees(m, 0, 4));
    CHECK(br::cluster_sees(m, 4, 6));
    CHECK(!br::cluster_sees(m, 2, 6) && !br::cluster_sees(m, 6, 2));
    CHECK(!br::cluster_sees(m, 0, 6));
    CHECK(!br::cluster_sees(m, -1, 0));
  }
}

TEST(a_room_sees_its_own_faces_and_not_a_room_three_doorways_off) {
  for (br::Family f : {br::Family::v29, br::Family::bsp2, br::Family::v38}) {
    const br::Map m = read(f);
    std::vector<uint8_t> seen;
    // Leaf 1 is the hall (cluster 0), leaf 7 the vault (cluster 6): the hall sees none of it.
    const uint32_t n = br::potentially_visible(m, 1, &seen);
    CHECK(n > 0 && n < m.surfaces.size());
    CHECK(m.leaves[1].marks > 0 && m.leaves[7].marks > 0);
    for (uint32_t k = 0; k < m.leaves[1].marks; ++k)
      CHECK(seen[m.marks[m.leaves[1].first_mark + k]]);
    for (uint32_t k = 0; k < m.leaves[7].marks; ++k) {
      CHECK(!seen[m.marks[m.leaves[7].first_mark + k]]);
    }
    // The eye in solid (leaf 0) sees everything.
    CHECK(br::potentially_visible(m, 0, &seen) == m.surfaces.size());
    // Every lit face's styles are numbered, the first the steady one the fixture lights with.
    for (const br::Surface& s : m.surfaces) {
      if (s.styles > 0) CHECK(s.style[0] == 0);
      for (int k = s.styles; k < 4; ++k) CHECK(s.style[k] == 255);
    }
  }
}

TEST(a_light_of_its_own_style_lights_a_second_lightmap_on_its_rooms_faces) {
  br::Fixture fx = br::sample_fixture();
  fx.lights[0].style = 5;  // the hall's lamp
  for (br::Family f : {br::Family::v29, br::Family::bsp2, br::Family::v38}) {
    std::vector<uint8_t> bytes;
    std::string err;
    CHECK(br::write_bsp(fx, f, &bytes, &err));
    br::Map m;
    CHECK_MSG(br::read_bsp(bytes, &m, &err), err.c_str());
    int styled = 0;
    for (const br::Surface& s : m.surfaces) {
      if (s.styles == 2) {
        CHECK(s.style[0] == 0 && s.style[1] == 5 && s.style[2] == 255);
        ++styled;
      }
    }
    CHECK(styled >= 6);  // the hall's floor, ceiling and walls at least
  }
}

TEST(every_triangle_faces_into_its_room) {
  for (br::Family f : kFamilies) {
    const br::Map m = read(f);
    for (const br::Surface& s : m.surfaces) {
      for (uint32_t t = s.first; t < s.first + s.count; t += 3) {
        const float* a = m.vertices[m.indices[t]].pos;
        const float* b = m.vertices[m.indices[t + 1]].pos;
        const float* c = m.vertices[m.indices[t + 2]].pos;
        const double e1[3] = {double(b[0]) - a[0], double(b[1]) - a[1], double(b[2]) - a[2]};
        const double e2[3] = {double(c[0]) - a[0], double(c[1]) - a[1], double(c[2]) - a[2]};
        const double n[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                             e1[0] * e2[1] - e1[1] * e2[0]};
        const float* vn = m.vertices[m.indices[t]].nrm;
        CHECK(n[0] * vn[0] + n[1] * vn[1] + n[2] * vn[2] >= 0);
      }
    }
  }
}

TEST(lightmaps_cover_their_surfaces_and_the_lights_show) {
  for (br::Family f : kFamilies) {
    const br::Map m = read(f);
    for (const br::Surface& s : m.surfaces) {
      for (uint32_t t = s.first; t < s.first + s.count; ++t) {
        const br::Vertex& v = m.vertices[m.indices[t]];
        CHECK(v.lm[0] > 0 && v.lm[0] < 1 && v.lm[1] > 0 && v.lm[1] < 1);
      }
      const br::Lightmap& l = m.lightmaps[size_t(s.lightmap)];
      CHECK(l.offset + size_t(l.width) * l.height * 3 <= m.light_rgb.size());
    }
    uint8_t lo = 255, hi = 0;
    for (uint8_t c : m.light_rgb) lo = std::min(lo, c), hi = std::max(hi, c);
    CHECK(hi > 150);
  }
}

TEST(the_29_family_and_bsp2_read_to_the_same_geometry) {
  const br::Map a = read(br::Family::v29), b = read(br::Family::bsp2);
  CHECK(a.vertices.size() == b.vertices.size());
  CHECK(a.indices == b.indices);
  CHECK(a.light_rgb == b.light_rgb);
  CHECK(a.pvs == b.pvs);
  const br::Map c = read(br::Family::v38);
  CHECK(a.indices == c.indices);
  CHECK(a.light_rgb == c.light_rgb);
}

// The sample fixture with a sky, two liquids and a two-frame cycle: each family's reader marks
// them from what it stores (29: names; 38: the texinfo's flags and chain), and alike.
TEST(the_readers_mark_sky_liquids_and_frames_alike) {
  br::Fixture fx = br::sample_fixture();
  fx.rooms[0].ceiling = "sky1";     // hall
  fx.rooms[2].floor = "*lava1";     // side room
  fx.rooms[6].floor = "*teleport";  // vault
  fx.rooms[4].wall = "+0light";     // corridor
  fx.rooms[0].wall = "+1light";     // hall
  for (br::Family f : {br::Family::v29, br::Family::v38}) {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_bsp(fx, f, &bytes, &error), error);
    br::Map m;
    CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
    const auto mark = [&](const std::string& name) -> const br::Texture* {
      for (const br::Texture& t : m.textures) {
        if (t.name == name || t.name == "fixture/" + name) return &t;
      }
      return nullptr;
    };
    const br::Texture* sky = mark("sky1");
    const br::Texture* lava = mark("*lava1");
    const br::Texture* tele = mark("*teleport");
    const br::Texture* frame0 = mark("+0light");
    const br::Texture* frame1 = mark("+1light");
    const br::Texture* wall = mark("metal");
    CHECK(sky && lava && tele && frame0 && frame1 && wall);
    if (!(sky && lava && tele && frame0 && frame1 && wall)) continue;
    CHECK(sky->sky && sky->liquid == br::Liquid::none);
    CHECK(lava->liquid == br::Liquid::lava && !lava->sky);
    CHECK(tele->liquid == br::Liquid::teleport);
    CHECK(!wall->sky && wall->liquid == br::Liquid::none && wall->next == -1);
    // 38 chains the frames; 29 names them (anim.hpp reads the names).
    if (f == br::Family::v38) {
      CHECK(m.textures[size_t(frame0->next)].name == frame1->name);
      CHECK(m.textures[size_t(frame1->next)].name == frame0->name);
    }
    int skies = 0, liquids = 0;
    for (const br::Surface& s : m.surfaces) {
      const br::Texture& t = m.textures[s.texture];
      skies += s.kind == br::SurfaceKind::sky;
      liquids += s.kind == br::SurfaceKind::liquid;
      CHECK((s.kind == br::SurfaceKind::sky) == t.sky);
      CHECK((s.kind == br::SurfaceKind::liquid) == (t.liquid != br::Liquid::none));
    }
    CHECK(skies > 0 && liquids > 0);
  }
  CHECK(br::liquid_by_name("*WATER4") == br::Liquid::water);
  CHECK(br::liquid_by_name("*04mwat1") == br::Liquid::other);
  CHECK(std::string(br::liquid_name(br::Liquid::teleport)) == "teleport");
}

TEST(a_lit_file_drops_into_a_29_map) {
  br::Map m = read(br::Family::v29);
  std::vector<uint8_t> lit = {'Q', 'L', 'I', 'T', 1, 0, 0, 0};
  for (size_t i = 0; i < m.light_rgb.size(); ++i) lit.push_back(uint8_t(i % 3 == 0 ? 200 : 10));
  std::string error;
  CHECK(br::read_lit(lit, &m, &error));
  CHECK(m.light_rgb[0] == 200 && m.light_rgb[1] == 10);
  lit.pop_back();
  CHECK(!br::read_lit(lit, &m, &error));
  CHECK(error.find("next:") != std::string::npos);
}

TEST(the_fixtures_hold_golden) {
  std::string table = "# family bytes triangles file-digest view-digest (brush_read_test)\n";
  std::vector<std::vector<uint64_t>> rows;
  for (br::Family f : kFamilies) {
    const std::vector<uint8_t> bytes = written(f);
    const br::Map m = read(f);
    rows.push_back({uint64_t(f), bytes.size(), m.triangles(), fnv(bytes), br::map_digest(m)});
    char row[128];
    std::snprintf(row, sizeof row, "%x %zx %zx %016llx %016llx\n", unsigned(f), bytes.size(),
                  m.triangles(), static_cast<unsigned long long>(fnv(bytes)),
                  static_cast<unsigned long long>(br::map_digest(m)));
    table += row;
  }
  if (env_set("GE_GOLDEN_WRITE")) {
    std::ofstream(ge::test::root_path(kGolden)) << table;
    std::printf("  wrote %s\n", kGolden);
    return;
  }
  const auto golden = ge::test::golden_rows(kGolden);
  CHECK(golden.size() == rows.size());
  for (size_t r = 0; r < golden.size() && r < rows.size(); ++r) CHECK(golden[r] == rows[r]);
}

TEST(damage_is_refused_with_a_reason) {
  CHECK(refused({1, 2, 3}, "under 8 bytes"));
  CHECK(refused({'X', 'Y', 'Z', 'W', 0, 0, 0, 0}, "unknown first word"));
  CHECK(refused({'I', 'B', 'S', 'P', 48, 0, 0, 0}, "version 48"));
  CHECK(refused({'2', 'P', 'S', 'B', 0, 0, 0, 0}, "2PSB"));
  for (br::Family f : kFamilies) {
    std::vector<uint8_t> b = written(f);
    b.resize(b.size() / 2);
    CHECK(refused(b, "past the end"));
    // The second lump's length made not a whole number of records.
    std::vector<uint8_t> c = written(f);
    const size_t dir = f == br::Family::v29 || f == br::Family::bsp2 ? 4 : 8;
    c[dir + 12] = uint8_t(c[dir + 12] - 1);
    CHECK(refused(c, "whole number"));
  }
  std::string error;
  std::vector<br::Entity> ents;
  CHECK(!br::parse_entities("{\n\"a\" \"b\"\n\"c\"\n}", &ents, &error));
  CHECK(error.find("line 3") != std::string::npos);
  CHECK(br::parse_entities("// a note\n{ \"a\" \"b\" }\n{ }", &ents, &error));
  CHECK(ents.size() == 2 && ents[0].get("a") == "b" && ents[1].pairs.empty());
}

TEST(the_v38_reader_marks_a_lamp_s_strength_and_a_flowing_picture) {
  br::Fixture fx = br::sample_fixture();
  fx.rooms[0].ceiling = "lamp1";  // hall
  fx.rooms[2].floor = "flow1";    // side room
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(fx, br::Family::v38, &bytes, &error), error);
  br::Map m;
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  int lamps = 0, flows = 0;
  for (const br::Texture& t : m.textures) {
    if (t.name == "fixture/lamp1") {
      CHECK(t.lamp == br::kFixtureLamp && !t.flowing && !t.sky);
      ++lamps;
    } else if (t.name == "fixture/flow1") {
      CHECK(t.flowing && t.lamp == 0);
      ++flows;
    } else {
      CHECK(t.lamp == 0 && !t.flowing);
    }
  }
  CHECK(lamps == 1 && flows == 1);
  // The face's own mark: only the faces that wear the flowing picture slide it.
  int sliding = 0;
  for (const br::Surface& f : m.surfaces) {
    CHECK(f.flowing == (m.textures[f.texture].name == "fixture/flow1"));
    sliding += f.flowing ? 1 : 0;
  }
  CHECK(sliding > 0);
  // 29 has no such marks: the names alone change nothing.
  CHECK_MSG(br::write_bsp(fx, br::Family::v29, &bytes, &error), error);
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  for (const br::Texture& t : m.textures) CHECK(t.lamp == 0 && !t.flowing);
}

TEST(the_v38_reader_marks_how_opaque_each_face_is_drawn) {
  // One picture laid three ways: a third opaque, two thirds, and whole. Each face keeps its own.
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v38, &bytes, &error), error);
  const auto word = [&](size_t at) {
    uint32_t v = 0;
    std::memcpy(&v, bytes.data() + at, 4);
    return v;
  };
  // The texture records (lump 5): 76 bytes each, the flags at 32 and the name at 40.
  const size_t first = word(8 + 5 * 8), count = word(8 + 5 * 8 + 4) / 76;
  const auto name_of = [&](size_t i) {
    return std::string(reinterpret_cast<const char*>(bytes.data() + first + i * 76 + 40));
  };
  std::vector<size_t> same;
  for (size_t i = 0; i < count && same.size() < 3; ++i) {
    same.clear();
    for (size_t k = i; k < count; ++k)
      if (name_of(k) == name_of(i)) same.push_back(k);
  }
  CHECK(same.size() >= 3);
  if (same.size() < 3) return;
  const uint32_t third = 0x10, two_thirds = 0x20;
  std::memcpy(bytes.data() + first + same[0] * 76 + 32, &third, 4);
  std::memcpy(bytes.data() + first + same[1] * 76 + 32, &two_thirds, 4);
  br::Map m;
  CHECK_MSG(br::read_bsp(bytes, &m, &error), error);
  const std::string name = name_of(same[0]);
  int thirds = 0, twos = 0, whole = 0;
  for (const br::Surface& f : m.surfaces) {
    const bool is_third = std::fabs(f.alpha - 1.0f / 3) < 1e-6f;
    const bool is_two = std::fabs(f.alpha - 2.0f / 3) < 1e-6f;
    CHECK(is_third || is_two || f.alpha == 1.0f);
    if (m.textures[f.texture].name != name) {
      CHECK(f.alpha == 1.0f);
      continue;
    }
    thirds += is_third ? 1 : 0;
    twos += is_two ? 1 : 0;
    whole += f.alpha == 1.0f ? 1 : 0;
  }
  CHECK(thirds > 0 && twos > 0 && whole > 0);
}

TEST(a_box_finds_its_leaves_and_an_eye_its_seen_clusters) {
  for (br::Family f : kFamilies) {
    const br::Map m = read(f);
    if (m.clusters < 7) continue;  // a family the fixture writes without visibility
    uint32_t leaves[16];
    // Inside the hall: one leaf, the hall's (cluster 0).
    const float lo[3] = {100, 100, 10}, hi[3] = {140, 140, 60};
    CHECK(br::box_leaves(m, lo, hi, leaves, 16) == 1);
    CHECK(m.leaves[leaves[0]].cluster == 0);
    // Across the east doorway: the hall, the door and the side room (and the walls between).
    const float lo2[3] = {500, 180, 10}, hi2[3] = {560, 200, 60};
    const uint32_t n = br::box_leaves(m, lo2, hi2, leaves, 16);
    bool hall = false, door = false, side = false;
    for (uint32_t i = 0; i < n && i < 16; i++) {
      hall = hall || m.leaves[leaves[i]].cluster == 0;
      door = door || m.leaves[leaves[i]].cluster == 1;
      side = side || m.leaves[leaves[i]].cluster == 2;
    }
    CHECK(hall && door && side);
    // Too few places: the count says how many there were.
    CHECK(br::box_leaves(m, lo2, hi2, leaves, 1) == n);
    // The hall's eye sees the side room and not the vault; the vault's sees the corridor.
    std::vector<uint8_t> seen;
    const float eye[3] = {256, 192, 64};
    br::clusters_seen_from(m, eye, 8, seen);
    CHECK(seen.size() == m.row_bytes);
    CHECK((seen[0] & (1u << 2)) != 0);
    CHECK((seen[0] & (1u << 6)) == 0);
    const float vault[3] = {544, 672, 64};
    br::clusters_seen_from(m, vault, 8, seen);
    CHECK((seen[0] & (1u << 4)) != 0);
    CHECK((seen[0] & (1u << 0)) == 0);
    // Outside every room: everything.
    const float out[3] = {-500, -500, -500};
    br::clusters_seen_from(m, out, 8, seen);
    CHECK(seen[0] == 0xFF);
  }
}

TEST(an_entity_key_is_found_in_any_case_when_asked_an_exact_one_first) {
  br::Entity e;
  e.pairs = {{"Team", "pair"}, {"targetname", "a"}, {"TARGETNAME", "b"}};
  CHECK(e.get("team").empty());
  CHECK(e.get_any_case("team") == "pair");
  CHECK(e.get_any_case("targetname") == "a");
  CHECK(e.get_any_case("wait").empty());
}
