// Tests: a 46 map as its materials draw it (kits/brush/app/material_scene.hpp). A picture is
// brought down to a power of two, halved by the detail setting and boxed down to one texel;
// stored light is lifted with its hue kept; the wave tables read by dropped fractions; a stage's
// colour rule, coordinate moves and deforms come out as the numbers a vertex shader applies; fog
// covers by the depth looked into it and by the depth under its surface; a sprite's face turns
// to the eye or pivots about its long axis; a sky's polygons mark the box faces they cover; a
// map's surfaces group into runs in drawing order with their fog and sprite faces; a curved
// patch's columns thin by its distance ahead; a run draws what is in sight of it; a model played
// on the GPU is kept once with every frame and its draw's record names the two frames' rows; and
// one script's records hold golden (tests/golden/brush_material_scene.txt; rewrite it with
// GE_GOLDEN_WRITE=1 when a record deliberately changes).
//
// ge:summary Test: the material scene: pictures, lifted light, waves, stage records, fog, sprites
// ge:keywords test sun moon brush material scene picture picmip light wave stage-record fog sprite sky run
// ge:keywords golden patch thin columns distance sight visibility run-drawn v46 morph add_morph
// ge:skill brush testing
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <span>
#include <string>
#include <vector>

#include "brush/app/material_morph_draw.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/patch_mesh.hpp"
#include "check.hpp"
#include "golden.hpp"

namespace {

namespace br = ge::brush;
namespace ba = ge::brush::app;

constexpr const char* kGolden = "tests/golden/brush_material_scene.txt";

bool near(float a, float b, float within = 1e-5f) { return std::fabs(a - b) <= within; }

br::MaterialBook book_of(const std::string& text) {
  const br::ScriptFile file{"scripts/test.shader", text};
  br::MaterialOptions options;
  options.merge_add = false;
  return br::read_materials({&file, 1}, {}, options);
}

const char* kScript = R"(
textures/test/plain
{
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/test/wall.tga
		blendFunc GL_DST_COLOR GL_ZERO
		rgbGen identity
	}
}
textures/test/glow
{
	deformVertexes wave 100 sin 3 2 0.25 0.5
	deformVertexes move 0 0 8 square 0 1 0 1
	deformVertexes bulge 3 4 2
	{
		map textures/test/glow.tga
		blendFunc GL_ONE GL_ONE
		rgbGen wave sawtooth 0.25 0.5 0 1
		tcMod scroll 0.5 -0.25
		tcMod scale 2 4
		tcMod rotate 90
		tcMod turb 0 0.1 0.25 0.5
	}
}
textures/test/flare
{
	deformVertexes autosprite
	{
		map textures/test/flare.tga
		blendFunc GL_ONE GL_ONE
		rgbGen vertex
	}
}
textures/test/beam
{
	deformVertexes autosprite2
	{
		map textures/test/beam.tga
		blendFunc GL_SRC_ALPHA GL_ONE_MINUS_SRC_ALPHA
		rgbGen exactVertex
	}
}
textures/test/mist
{
	surfaceparm fog
	surfaceparm nolightmap
	fogparms ( 1 0.5 0.25 ) 400
}
textures/test/sky
{
	surfaceparm sky
	skyparms - 512 -
	{
		map textures/test/clouds.tga
		tcMod scroll 0.05 0
	}
}
)";

// A picture source that has every file: a 6 × 4 picture of one colour.
bool any_picture(std::string_view, ge::assets::Image* out) {
  out->width = 6;
  out->height = 4;
  out->rgba.assign(size_t{6} * 4 * 4, 200);
  return true;
}

br::Vertex corner(float x, float y, float z, float nx, float ny, float nz) {
  br::Vertex v;
  v.pos[0] = x, v.pos[1] = y, v.pos[2] = z;
  v.nrm[0] = nx, v.nrm[1] = ny, v.nrm[2] = nz;
  return v;
}

// One four-cornered face of `texture` appended to `m`, its corners in order round it.
void add_face(br::Map* m, uint32_t texture, const br::Vertex quad[4], br::SurfaceKind kind,
              int32_t lightmap, int32_t fog, bool turned) {
  br::Surface s;
  s.texture = texture;
  s.first = uint32_t(m->indices.size());
  s.kind = kind;
  s.lightmap = lightmap;
  s.fog = fog;
  s.turned = turned;
  const auto base = uint32_t(m->vertices.size());
  for (int i = 0; i < 4; ++i) {
    m->vertices.push_back(quad[i]);
    const uint8_t rgba[4] = {uint8_t(40 + i * 10), 60, 80, uint8_t(200 + i)};
    m->vertex_rgba.insert(m->vertex_rgba.end(), rgba, rgba + 4);
  }
  for (const uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m->indices.push_back(base + i);
  s.count = 6;
  m->surfaces.push_back(s);
}

// A small 46 map by hand: a lit floor, a glowing panel, a flare, a beam, a hidden face, a model
// lit by its vertices and a sky overhead; the floor and the flare lie in a fog volume.
br::Map hand_map() {
  br::Map m;
  m.family = br::Family::v46;
  m.version = 46;
  for (const char* name :
       {"textures/test/plain", "textures/test/glow", "textures/test/flare", "textures/test/beam",
        "textures/test/hidden", "textures/test/model", "textures/test/sky"}) {
    br::Texture t;
    t.name = name;
    m.textures.push_back(t);
  }
  m.textures[4].flags = 0x80;
  m.lightmaps.push_back({2, 2, 0});
  m.light_rgb = {100, 50, 200, 10, 20, 30, 255, 255, 255, 0, 0, 0};
  const br::Vertex floor[4] = {corner(0, 0, 0, 0, 0, 1), corner(64, 0, 0, 0, 0, 1),
                               corner(64, 64, 0, 0, 0, 1), corner(0, 64, 0, 0, 0, 1)};
  const br::Vertex panel[4] = {corner(0, 64, 0, 0, -1, 0), corner(64, 64, 0, 0, -1, 0),
                               corner(64, 64, 64, 0, -1, 0), corner(0, 64, 64, 0, -1, 0)};
  const br::Vertex flare[4] = {corner(96, 0, 16, 1, 0, 0), corner(96, 16, 16, 1, 0, 0),
                               corner(96, 16, 32, 1, 0, 0), corner(96, 0, 32, 1, 0, 0)};
  const br::Vertex beam[4] = {corner(0, 0, 0, 1, 0, 0), corner(0, 4, 0, 1, 0, 0),
                              corner(0, 4, 100, 1, 0, 0), corner(0, 0, 100, 1, 0, 0)};
  const br::Vertex sky[4] = {corner(-64, -64, 128, 0, 0, -1), corner(64, -64, 128, 0, 0, -1),
                             corner(64, 64, 128, 0, 0, -1), corner(-64, 64, 128, 0, 0, -1)};
  add_face(&m, 1, panel, br::SurfaceKind::planar, 0, -1, false);
  add_face(&m, 0, floor, br::SurfaceKind::planar, 0, 0, false);
  add_face(&m, 2, flare, br::SurfaceKind::planar, -1, 0, true);
  add_face(&m, 3, beam, br::SurfaceKind::planar, -1, -1, true);
  add_face(&m, 4, floor, br::SurfaceKind::planar, 0, -1, false);
  add_face(&m, 5, panel, br::SurfaceKind::mesh, 0, -1, false);
  add_face(&m, 6, sky, br::SurfaceKind::planar, -1, -1, false);
  br::Model world;
  world.surface_count = uint32_t(m.surfaces.size());
  for (int k = 0; k < 3; ++k) world.mins[k] = -64, world.maxs[k] = 128;
  m.models.push_back(world);
  br::Plane top;
  top.n[2] = 1;
  top.d = 32;
  m.planes.push_back(top);
  br::Fog fog;
  fog.material = "textures/test/mist";
  fog.plane = 0;
  m.fogs.push_back(fog);
  return m;
}

TEST(a_model_played_on_the_gpu_is_kept_once_and_its_record_names_its_frames) {
  ba::MorphStore store;
  const int key_a = 0, key_b = 0;
  // Two vertices, two frames: places then directions, three a vertex a frame.
  const float st[] = {0, 0, 1, 1};
  const uint32_t tri[] = {0, 1, 1};
  const float places[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};
  const float dirs[] = {0, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, -1};
  CHECK(ba::add_morph(store, &key_a, st, tri, places, dirs, 2, 2) == 0);
  CHECK(ba::add_morph(store, &key_b, st, tri, places, dirs, 2, 2) == 1);
  CHECK(ba::morph_of(store, &key_a) == 0 && ba::morph_of(store, &key_b) == 1);
  const uint32_t beyond[] = {0, 2, 1};  // an index past its vertices is refused
  CHECK(ba::add_morph(store, nullptr, st, beyond, places, dirs, 2, 2) == -1);
  CHECK(store.frames.size() == size_t{2} * 2 * 2 * 6);
  // The second surface's frame 1, vertex 0: place, then direction.
  const ba::SceneMorph& m = store.surfaces[1];
  CHECK(m.first_vertex == 2 && m.first_frame == 4 && m.first_index == 3);
  CHECK(store.frames[size_t{m.first_frame + 2} * 6] == 7 &&
        store.frames[size_t{m.first_frame + 2} * 6 + 3] == 1);
  ba::EntityLight light;
  light.ambient_bytes[0] = 9;
  const ba::StageMorph blended = ba::stage_morph(store, {1, 0, 1, 0.25f}, light);
  // The vertex the draw sees is its index plus the surface's first vertex: plus the offset, its
  // row.
  CHECK(blended.offsets[0] + m.first_vertex == m.first_frame);
  CHECK(blended.offsets[1] + m.first_vertex == m.first_frame + m.vertex_count);
  CHECK(blended.offsets[3] == 2 && blended.ambient_bytes[0] == 9);
  float back = 0;
  std::memcpy(&back, &blended.offsets[2], sizeof back);
  CHECK(back == 0.25f);
  CHECK(ba::stage_morph(store, {1, 1, 1, 0.25f}, light).offsets[3] == 1);  // one frame alone
  CHECK(ba::stage_morph(store, {1, 5, 0, 0.5f}, light).offsets[3] == 1);   // out of range: frame 0
  CHECK(ba::stage_morph(store, {-1, 0, 0, 0}, light).offsets[3] == 0);     // the mesh's own
}

TEST(a_picture_comes_down_to_a_power_of_two_and_boxes_down_to_one_texel) {
  ge::assets::Image img;
  any_picture("", &img);
  ba::MaterialLook look;
  const ba::ScenePicture detailed = ba::prepare_picture(img, true, true, look);
  // 6 × 4 comes down to 4 × 4, the detail setting halves it, the levels end at 1 × 1.
  CHECK(detailed.width == 2 && detailed.height == 2);
  CHECK(detailed.levels.size() == 2);
  CHECK(detailed.levels[0].size() == size_t{16});
  CHECK(detailed.levels[1].size() == 4);
  for (const auto& level : detailed.levels) {
    for (const uint8_t b : level) CHECK(b == 200);
  }
  const ba::ScenePicture kept = ba::prepare_picture(img, false, false, look);
  CHECK(kept.width == 4 && kept.height == 4);
  CHECK(kept.levels.size() == 1);
  look.picmip = 0;
  CHECK(ba::prepare_picture(img, true, true, look).width == 4);
  look.most_side = 2;
  CHECK(ba::prepare_picture(img, true, true, look).width <= 2);
}

TEST(a_picture_is_brightened_at_its_kept_size_before_its_smaller_levels) {
  // 4 x 1: 16, 64, 128, 200 in each colour, the alpha the same numbers.
  ge::assets::Image img;
  img.width = 4, img.height = 1;
  const uint8_t bright[4] = {30, 88, 150, 212}, plain[4] = {16, 64, 128, 200};
  for (const uint8_t c : plain) img.rgba.insert(img.rgba.end(), 4, c);
  ba::MaterialLook look;
  look.picture_gamma = 1.3f;
  const ba::ScenePicture made = ba::prepare_picture(img, true, false, look);
  CHECK(made.levels.size() == 3);
  if (made.levels.size() != 3) return;
  for (size_t i = 0; i < 4; ++i) {
    for (size_t k = 0; k < 3; ++k) CHECK(made.levels[0][i * 4 + k] == bright[i]);
    CHECK(made.levels[0][i * 4 + 3] == plain[i]);
  }
  // The smaller level averages the brightened texels and is not brightened again.
  CHECK(made.levels[1][0] == (30 + 88) / 2 && made.levels[1][3] == (16 + 64) / 2);
  // Without smaller levels it is left, unless it had to be shrunk.
  CHECK(ba::prepare_picture(img, false, false, look).levels[0] == img.rgba);
  look.most_side = 2;
  const ba::ScenePicture shrunk = ba::prepare_picture(img, false, false, look);
  CHECK(shrunk.width == 2 && shrunk.levels[0][0] > (16 + 64) / 2);
  CHECK(shrunk.levels[0][3] == (16 + 64) / 2);
  // At 1 every byte stays; past the ends the setting is held.
  look = {};
  CHECK(ba::prepare_picture(img, true, false, look).levels[0] == img.rgba);
  look.picture_gamma = 9;
  const ba::ScenePicture most = ba::prepare_picture(img, true, false, look);
  look.picture_gamma = 3;
  CHECK(most.levels == ba::prepare_picture(img, true, false, look).levels);
}

TEST(stored_light_is_lifted_with_its_hue_kept) {
  const uint8_t dim[3] = {10, 20, 30}, bright[3] = {100, 50, 200};
  uint8_t out[3];
  ba::lift_light(dim, 1, out);
  CHECK(out[0] == 20 && out[1] == 40 && out[2] == 60);
  // 200 100 400: past 255, so all three come down together.
  ba::lift_light(bright, 1, out);
  CHECK(out[0] == 127 && out[1] == 63 && out[2] == 255);
  ba::lift_light(bright, 0, out);
  CHECK(out[0] == 100 && out[1] == 50 && out[2] == 200);
}

// r_colored_lights 0: a light grey at its brightest channel's level, bytes and floats alike.
TEST(grey_light_keeps_the_brightest_channel) {
  uint8_t bytes[3] = {100, 50, 200};
  ba::grey_light(bytes);
  CHECK(bytes[0] == 200 && bytes[1] == 200 && bytes[2] == 200);
  float floats[3] = {0.2f, 0.9f, 0.1f};
  ba::grey_light(floats);
  CHECK(floats[0] == 0.9f && floats[1] == 0.9f && floats[2] == 0.9f);
}

TEST(a_wave_reads_its_table_by_a_dropped_fraction) {
  CHECK(ba::sine_step(0) == 0.0f);
  CHECK(near(ba::sine_step(1023), 0.0f));  // the last step closes the circle
  CHECK(near(ba::sine_step(256), std::sin(256.0f * 6.2831853f / 1023.0f)));
  CHECK(ba::sine_step(1024) == ba::sine_step(0));
  br::Wave square{br::Cycle::square, 1, 2, 0, 1};
  CHECK(ba::wave_value(square, 0.25f) == 3.0f);
  CHECK(ba::wave_value(square, 0.75f) == -1.0f);
  br::Wave saw{br::Cycle::saw, 0, 1, 0, 1};
  CHECK(ba::wave_value(saw, 0.5f) == 0.5f);
  CHECK(ba::wave_value(saw, 1.5f) == 0.5f);
  br::Wave falling{br::Cycle::inverse_saw, 0, 1, 0, 1};
  CHECK(ba::wave_value(falling, 0.25f) == 0.75f);
  br::Wave triangle{br::Cycle::triangle, 0, 1, 0, 1};
  CHECK(ba::wave_value(triangle, 0.125f) == 0.5f);
  CHECK(ba::wave_value(triangle, 0.75f) == -1.0f);
  br::Wave noise{br::Cycle::noise, 0.5f, 1, 0, 1};
  CHECK(ba::wave_value(noise, 0.3f) == 0.5f);
}

TEST(a_stage_becomes_the_numbers_a_vertex_shader_applies) {
  const br::MaterialBook book = book_of(kScript);
  const ba::MaterialLook look;
  const br::Material* plain = book.find("textures/test/plain");
  CHECK(plain != nullptr && !plain->refused());
  if (plain == nullptr) return;
  // Two stages that multiply are one draw: the wall at full white, the lightmap its second layer.
  CHECK(plain->drawn() == 1);
  const ba::StageRecord light = ba::fill_stage(*plain, 0, 0, look);
  CHECK(light.add[0] == 255 && light.sign[0] == 0 && light.add[3] == 255);
  CHECK(light.combine == uint32_t(br::Combine::modulate));
  CHECK(light.layers[0].coords == 1 && light.layers[1].coords == 2);

  const br::Material* glow = book.find("textures/test/glow");
  CHECK(glow != nullptr && !glow->refused());
  if (glow == nullptr) return;
  const ba::StageRecord at = ba::fill_stage(*glow, 0, 0.5f, look);
  // The saw is half way: 0.25 + 0.5 · 0.5, at the light scale, as a byte.
  CHECK(at.add[0] == float(int(255.0f * 0.5f * 0.5f)));
  CHECK(at.add[3] == 255);
  // Scroll: speed times time, its whole turns dropped toward minus infinity.
  CHECK(at.layers[0].moves[0].kind == 1);
  CHECK(near(at.layers[0].moves[0].shift[0], 0.25f));
  CHECK(near(at.layers[0].moves[0].shift[1], 0.875f));
  CHECK(at.layers[0].moves[1].m[0] == 2 && at.layers[0].moves[1].m[3] == 4);
  // Rotate: an eighth of a turn back, about the middle.
  const ba::StageMove& turn = at.layers[0].moves[2];
  CHECK(near(turn.m[0], std::cos(0.785398f), 0.01f) &&
        near(turn.m[1], -std::sin(0.785398f), 0.01f));
  CHECK(at.layers[0].moves[3].kind == 2);
  CHECK(near(at.layers[0].moves[3].m[0], 0.1f) && near(at.layers[0].moves[3].m[1], 0.5f));
  // The deforms: a wave along the normal, a move (the square wave is down: 8 units), a bulge.
  CHECK(at.deforms[0].kind == 1 && at.deforms[0].cycle == uint32_t(br::Cycle::sine));
  CHECK(at.deforms[0].v[0] == 3 && at.deforms[0].v[1] == 2 && at.deforms[0].v[2] == 0.25f);
  CHECK(near(at.deforms[0].v[3], 0.01f) && near(at.deforms[0].turn, 0.25f));
  CHECK(at.deforms[1].kind == 2 && at.deforms[1].v[2] == -8);
  CHECK(at.deforms[2].kind == 3 && at.deforms[2].v[0] == 3 && at.deforms[2].v[1] == 4);
  CHECK(at.deforms[2].v[2] == 1);
  // A stage past the last is nothing.
  const ba::StageRecord none = ba::fill_stage(*glow, 7, 0, look);
  CHECK(none.layers[0].coords == 0 && none.deforms[0].kind == 0);
}

TEST(a_deform_of_the_normals_leans_them_and_moves_no_vertex) {
  const br::MaterialBook book = book_of(R"(textures/test/cloth
{
	deformVertexes normal 0.2 0.5
	{
		map textures/test/shine.tga
		tcGen environment
	}
}
)");
  const br::Material* cloth = book.find("textures/test/cloth");
  CHECK(cloth != nullptr && !cloth->refused());
  if (cloth == nullptr) return;
  // The lean and how far it has drifted: the frequency times the clock.
  const ba::StageRecord at = ba::fill_stage(*cloth, 0, 3, ba::MaterialLook{});
  CHECK(at.deforms[0].kind == 4 && at.deforms[0].v[0] == 0.2f && at.deforms[0].v[1] == 1.5f);
  CHECK(at.deforms[1].kind == 0);
}

TEST(flames_that_lick_upward_are_told_which_way_the_fire_rises) {
  br::Material m;
  br::Deform d;
  d.kind = br::DeformKind::wave;
  d.along_rise = 1;
  d.wave = {.cycle = br::Cycle::sine, .amplitude = 10, .frequency = 0.5f};
  m.deforms = {d};
  m.stages.emplace_back().active = true;
  // The map's own: straight up. An entity's: its fire's own way.
  const ba::StageRecord wall = ba::fill_stage(m, 0, 1, ba::MaterialLook{});
  CHECK(wall.deforms[0].kind == 5 && wall.deforms[0].down == 0 && wall.deforms[0].turn == 0.5f);
  CHECK(wall.rise[0] == 0 && wall.rise[1] == 0 && wall.rise[2] == 1);
  const ba::StageEntity runs{.rise = {0.6f, 0, 0.8f}};
  const ba::StageRecord man = ba::fill_stage(m, 0, 1, ba::MaterialLook{}, nullptr, &runs);
  CHECK(man.rise[0] == 0.6f && man.rise[2] == 0.8f);
  m.deforms[0].along_rise = -1;
  CHECK(ba::fill_stage(m, 0, 1, ba::MaterialLook{}).deforms[0].down == 1);
}

TEST(fog_covers_by_the_depth_looked_into_it) {
  CHECK(ba::fog_factor(1.0f / 512, 31.0f / 32) == 0);
  CHECK(ba::fog_factor(0, 1) == 0);
  CHECK(ba::fog_factor(1, 1) == 1);
  CHECK(ba::fog_factor(1, 1.0f / 64) == 0);  // over the fog's surface: none
  // A quarter of the way to opaque: the square root of a quarter, a step under.
  const float quarter = ba::fog_factor(0.25f / 8 + 1.0f / 512, 1);
  CHECK(near(quarter, std::sqrt(63.0f / 255.0f)));
  // Half way under the surface along the sight line halves the depth.
  CHECK(ba::fog_factor(0.5f / 8 + 1.0f / 512, 16.0f / 32) == quarter);

  ba::SceneFog fog;
  fog.scale = 1.0f / (400.0f * 8.0f);
  const float eye[3] = {10, 20, 30}, forward[3] = {1, 0, 0};
  const ba::StageFog inside = ba::fog_on_frame(fog, eye, forward);
  CHECK(inside.outside == 0 && inside.eye_depth == 1);
  // A point 400 units ahead is at the fog's full depth.
  const float s = 410 * inside.distance[0] + inside.distance[3];
  CHECK(near(s, 1.0f / 8 + 1.0f / 512));
  CHECK(ba::fog_factor(s, 31.0f / 32) == 1);

  // Fog under z 32: an eye above it is outside, one below inside.
  fog.has_surface = true;
  fog.surface[2] = -1;
  fog.surface[3] = 32;
  const float above[3] = {0, 0, 100}, below[3] = {0, 0, 0};
  const ba::StageFog from_above = ba::fog_on_frame(fog, above, forward);
  CHECK(from_above.outside == 1 && from_above.eye_depth == -68);
  const ba::StageFog from_below = ba::fog_on_frame(fog, below, forward);
  CHECK(from_below.outside == 0 && from_below.eye_depth == 32);
}

TEST(a_placed_model_keeps_its_own_space) {
  // A door 100 units along x, turned a quarter round z: its own x points along the map's y.
  ba::ScenePlace door;
  door.origin[0] = 100;
  const float turned[3][3] = {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}};
  std::memcpy(door.axis, turned, sizeof(turned));
  const float eye[3] = {100, 50, 8};
  ba::StageRecord r;
  ba::place_record(eye, &door, &r);
  // The model's point (10, 0, 0) lands at the map's (100, 10, 0).
  const float point[4] = {10, 0, 0, 1};
  float at[3];
  for (int row = 0; row < 3; ++row) {
    at[row] = 0;
    for (int k = 0; k < 4; ++k) at[row] += r.place[row][k] * point[k];
  }
  CHECK(at[0] == 100 && at[1] == 10 && at[2] == 0);
  // The eye, 50 along the map's y from the door, is 50 along the door's own x.
  CHECK(r.eye[0] == 50 && r.eye[1] == 0 && r.eye[2] == 8 && r.eye[3] == 1);

  // The world's record is the identity and the eye where it stands.
  ba::StageRecord w;
  ba::place_record(eye, nullptr, &w);
  CHECK(w.place[0][0] == 1 && w.place[1][1] == 1 && w.place[2][2] == 1 && w.place[0][3] == 0);
  CHECK(w.eye[0] == 100 && w.eye[1] == 50 && w.eye[2] == 8);

  // Fog measures the door's vertices where they stand in the map: the same point reads the
  // same distance and depth through the placed measure as its map place does through the world's.
  ba::SceneFog fog;
  fog.scale = 1.0f / 3200.0f;
  fog.has_surface = true;
  fog.surface[2] = -1;
  fog.surface[3] = 32;
  const float forward[3] = {0, 1, 0};
  const ba::StageFog placed = ba::fog_on_frame(fog, eye, forward, &door);
  const ba::StageFog plain = ba::fog_on_frame(fog, eye, forward);
  const auto measure = [](const float m[4], const float v[3]) {
    return m[0] * v[0] + m[1] * v[1] + m[2] * v[2] + m[3];
  };
  CHECK(near(measure(placed.distance, point), measure(plain.distance, at), 1e-7f));
  CHECK(near(measure(placed.depth, point), measure(plain.depth, at), 1e-5f));
  CHECK(placed.eye_depth == plain.eye_depth && placed.outside == plain.outside);
}

TEST(the_fogs_own_pass_is_its_colour_through_the_fog_picture) {
  const br::MaterialBook book = book_of(kScript);
  const br::Material* glow = book.find("textures/test/glow");
  CHECK(glow != nullptr);
  if (glow == nullptr) return;
  ba::SceneFog volume;
  volume.colour[0] = 127, volume.colour[1] = 63, volume.colour[2] = 31;
  ba::StageFog fog;
  fog.fade = 3;
  const ba::StageRecord pass = ba::fill_fog_pass(*glow, volume, fog, 0.5f);
  CHECK(pass.add[0] == 127 && pass.add[1] == 63 && pass.add[2] == 31 && pass.add[3] == 255);
  CHECK(pass.sign[0] == 0 && pass.sign[3] == 0);
  CHECK(pass.layers[0].coords == 5 && pass.fog.fade == 0);
  CHECK(pass.deforms[0].kind == 1 && pass.deforms[1].kind == 2);  // where the stages drew
  // A blended stage in fog carries how it fades.
  const ba::MaterialLook look;
  CHECK(ba::fill_stage(*glow, 0, 0, look, &fog).fog.fade == uint32_t(br::FogFade::colour));
  CHECK(ba::fill_stage(*glow, 0, 0, look).fog.fade == 0);
}

TEST(a_map_groups_into_runs_in_drawing_order) {
  const br::Map map = hand_map();
  const br::MaterialBook book = book_of(kScript);
  ba::MaterialScene scene;
  std::string why;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &scene, &why));
  CHECK(scene.hidden_surfaces == 1);
  CHECK(scene.first_lightmap == 3 && scene.pictures.size() > 3);
  CHECK(scene.pictures[ba::kFogPicture].width == 256 &&
        scene.pictures[ba::kFogPicture].height == 32);
  CHECK(scene.pictures[ba::kFogPicture].clamp && !scene.pictures[ba::kFogPicture].mipmaps);
  // The lightmap page lifted: its first luxel is 100 50 200 a bit up, the hue kept.
  const auto& page = scene.pictures[scene.first_lightmap].levels[0];
  CHECK(page[0] == 127 && page[1] == 63 && page[2] == 255 && page[3] == 255);
  // A vertex's colour lifted too, its alpha as stored.
  CHECK(scene.vertices[0].rgba[0] == 80 && scene.vertices[0].rgba[3] == 200);

  // The sky first, then the opaque ones as their textures are first met, then the blended.
  CHECK(scene.runs.size() == 6);
  if (scene.runs.size() != 6) return;
  const auto name = [&](size_t run) {
    return scene.materials[scene.runs[run].material].material.name;
  };
  CHECK(name(0) == "textures/test/sky");
  // A run's place in the order steps when the material's sort or its first-met texture does.
  CHECK(scene.runs[0].order == 0);
  for (size_t r = 1; r < 6; ++r) CHECK(scene.runs[r].order >= scene.runs[r - 1].order);
  CHECK(name(1) == "textures/test/plain");
  CHECK(name(2) == "textures/test/model");
  CHECK(scene.runs[1].lightmap == 0 && scene.runs[1].fog == 0);
  CHECK(scene.runs[2].lightmap == -1);  // a model is lit by its vertices, whatever page it names
  size_t flare = 0, beam = 0;
  for (size_t r = 3; r < 6; ++r) {
    CHECK(scene.materials[scene.runs[r].material].material.sort > br::sort_class::kOpaque);
    if (name(r) == "textures/test/flare") flare = r;
    if (name(r) == "textures/test/beam") beam = r;
  }
  CHECK(flare != 0 && beam != 0);
  CHECK(scene.runs[flare].sprites == 1 && scene.runs[flare].quad_count == 1);
  CHECK(scene.runs[beam].sprites == 2 && scene.runs[beam].quad_count == 1);
  CHECK(scene.runs[1].sprites == 0 && scene.runs[1].quad_count == 0);
  // The beam's face was turned round when read: its corners come back in the file's order.
  const ba::SceneQuad& quad = scene.quads[scene.runs[beam].first_quad];
  CHECK(quad.vertex == 12);
  const uint8_t file_order[6] = {0, 2, 1, 0, 3, 2};
  CHECK(std::memcmp(quad.order, file_order, 6) == 0);

  // The fog: the script's colour at the light scale as bytes, opaque at 400 units, under z 32.
  CHECK(scene.fogs.size() == 1);
  CHECK(scene.fogs[0].colour[0] == 127 && scene.fogs[0].colour[1] == 63);
  CHECK(scene.fogs[0].colour[2] == 31);
  CHECK(near(scene.fogs[0].scale, 1.0f / 3200.0f, 1e-9f));
  CHECK(scene.fogs[0].has_surface && scene.fogs[0].surface[2] == -1 &&
        scene.fogs[0].surface[3] == 32);

  // Another family has no materials.
  br::Map other = map;
  other.family = br::Family::v38;
  CHECK(!ba::build_material_scene(other, book, any_picture, {}, &scene, &why));
  CHECK(why.find("next:") != std::string::npos);
}

TEST(a_material_for_what_is_not_the_map_joins_the_scene) {
  const br::Map map = hand_map();
  const br::MaterialBook book = book_of(std::string(kScript) + R"(
models/test/shell
{
	{
		map textures/test/glow.tga
		blendFunc GL_ONE GL_ONE
		rgbGen entity
		alphaGen oneMinusEntity
	}
}
)");
  ba::MaterialScene scene;
  std::string why;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &scene, &why));
  const size_t materials = scene.materials.size(), pictures = scene.pictures.size();
  const uint32_t scripted = scene.scripted, plain = scene.plain;

  // A name with no script is its picture, lit by the light the map's grid gives the entity.
  const uint32_t skin = ba::add_entity_material(scene, book, any_picture, "models/test/skin.tga");
  CHECK(skin == materials && scene.materials.size() == materials + 1);
  CHECK(scene.pictures.size() == pictures + 1);
  const br::Material lit = scene.materials[skin].material;  // a copy: the scene grows below
  CHECK(lit.stages.size() == 1 && lit.stages[0].colour == br::ColourFrom::diffuse_light);
  CHECK(lit.sort == br::sort_class::kOpaque);
  // Asked for again, with or without its ending, in any case: the same row.
  CHECK(ba::add_entity_material(scene, book, any_picture, "models/test/skin") == skin);
  CHECK(ba::add_entity_material(scene, book, any_picture, "Models/Test/Skin.TGA") == skin);
  CHECK(scene.materials.size() == materials + 1);

  // A name with a script is the script, and a picture the map holds already is not read twice.
  const uint32_t shell = ba::add_entity_material(scene, book, any_picture, "models/test/shell");
  CHECK(shell == skin + 1);
  CHECK(scene.materials[shell].material.name == "models/test/shell");
  CHECK(scene.pictures.size() == pictures + 1);
  // The build's counts stay the map's own.
  CHECK(scene.scripted == scripted && scene.plain == plain);

  // A script that did not read is the stand-in, or for who asks what was read of it: two rows.
  const br::ScriptFile torn{"scripts/torn.shader",
                            "models/test/torn\n{\n\t{\n\t\tmap textures/test/glow.tga\n\t}\n"
                            "\t{\n\t\tglimmer\n\t}\n}\n"};
  const br::MaterialBook other = br::read_materials(std::span(&torn, 1), {}, {});
  const uint32_t stood = ba::add_entity_material(scene, other, any_picture, "models/test/torn");
  CHECK(scene.materials[stood].material.name == "<default>");
  const uint32_t part =
      ba::add_entity_material(scene, other, any_picture, "models/test/torn", ba::Unread::part_read);
  CHECK(part != stood && scene.materials[part].material.name == "models/test/torn");
  CHECK(scene.materials[part].material.stages.size() == 1);
  CHECK(ba::add_entity_material(scene, other, any_picture, "models/test/torn.tga",
                                ba::Unread::part_read) == part);
  CHECK(ba::add_entity_material(scene, other, any_picture, "models/test/torn") == stood);
  CHECK(scene.scripted == scripted && scene.plain == plain);

  // A mesh's turn: after every run whose material sorts no later than its own.
  uint32_t opaque = 0, all = 0;
  uint32_t last = ~0u;
  for (const ba::SceneRun& run : scene.runs) {
    if (run.order == last) continue;
    last = run.order;
    ++all;
    opaque += scene.materials[run.material].material.sort <= br::sort_class::kOpaque ? 1 : 0;
  }
  CHECK(opaque > 0 && opaque < all);
  CHECK(ba::orders_up_to(scene, br::sort_class::kOpaque) == opaque);
  CHECK(ba::orders_up_to(scene, 1000.0f) == all);
  CHECK(ba::orders_up_to(scene, -1.0f) == 0);

  // A stage on an entity: its own colour, the other way round, and the light at its vertices.
  ba::MaterialLook look;
  ba::StageEntity entity;
  entity.colour[0] = 10, entity.colour[1] = 20, entity.colour[2] = 30, entity.colour[3] = 40;
  ba::StageRecord r = ba::fill_stage(scene.materials[shell].material, 0, 0, look, nullptr, &entity);
  CHECK(r.add[0] == 10 && r.add[1] == 20 && r.add[2] == 30 && r.add[3] == 215);
  CHECK(r.sign[0] == 0 && r.sign[3] == 0);
  r = ba::fill_stage(lit, 0, 0, look, nullptr, &entity);
  CHECK(r.sign[0] == 1 && r.sign[1] == 1 && r.sign[2] == 1 && r.add[0] == 0);
  CHECK(r.sign[3] == 0 && r.add[3] == 255);
  // The map is no entity: the same rules give it black.
  r = ba::fill_stage(lit, 0, 0, look);
  CHECK(r.sign[0] == 0 && r.add[0] == 0 && r.add[1] == 0 && r.add[2] == 0);
}

TEST(a_stage_that_fades_by_direction_carries_its_peak_bounds_and_way_up) {
  br::Material m;
  m.stages.resize(1);
  br::Stage& s = m.stages[0];
  s.alpha = br::AlphaFrom::normal_z_fade;
  s.fade_alpha = 0.5f, s.fade_low = -0.25f, s.fade_high = 0.75f;
  const ba::MaterialLook look;
  // The map: straight up, whole.
  ba::StageRecord r = ba::fill_stage(m, 0, 0, look);
  CHECK(r.alpha_mode == 3 && r.add[3] == 127.5f && r.sign[3] == 0);
  CHECK(r.range == -0.25f && r.rise[2] == 1 && r.rise[3] == 0.75f);
  // An entity: its own way up, its alpha a share of the peak.
  ba::StageEntity entity;
  entity.colour[3] = 51;
  entity.rise[0] = 1, entity.rise[2] = 0;
  r = ba::fill_stage(m, 0, 0, look, nullptr, &entity);
  CHECK(r.alpha_mode == 3 && r.add[3] == 25.5f && r.rise[0] == 1 && r.rise[2] == 0);
  // A bound out of reach: the entity's alpha alone, by the direction's own rule.
  s.fade_low = -1000;
  r = ba::fill_stage(m, 0, 0, look, nullptr, &entity);
  CHECK(r.alpha_mode == 4 && r.add[3] == 51);
}

TEST(a_ball_lies_in_the_first_fog_volume_its_box_reaches_into) {
  br::Fog low, high;
  low.mins[0] = low.mins[1] = low.mins[2] = 0;
  low.maxs[0] = low.maxs[1] = 100, low.maxs[2] = 50;
  high = low;
  high.mins[2] = 40, high.maxs[2] = 200;
  const br::Fog fogs[2] = {low, high};
  const float inside[3] = {50, 50, 10}, between[3] = {50, 50, 45}, above[3] = {50, 50, 120};
  CHECK(ba::fog_around(fogs, inside, 5) == 0);
  // Reaching into both: the first of them.
  CHECK(ba::fog_around(fogs, between, 5) == 0);
  CHECK(ba::fog_around(fogs, above, 5) == 1);
  // A ball that only touches a box's side from outside is not in it; one a hair nearer is.
  const float beside[3] = {-5, 50, 10};
  CHECK(ba::fog_around(fogs, beside, 5) == -1);
  CHECK(ba::fog_around(fogs, beside, 5.01f) == 0);
  // It is the ball's box that is asked, not the ball: off a corner it still reaches in.
  const float corner[3] = {-4, -4, 10};
  CHECK(ba::fog_around(fogs, corner, 5) == 0);
  CHECK(ba::fog_around({}, inside, 5) == -1);
}

TEST(a_sprite_turns_to_the_eye_or_pivots_about_its_long_axis) {
  const br::Map map = hand_map();
  const br::MaterialBook book = book_of(kScript);
  ba::MaterialScene scene;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &scene));
  const float forward[3] = {0, 1, 0}, left[3] = {-1, 0, 0}, up[3] = {0, 0, 1};
  ba::SceneQuad flare;
  flare.vertex = 8;
  ba::SceneVertex out[4];
  ba::sprite_quad(scene, flare, 1, forward, left, up, out);
  // The flare's middle is (96, 8, 24); its corner is √128 away: a square of half-side 0.707 that.
  const float half = std::sqrt(128.0f) * 0.707f;
  CHECK(near(out[0].pos[0], 96 - half, 1e-4f) && near(out[0].pos[2], 24 + half, 1e-4f));
  CHECK(near(out[2].pos[0], 96 + half, 1e-4f) && near(out[2].pos[2], 24 - half, 1e-4f));
  for (const ba::SceneVertex& v : out) {
    CHECK(v.pos[1] == 8 && v.nrm[1] == -1);
    CHECK(std::memcmp(v.rgba, scene.vertices[8].rgba, 4) == 0);
  }
  CHECK(out[0].st[0] == 0 && out[0].st[1] == 0 && out[2].st[0] == 1 && out[2].st[1] == 1);

  // The beam stands along z, 4 wide: seen along y its ends lie across x, as wide as before.
  for (const ba::SceneRun& run : scene.runs) {
    if (run.sprites != 2) continue;
    ba::sprite_quad(scene, scene.quads[run.first_quad], 2, forward, left, up, out);
    for (const ba::SceneVertex& v : out) CHECK(near(v.pos[1], 2) && near(std::fabs(v.pos[0]), 2));
    CHECK(near(out[0].pos[2], 0) && near(out[1].pos[2], 0));
    CHECK(near(out[2].pos[2], 100) && near(out[3].pos[2], 100));
    CHECK(out[0].pos[0] == -out[1].pos[0] && out[3].pos[0] == -out[2].pos[0]);
    CHECK(out[0].st[0] == scene.vertices[12].st[0]);  // nothing else of a vertex moves
  }
  // A face past the map's vertices is left alone.
  flare.vertex = 1000;
  out[0].pos[0] = 7;
  ba::sprite_quad(scene, flare, 1, forward, left, up, out);
  CHECK(out[0].pos[0] == 7);
}

TEST(a_skys_polygons_mark_the_box_faces_they_cover) {
  const br::Map map = hand_map();
  const br::MaterialBook book = book_of(kScript);
  ba::MaterialScene scene;
  CHECK(ba::build_material_scene(map, book, any_picture, {}, &scene));
  const float eye[3] = {0, 0, 0};
  ba::SkyFace faces[6];
  ba::sky_faces(scene, scene.runs[0], eye, faces);
  // A square overhead, half as wide as it is high: the middle of the face above, no face below.
  CHECK(faces[4].drawn && !faces[5].drawn);
  CHECK(faces[4].lo[0] == -2 && faces[4].hi[0] == 2 && faces[4].lo[1] == -2 && faces[4].hi[1] == 2);
  CHECK(!faces[0].drawn && !faces[1].drawn && !faces[2].drawn && !faces[3].drawn);
  float dir[3];
  ba::sky_direction(4, 0, 0, dir);
  CHECK(dir[0] == 0 && dir[1] == 0 && dir[2] == 1);
  ba::sky_direction(0, 1, 1, dir);
  CHECK(dir[0] == 1 && dir[1] == -1 && dir[2] == 1);
  // Straight up, a cloud layer's coordinates are a quarter turn each way.
  const float up[3] = {0, 0, 1};
  float st[2];
  ba::cloud_coords(up, 512, st);
  CHECK(near(st[0], 1.5707963f) && near(st[1], 1.5707963f));
}

// The hand-made map's scene with its sky's sun named `sun`. The moon's own material comes first: by
// these rules a name's first word in the scripts is where it is read, a sky's mention of it too.
ba::MaterialScene scene_with_sun(const std::string& sun) {
  const br::ScriptFile file{"scripts/test.shader",
                            "textures/test/moon\n{\nnofog\n{\nmap textures/test/moon.tga\n"
                            "blendFunc blend\n}\n}\ntextures/test/sky\n{\nsurfaceparm sky\n"
                            "q3map_sun 1 1 1 90 180 30\nsunshader " +
                                sun +
                                "\nskyparms - 512 -\n{\nmap textures/test/clouds.tga\n}\n}\n"};
  br::MaterialOptions options;
  options.rules = br::MaterialRules::rtcw_single;
  const br::MaterialBook book = br::read_materials({&file, 1}, {}, options);
  ba::MaterialScene scene;
  CHECK(ba::build_material_scene(hand_map(), book, any_picture, {}, &scene));
  return scene;
}

TEST(a_sky_that_names_a_sun_keeps_its_materials_row) {
  const auto sky_of = [](const ba::MaterialScene& scene) {
    for (const ba::SceneMaterial& m : scene.materials) {
      if (m.material.sky) return m.sun;
    }
    return int32_t(-2);
  };
  const ba::MaterialScene scene = scene_with_sun("textures/test/moon");
  const int32_t row = sky_of(scene);
  CHECK(row >= 0 && scene.materials[size_t(row)].material.no_fog);
  // A name nothing defines is left out, and so is no name at all.
  CHECK(sky_of(scene_with_sun("textures/test/lost")) == -1);
  ba::MaterialScene none;
  CHECK(ba::build_material_scene(hand_map(), book_of(kScript), any_picture, {}, &none));
  CHECK(sky_of(none) == -1);
}

TEST(a_suns_square_faces_the_eye_and_stands_by_the_map) {
  br::Sun sun;
  sun.degrees = 90;
  double way[3];
  float dir[3];
  const auto turn = [&] {
    ba::sun_direction(sun, way);
    for (int k = 0; k < 3; ++k) dir[k] = float(way[k]);
  };
  turn();
  CHECK(near(dir[0], 0) && near(dir[1], 1) && near(dir[2], 0));
  sun.degrees = 180, sun.elevation = 30;
  turn();
  CHECK(near(dir[0], -std::sqrt(0.75f)) && near(dir[1], 0) && near(dir[2], 0.5f));
  // The way leans least toward y, so the picture runs against y, its top the lower edge.
  const float eye[3] = {10, 20, 30};
  ba::SceneVertex v[4];
  ba::sun_quad(eye, way, 100, v);
  float middle[3] = {};
  for (const ba::SceneVertex& c : v) {
    for (int k = 0; k < 3; ++k) middle[k] += c.pos[k] / 4;
  }
  for (int k = 0; k < 3; ++k) CHECK(near(middle[k], eye[k] + 100 * dir[k], 1e-3f));
  CHECK(near(v[0].pos[1] - v[1].pos[1], 2 * 100 * ba::kSunHalf, 1e-3f));  // two fifths across
  CHECK(v[0].st[0] == 0 && v[1].st[0] == 1 && v[2].st[1] == 1);
  CHECK(v[0].pos[2] < v[3].pos[2]);
  // Midway between two axes the last bits choose: y at 225 degrees, x at 315.
  sun.elevation = 45;
  sun.degrees = 225;
  turn();
  ba::sun_quad(eye, way, 100, v);
  CHECK(std::fabs(v[0].pos[1] - v[1].pos[1]) > std::fabs(v[0].pos[0] - v[1].pos[0]));
  sun.degrees = 315;
  turn();
  ba::sun_quad(eye, way, 100, v);
  CHECK(std::fabs(v[0].pos[0] - v[1].pos[0]) > std::fabs(v[0].pos[1] - v[1].pos[1]));
}

TEST(a_curved_patchs_columns_thin_by_how_far_ahead_it_lies) {
  ba::MaterialScene scene;
  scene.patch_fine = {0, 5, 1, 0.5f, 0};
  ba::ScenePatch patch;
  patch.cols = 5;
  patch.rows = 2;
  patch.centre[0] = 1000;
  patch.radius = 100;
  std::vector<uint16_t> kept;
  const float ahead[3] = {1, 0, 0};
  const float far_eye[3] = {0, 0, 0};
  // 900 units clear of the ball: 250 / 900 keeps no column but the two that always stay.
  CHECK(!ba::patch_columns(scene, patch, far_eye, ahead, &kept));
  CHECK(kept == std::vector<uint16_t>({0, 4}));
  // 200 clear: columns up to 1.25 stay. Behind the eye the distance counts the same.
  const float nearer[3] = {700, 0, 0};
  CHECK(!ba::patch_columns(scene, patch, nearer, ahead, &kept));
  CHECK(kept == std::vector<uint16_t>({0, 2, 3, 4}));
  const float past[3] = {1300, 0, 0};
  CHECK(!ba::patch_columns(scene, patch, past, ahead, &kept));
  CHECK(kept == std::vector<uint16_t>({0, 2, 3, 4}));
  // Inside the ball the distance is one unit: every column stays. So it is for a patch far to
  // the side, since only the distance along the sight counts.
  const float inside[3] = {950, 0, 0};
  CHECK(ba::patch_columns(scene, patch, inside, ahead, &kept) && kept.size() == 5);
  const float sideways[3] = {0, 1, 0};
  CHECK(ba::patch_columns(scene, patch, far_eye, sideways, &kept) && kept.size() == 5);
  // The setting scales the distance; below 0 only the columns that always stay are kept.
  scene.look.patch_detail = 4500;
  CHECK(ba::patch_columns(scene, patch, far_eye, ahead, &kept));
  scene.look.patch_detail = -1;
  CHECK(!ba::patch_columns(scene, patch, inside, ahead, &kept));
  CHECK(kept == std::vector<uint16_t>({0, 4}));
  // A patch whose levels are not all there is drawn whole.
  patch.fine = 3;
  CHECK(ba::patch_columns(scene, patch, far_eye, ahead, &kept) && kept.empty());
}

TEST(a_run_draws_what_is_in_sight_with_its_patches_thinned) {
  ba::MaterialScene scene;
  scene.materials.emplace_back();
  // A triangle, a patch of 3 × 2 points from vertex 100, a triangle: three surfaces of one run.
  scene.indices = {1, 2, 3};
  br::patch_mesh_indices(std::vector<uint16_t>{0, 1, 2}, 3, 2, 100, &scene.indices);
  CHECK(scene.indices.size() == 15);
  scene.indices.insert(scene.indices.end(), {7, 8, 9});
  scene.patch_fine = {0, 9, 0};
  ba::ScenePatch patch;
  patch.vertex = 100;
  patch.cols = 3;
  patch.rows = 2;
  patch.centre[0] = 1000;
  scene.patches.push_back(patch);
  // The surfaces lie along x: at 0 .. 10, 1000 .. 1010 (the patch) and 2000 .. 2010.
  for (uint32_t f = 0; f < 3; ++f) {
    ba::SceneFace face;
    face.first = f == 0 ? 0 : f == 1 ? 3 : 15;
    face.count = f == 1 ? 12 : 3;
    face.surface = 5 + f;
    face.patch = f == 1 ? 0 : -1;
    face.lo[0] = float(f) * 1000;
    face.hi[0] = float(f) * 1000 + 10;
    face.hi[1] = face.hi[2] = 10;
    scene.faces.push_back(face);
  }
  ba::SceneRun run;
  run.count = 18;
  run.face_count = 3;
  const float ahead[3] = {1, 0, 0};
  const float far_eye[3] = {0, 0, 0};
  const float close[3] = {990, 0, 0};

  // With no sight, from afar the patch's middle column goes: one cell of two triangles between
  // the two triangles, in the run's order.
  std::vector<uint32_t> out = {42};
  CHECK(ba::run_drawn(scene, run, nullptr, far_eye, ahead, &out) == ba::RunDrawn::listed);
  std::vector<uint32_t> want = {42, 1, 2, 3};
  br::patch_mesh_indices(std::vector<uint16_t>{0, 2}, 3, 2, 100, &want);
  CHECK(want.size() == 10);
  want.insert(want.end(), {7, 8, 9});
  CHECK(out == want);
  // From close by nothing thins: the run is drawn as stored and nothing is written.
  out = {42};
  CHECK(ba::run_drawn(scene, run, nullptr, close, ahead, &out) == ba::RunDrawn::whole);
  // Laid over another frame's surfaces a far patch is drawn as stored too.
  CHECK(ba::run_drawn(scene, run, nullptr, far_eye, ahead, &out, nullptr, true) ==
        ba::RunDrawn::whole);
  CHECK(out == std::vector<uint32_t>({42}));

  // The eye's place sees surfaces 5 and 6 only: the last triangle is left out.
  const std::vector<uint8_t> seen = {0, 0, 0, 0, 0, 1, 1, 0};
  ba::SceneSight sight;
  sight.seen = seen;
  uint32_t hidden = 0;
  out.clear();
  CHECK(ba::run_drawn(scene, run, &sight, close, ahead, &out, &hidden) == ba::RunDrawn::listed);
  CHECK(out.size() == 15 && hidden == 1);
  CHECK(std::equal(out.begin(), out.end(), scene.indices.begin()));
  // A surface numbered past the marks is out of sight; with none in sight the run is skipped.
  const std::vector<uint8_t> none = {0, 0, 0, 0, 0, 0};
  sight.seen = none;
  out = {42};
  hidden = 0;
  CHECK(ba::run_drawn(scene, run, &sight, close, ahead, &out, &hidden) == ba::RunDrawn::none);
  CHECK(out == std::vector<uint32_t>({42}) && hidden == 3);

  // A plane the picture lies within: x at most 1500 keeps the first two surfaces; a box that
  // only touches the plane stays.
  sight.seen = {};
  sight.plane_count = 1;
  sight.planes[0][0] = -1;
  sight.planes[0][3] = -1500;
  out.clear();
  CHECK(ba::run_drawn(scene, run, &sight, close, ahead, &out) == ba::RunDrawn::listed);
  CHECK(out.size() == 15);
  sight.planes[0][3] = -2000;
  out.clear();
  CHECK(ba::run_drawn(scene, run, &sight, close, ahead, &out) == ba::RunDrawn::whole);
  // A material that moves its vertices draws outside its boxes: the planes are not asked.
  sight.planes[0][3] = -1500;
  scene.materials[0].material.deforms.emplace_back();
  CHECK(ba::run_drawn(scene, run, &sight, close, ahead, &out) == ba::RunDrawn::whole);

  // With curves left out the patch's twelve indices go, the flat surfaces on either side stay.
  ba::SceneSight flat;
  flat.no_patches = true;
  out.clear();
  hidden = 0;
  CHECK(ba::run_drawn(scene, run, &flat, close, ahead, &out, &hidden) == ba::RunDrawn::listed);
  CHECK(out == std::vector<uint32_t>({1, 2, 3, 7, 8, 9}) && hidden == 1);
}

TEST(a_scripts_records_hold_golden) {
  const br::MaterialBook book = book_of(kScript);
  const ba::MaterialLook look;
  std::vector<std::vector<uint64_t>> rows;
  for (const char* name : {"textures/test/plain", "textures/test/glow", "textures/test/flare",
                           "textures/test/beam", "textures/test/sky"}) {
    const br::Material* m = book.find(name);
    CHECK(m != nullptr);
    if (m == nullptr) continue;
    for (int s = 0; s < m->drawn(); ++s) {
      for (const float seconds : {0.0f, 1.37f}) {
        const ba::StageRecord r = ba::fill_stage(*m, s, seconds, look);
        std::vector<uint64_t> row(sizeof r / 4);
        for (size_t w = 0; w < row.size(); ++w) {
          uint32_t word;
          std::memcpy(&word, reinterpret_cast<const char*>(&r) + w * 4, 4);
          row[w] = word;
        }
        rows.push_back(std::move(row));
      }
    }
  }
  std::string table =
      "# a stage's record a line, as its 32-bit words: each drawn stage of the test script's "
      "materials at 0 and at 1.37 seconds (brush_material_scene_test)\n";
  for (const auto& row : rows) {
    for (size_t k = 0; k < row.size(); ++k) {
      char word[24];
      std::snprintf(word, sizeof word, "%llx", static_cast<unsigned long long>(row[k]));
      table += (k ? " " : "") + std::string(word);
    }
    table += "\n";
  }
  const char* write = std::getenv("GE_GOLDEN_WRITE");
  if (write && *write) {
    std::ofstream(ge::test::root_path(kGolden)) << table;
    std::printf("  wrote %s\n", kGolden);
    return;
  }
  const auto golden = ge::test::golden_rows(kGolden);
  CHECK(golden.size() == rows.size());
  for (size_t r = 0; r < golden.size() && r < rows.size(); ++r) CHECK(golden[r] == rows[r]);
}

}  // namespace
