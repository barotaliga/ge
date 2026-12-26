// kits/brush/light_sources.hpp: textures told apart as lamps (a bright glow), accents (a dim,
// coloured one) or neither; a map's lights sorted into lamps (a fixture, or at a lamp face's
// fitting), lights handed to the nearest lamp, sky or glowing pool they see within their reach,
// and fills; a wall between keeps a source from a light; the bright details' own lights; and the
// bake's lights placed where the sorting puts them.
//
// ge:summary Test: a map's lights sorted by the sources the player sees; lamp and accent textures
// ge:keywords test light-sources sort_lights glow_of palette_glows accent_lights fill-light handed
// ge:keywords sourced_bake_lights lamp-texture accent sky-light living_lamps sky-dome
// ge:skill brush
#include "brush/light_sources.hpp"

#include <cmath>
#include <string>
#include <vector>

#include "brush/living_lamps.hpp"
#include "check.hpp"

using namespace ge::brush;

namespace {

// A flat four-cornered face (file units, z up) of `texture` looking along `n`.
void quad(Map& m, uint32_t texture, SurfaceKind kind, const float c[4][3], const float n[3]) {
  Surface s;
  s.texture = texture;
  s.kind = kind;
  s.first = uint32_t(m.indices.size());
  const auto base = uint32_t(m.vertices.size());
  for (int i = 0; i < 4; ++i) {
    Vertex v;
    for (int k = 0; k < 3; ++k) {
      v.pos[k] = c[i][k];
      v.nrm[k] = n[k];
    }
    m.vertices.push_back(v);
  }
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.indices.push_back(base + i);
  s.count = 6;
  m.surfaces.push_back(s);
}

// A room: a lamp on the ceiling over the origin, a red button on a wall, a sky window over the
// far side, and a wall at x 500 between the two.
Map room() {
  Map m;
  m.textures.resize(4);
  m.textures[0].name = "tlight";
  m.textures[1].name = "button";
  m.textures[2].name = "sky1";
  m.textures[2].sky = true;
  m.textures[3].name = "wall";
  const float down[3] = {0, 0, -1};
  const float lamp[4][3] = {{0, 0, 200}, {64, 0, 200}, {64, 64, 200}, {0, 64, 200}};
  quad(m, 0, SurfaceKind::planar, lamp, down);
  const float east[3] = {1, 0, 0};
  const float button[4][3] = {{-200, 0, 40}, {-200, 16, 40}, {-200, 16, 56}, {-200, 0, 56}};
  quad(m, 1, SurfaceKind::planar, button, east);
  const float sky[4][3] = {{600, -100, 300}, {800, -100, 300}, {800, 100, 300}, {600, 100, 300}};
  quad(m, 2, SurfaceKind::sky, sky, down);
  const float west[3] = {-1, 0, 0};
  const float wall[4][3] = {
      {500, -1000, -1000}, {500, 1000, -1000}, {500, 1000, 1000}, {500, -1000, 1000}};
  quad(m, 3, SurfaceKind::planar, wall, west);
  return m;
}

std::vector<TextureGlow> room_glows() {
  std::vector<TextureGlow> g(4);
  g[0].share = 0.2;
  for (double& c : g[0].colour) c = 0.9;  // a white tube
  g[1].share = 0.1;
  g[1].colour[0] = 0.4;  // a red button
  return g;
}

LightAt at(float x, float y, float z, double reach, bool fixture = false) {
  LightAt l;
  const float f[3] = {x, y, z};
  to_engine(f, l.pos);
  l.reach = reach;
  l.fixture = fixture;
  return l;
}

}  // namespace

TEST(glow_of_tells_lamps_from_accents) {
  Map m = room();
  const std::vector<TextureGlow> g = room_glows();
  CHECK(glow_of(m.textures[0], g[0]) == Glow::lamp);
  CHECK(glow_of(m.textures[1], g[1]) == Glow::accent);
  CHECK(glow_of(m.textures[2], g[0]) == Glow::none);  // the sky is its own source
  CHECK(glow_of(m.textures[3], g[3]) == Glow::none);
  TextureGlow few = g[0];
  few.share = kGlowLeast / 2;
  CHECK(glow_of(m.textures[3], few) == Glow::none);
  // A family's light panel is a lamp whatever its texels.
  m.textures[3].lamp = 300;
  CHECK(glow_of(m.textures[3], {}) == Glow::lamp);
}

TEST(palette_glows_reads_the_fullbright_texels) {
  Map m;
  m.textures.resize(1);
  m.textures[0].indexed = {0, 0, 250, 250};
  std::vector<uint8_t> palette(768, 0);
  palette[size_t(250) * 3] = 255;  // index 250: pure red
  const std::vector<TextureGlow> g = palette_glows(m, palette, 224);
  CHECK(g.size() == 1);
  CHECK(g[0].share == 0.5);
  CHECK(std::fabs(g[0].colour[0] - 1) < 1e-12 && g[0].colour[1] == 0);
  // No fullbright range: nothing glows.
  CHECK(palette_glows(m, palette, 256)[0].share == 0);
}

TEST(sort_lights_finds_lamps_hands_fills_and_keeps_the_rest) {
  const Map m = room();
  const std::vector<LightAt> lights = {
      at(-150, 32, 150, 7.5, true),  // a flame: a lamp where it is
      at(-30, 32, 190, 7.5),         // just off the lamp's edge: its fitting
      at(32, 32, 50, 7.5),           // the room under the lamp: handed to it
      at(700, 0, 50, 7.5),           // past the wall: the sky window is its nearest
      at(700, 0, 50, 2.0),           // the same, reaching too short: a fill
  };
  const std::vector<SourcedLight> s = sort_lights(m, lights, room_glows());
  CHECK(s.size() == 5);
  CHECK(s[0].kind == LightSource::lamp && !s[0].handed);
  CHECK(s[1].kind == LightSource::lamp && !s[1].handed);
  for (int k = 0; k < 3; ++k) CHECK(s[1].at[k] == lights[1].pos[k]);
  CHECK(s[2].kind == LightSource::lamp && s[2].handed);
  // Moved straight up to the lamp, kOutM under it.
  CHECK(std::fabs(s[2].at[1] - (200 * kUnitM - kOutM)) < 1e-9);
  CHECK(std::fabs(s[2].at[0] - lights[2].pos[0]) < 1e-9);
  CHECK(s[3].kind == LightSource::sky && s[3].handed);
  CHECK(std::fabs(s[3].at[1] - (300 * kUnitM - kOutM)) < 1e-9);
  CHECK(s[4].kind == LightSource::fill && !s[4].handed);
  for (int k = 0; k < 3; ++k) CHECK(s[4].at[k] == lights[4].pos[k]);
}

// A lamp let into a ceiling: its light shines from the niche's mouth, where the ceiling round it is
// lit too; the same lamp in an open ceiling, or in one wide enough to stand in, stays by its face.
TEST(sort_lights_brings_a_recessed_lamp_out_to_its_niches_mouth) {
  const auto recessed = [](float half, float deep) {
    Map m = room();
    const float x0 = 32 - half, x1 = 32 + half, y0 = 32 - half, y1 = 32 + half;
    const float top = 200, low = 200 - deep;
    const float sides[4][4][3] = {
        {{x0, y0, low}, {x0, y1, low}, {x0, y1, top}, {x0, y0, top}},
        {{x1, y0, low}, {x1, y1, low}, {x1, y1, top}, {x1, y0, top}},
        {{x0, y0, low}, {x1, y0, low}, {x1, y0, top}, {x0, y0, top}},
        {{x0, y1, low}, {x1, y1, low}, {x1, y1, top}, {x0, y1, top}},
    };
    const float in[4][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
    for (int i = 0; i < 4; ++i) quad(m, 3, SurfaceKind::planar, sides[i], in[i]);
    return m;
  };
  const std::vector<LightAt> lights = {at(32, 32, 50, 7.5)};
  const auto height = [&lights](const Map& m) {
    const SourcedLight s = sort_lights(m, lights, room_glows())[0];
    CHECK(s.kind == LightSource::lamp && s.handed);
    return s.at[1] / kUnitM;
  };
  const double by_face = 200 - kOutM / kUnitM;
  const double mouth = 200 - 20;
  const double out = height(recessed(12, 20));
  CHECK(out < mouth && out > mouth - 2 * kOutM / kUnitM);
  CHECK(std::fabs(height(recessed(60, 20)) - by_face) < 1e-6);
  CHECK(std::fabs(height(room()) - by_face) < 1e-6);
}

// The map's own light in front of a lamp let into the ceiling shines from the hole's mouth, so the
// hole's sides keep it off the ceiling round it; before a lamp in an open ceiling it stays, and so
// does a flame. What is handed to such a lamp shines from there too.
TEST(sort_lights_moves_a_fitting_to_its_lamps_mouth) {
  Map sunk = room();
  const float a = 18, b = 46, deep = 180, top = 200;
  const float sides[4][4][3] = {
      {{a, a, deep}, {a, b, deep}, {a, b, top}, {a, a, top}},
      {{b, a, deep}, {b, b, deep}, {b, b, top}, {b, a, top}},
      {{a, a, deep}, {b, a, deep}, {b, a, top}, {a, a, top}},
      {{a, b, deep}, {b, b, deep}, {b, b, top}, {a, b, top}},
  };
  const float in[4][3] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
  for (int i = 0; i < 4; ++i) quad(sunk, 3, SurfaceKind::planar, sides[i], in[i]);
  const std::vector<LightAt> lights = {at(30, 34, 170, 7.5)};
  const SourcedLight s = sort_lights(sunk, lights, room_glows())[0];
  CHECK(s.kind == LightSource::lamp && !s.handed);
  CHECK(s.at[1] / kUnitM > deep - 1e-6 && s.at[1] / kUnitM < deep + 1);
  CHECK(std::fabs(s.at[0] / kUnitM - 32) < 1e-6);
  const auto stays = [](const Map& m, const LightAt& l) {
    const SourcedLight o = sort_lights(m, std::vector<LightAt>{l}, room_glows())[0];
    for (int k = 0; k < 3; ++k) CHECK(o.at[k] == l.pos[k]);
  };
  stays(room(), lights[0]);
  stays(sunk, at(30, 34, 170, 7.5, true));
}

TEST(sort_lights_sees_no_source_through_a_wall) {
  const Map m = room();
  // Past the wall with the lamp in reach and no sky (the window taken out): a fill.
  Map no_sky = m;
  no_sky.surfaces.erase(no_sky.surfaces.begin() + 2);
  const std::vector<LightAt> lights = {at(520, 32, 150, 20)};
  CHECK(sort_lights(no_sky, lights, room_glows())[0].kind == LightSource::fill);
  // Without the wall it sees the lamp.
  Map open = no_sky;
  open.surfaces.pop_back();
  CHECK(sort_lights(open, lights, room_glows())[0].kind == LightSource::lamp);
}

TEST(an_aimed_light_is_never_moved) {
  const Map m = room();
  std::vector<LightAt> lights = {at(32, 32, 50, 7.5), at(-30, 32, 190, 7.5)};
  for (LightAt& l : lights) l.aimed = true;
  const std::vector<SourcedLight> s = sort_lights(m, lights, room_glows());
  CHECK(s[0].kind == LightSource::fill && !s[0].handed);
  CHECK(s[1].kind == LightSource::lamp && !s[1].handed);
  for (size_t i = 0; i < 2; ++i)
    for (int k = 0; k < 3; ++k) CHECK(s[i].at[k] == lights[i].pos[k]);
}

TEST(accent_lights_glow_in_their_colour_off_the_face) {
  const Map m = room();
  const std::vector<AccentLight> a = accent_lights(m, room_glows());
  CHECK(a.size() == 1);
  CHECK(a[0].texture == 1);
  // Red, at kAccentLevel's luminance, kOutM out from the wall.
  CHECK(a[0].colour[0] > 0 && a[0].colour[1] == 0 && a[0].colour[2] == 0);
  CHECK(std::fabs(0.2126 * a[0].colour[0] - kAccentLevel) < 1e-12);
  CHECK(std::fabs(a[0].pos[0] - (-200 * kUnitM + kOutM)) < 1e-9);
  CHECK(a[0].radius >= kAccentLeastM && a[0].radius <= kAccentMostM);
}

TEST(sourced_bake_lights_shine_from_their_sources) {
  Map m = room();
  Entity e;
  e.pairs = {{"classname", "light"}, {"origin", "32 32 50"}, {"light", "300"}};
  m.entities.push_back(e);
  Entity f;
  f.pairs = {{"classname", "light"}, {"origin", "-900 0 0"}, {"light", "100"}};
  m.entities.push_back(f);
  const std::vector<ge::bake::Light> b = sourced_bake_lights(m, room_glows());
  CHECK(b.size() == 2);
  CHECK(std::fabs(b[0].pos[1] - (200 * kUnitM - kOutM)) < 1e-9);
  CHECK(b[0].radius < kFillSoftM);
  // Nothing in its reach: it stays, softened.
  CHECK(b[1].radius == kFillSoftM);
}

TEST(a_light_of_the_sky_is_as_wide_as_the_sky_round_it) {
  Map m = room();
  Entity e;
  e.pairs = {{"classname", "light"}, {"origin", "700 0 200"}, {"light", "300"}};
  m.entities.push_back(e);
  std::vector<LightSource> kinds;
  const std::vector<ge::bake::Light> was = sourced_bake_lights(m, room_glows(), 1, &kinds);
  CHECK(kinds.size() == 1 && kinds[0] == LightSource::sky);
  std::vector<ge::bake::Light> now = was;
  widen_sky_lights(m, kinds, now);
  CHECK(now[0].pos[1] == was[0].pos[1]);
  CHECK(now[0].radius > 2 && now[0].radius <= kSkyWideM);
  // Beside the sky its light no longer peaks; where a room meets it, it is what it was.
  const auto falls = [](const ge::bake::Light& l, double d) {
    const double near = std::max(l.radius, l.core);
    return l.colour[0] / (d * d + near * near);
  };
  CHECK(falls(now[0], 0.5) < falls(was[0], 0.5));
  CHECK(std::fabs(falls(now[0], kSkyMeetsM) / falls(was[0], kSkyMeetsM) - 1) < 1e-9);
  // A lamp's is left as small as it is.
  now = was;
  kinds[0] = LightSource::lamp;
  widen_sky_lights(m, kinds, now);
  CHECK(now[0].radius == was[0].radius);
}

TEST(fold_source_gain_carries_the_sourced_bakes_brightness_over_the_plain_one) {
  // A row of 9 luxels, all covered but the last, the plain bake even: the sourced bake twice as
  // bright on all of them reads an octave up; half as bright, an octave down.
  const float one[3] = {1, 1, 1}, two[3] = {2, 2, 2}, half[3] = {0.5f, 0.5f, 0.5f};
  Rebaked plain;
  plain.width = 9;
  plain.height = 1;
  plain.lm = {0.5f, 0.5f};
  plain.rgb9e5.assign(9, pack_rgb9e5(one));
  plain.dir.clear();
  for (int i = 0; i < 9; ++i) plain.dir.insert(plain.dir.end(), {128, 128, 255, 255});
  plain.dir[8 * 4 + 3] = 0;  // uncovered
  Rebaked up = plain, down = plain;
  up.rgb9e5.assign(9, pack_rgb9e5(two));
  down.rgb9e5.assign(9, pack_rgb9e5(half));
  CHECK(fold_source_gain(&up, plain));
  CHECK(fold_source_gain(&down, plain));
  CHECK(std::abs(int(up.dir[4 * 4 + 3]) - (128 + 32)) <= 1);    // twice as bright: an octave up
  CHECK(std::abs(int(down.dir[4 * 4 + 3]) - (128 - 32)) <= 1);  // half: an octave down
  CHECK(up.dir[8 * 4 + 3] == 128);                              // uncovered: unchanged
  // Another layout: refused, untouched.
  Rebaked other = plain;
  other.lm = {0.25f, 0.5f};
  const std::vector<uint8_t> before = other.dir;
  CHECK(!fold_source_gain(&other, plain));
  CHECK(other.dir == before);
}

TEST(fold_source_gain_smooths_the_bakes_grain_and_keeps_the_plain_lights_edges) {
  // Niclas, 2026-12-17 (e1m1's lift shaft): blotches of light and shade. The sourced bake's
  // luxels alternate twice and half the plain's (a bake's grain): gathered over the luxels round
  // each, the gain stays near none. Where the plain bake itself steps (a shadow's edge: 1 to 1/8),
  // a luxel on each side keeps its own side's ratio.
  const float one[3] = {1, 1, 1}, two[3] = {2, 2, 2}, half[3] = {0.5f, 0.5f, 0.5f};
  const float dark[3] = {0.125f, 0.125f, 0.125f}, dark3[3] = {0.375f, 0.375f, 0.375f};
  Rebaked plain;
  plain.width = 16;
  plain.height = 1;
  plain.lm = {0.5f, 0.5f};
  plain.rgb9e5.assign(16, pack_rgb9e5(one));
  for (int i = 0; i < 16; ++i) plain.dir.insert(plain.dir.end(), {128, 128, 255, 255});
  Rebaked grain = plain;
  for (int i = 0; i < 16; ++i) grain.rgb9e5[size_t(i)] = pack_rgb9e5(i % 2 == 0 ? two : half);
  CHECK(fold_source_gain(&grain, plain));
  for (int i = 3; i < 13; ++i)
    CHECK_MSG(std::abs(int(grain.dir[size_t(i) * 4 + 3]) - 128) <= 16,
              "luxel " + std::to_string(i) +
                  " kept the grain: " + std::to_string(int(grain.dir[size_t(i) * 4 + 3])));
  Rebaked edge = plain;
  for (int i = 8; i < 16; ++i) {
    plain.rgb9e5[size_t(i)] = pack_rgb9e5(dark);
    edge.rgb9e5[size_t(i)] = pack_rgb9e5(dark3);  // three times the plain's in the shadow
  }
  for (int i = 0; i < 8; ++i) edge.rgb9e5[size_t(i)] = pack_rgb9e5(one);  // unchanged in the light
  CHECK(fold_source_gain(&edge, plain));
  CHECK(std::abs(int(edge.dir[7 * 4 + 3]) - 128) <= 12);  // the lit side: near none
  CHECK(int(edge.dir[8 * 4 + 3]) > 128 + 32);             // the shadow's side: well up
}

TEST(under_a_sky_that_lights_no_lamp_stands_in_for_it) {
  Map m = room();
  Entity e;
  e.pairs = {{"classname", "light"}, {"origin", "700 0 200"}, {"light", "300"}};
  m.entities.push_back(e);
  e.pairs = {{"classname", "light"}, {"origin", "32 32 150"}, {"light", "200"}};
  m.entities.push_back(e);
  e.pairs = {{"classname", "light"}, {"origin", "700 0 200"}, {"light", "300"}, {"style", "2"}};
  m.entities.push_back(e);
  const std::vector<std::array<float, 3>> albedo(m.textures.size(), {0.5f, 0.5f, 0.5f});
  const LivingInput was = living_lamps(m, albedo, room_glows());
  ge::bake::SkyDome dome;
  for (auto& piece : dome.light) piece = {1, 1, 1};
  const LivingInput now = living_lamps(m, albedo, room_glows(), nullptr, dome);
  CHECK(!was.dome.has_value() && now.dome.has_value());
  // The lamp under the sky goes; the room's stays, and so does one that flickers.
  CHECK(now.light.lights.size() + 1 == was.light.lights.size());
  CHECK(now.style.size() == now.light.lights.size());
  CHECK(was.style.size() == 3 && now.style[0] == 0 && now.style[1] == 2);
  CHECK(now.light.lights[0].pos[0] == was.light.lights[1].pos[0]);
  // A map that shows no sky is lit as it was.
  for (Surface& s : m.surfaces)
    if (s.kind == SurfaceKind::sky) s.kind = SurfaceKind::planar;
  m.textures[2].sky = false;
  const LivingInput shut = living_lamps(m, albedo, room_glows(), nullptr, dome);
  CHECK(!shut.dome.has_value());
  CHECK(shut.light.lights.size() == living_lamps(m, albedo, room_glows()).light.lights.size());
}

// A version 47 map whose sky names a sun keeps it under a sky of ours; a version 46 map's goes, and
// so does a version 47 map's sky with none.
TEST(a_version_47_maps_sun_stays_under_our_sky) {
  Map m = room();
  m.family = Family::v46;
  const std::vector<std::array<float, 3>> albedo(m.textures.size(), {0.5f, 0.5f, 0.5f});
  ge::bake::SkyDome dome;
  for (auto& piece : dome.light) piece = {1, 1, 1};
  const auto suns = [&](int version, bool set) {
    m.version = version;
    MaterialLights lights;
    lights.by_texture.resize(m.textures.size());
    lights.by_texture[2].sky = true;
    lights.by_texture[2].strength = 50;
    lights.sun = {set, {1, 0.8f, 0.5f}, set ? 100.f : 0.f, 45, 30};
    const LivingInput in = living_lamps(m, albedo, room_glows(), &lights, dome);
    size_t n = 0;
    for (const ge::bake::Light& l : in.light.lights) n += l.kind == ge::bake::LightKind::sun;
    CHECK(in.dome.has_value() == (n == 0));
    return n;
  };
  CHECK(suns(46, true) == 0);
  CHECK(suns(47, true) == 1);
  CHECK(suns(47, false) == 0);
}
