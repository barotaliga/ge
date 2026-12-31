// THE LIGHT FIELD: what a still world's surfaces remember about light. Not how bright a spot is,
// but WHICH LAMPS IT CAN SEE, so the light itself stays live: a lamp may flicker, change colour or
// go out, a bump catches the lamp it faces, a figure's shadow takes away its own lamp's light and
// no other, and nothing is baked again.
//
// THE PIECES.
// - A SHEET is a plane of the world with every face that lies in it, and a square grid (the
// lattice)
//   anchored to the world's origin, so two faces side by side share their grid points and no seam
//   shows between them.
// - A TILE is 8 x 8 cells of a sheet that some face covers. Its light is held at grid POINTS, the
//   ones on its border shared with its neighbours: 9 x 9 for what a lamp's shadow edge needs, 5 x 5
//   for the soft rest. A point outside every face sits at the nearest spot of one, so a wall's foot
//   never fetches the dark behind it.
// - A tile names up to 8 lamps. One that no face stands before is LIT WHOLE and stores nothing; one
//   whose shadow edge crosses the tile stores its share seen at each point (a VIEW PAGE holds
//   four); one that is hidden is not named at all. So a map's still shadows cost memory only along
//   their edges.
// - THE REST is what comes from no named lamp: the light that bounced, the glow of lava, the open
//   sky, and lamps too many or too weak to name. Where a scene has faces of sky, only they show it:
//   a ray that finds no face at all went out through a crack and is not asked again. Where it has
//   none, all that is open is sky.
// - LINKS say which tiles each tile corner sees and how much of its view each fills, so a change in
//   any lamp, or a rocket passing, bounces round the room on the GPU (render/relight.hpp).
// - THE SKY, where the scene has it by its pieces (bake/dome.hpp), is a lamp as broad as what is
//   seen of it: each corner's links name the pieces it sees. A map's own lightmap (Spec::mood)
//   never holds it down: where a corner's light comes from the sky, the sky may light it brighter.
// - THE GAIN holds a map to its own mood: at each tile corner, what the light must be multiplied by
//   to be as bright, taken over a metre or two, as a lightmap the map came with (Spec::mood).
//
// UNITS are the bake's (bake/scene.hpp): metres, y up; a lamp's colour is the irradiance it gives a
// face 1 m away; shown = albedo x irradiance.
//
// ge:summary The light field: tiles that name the lamps they see, their shadow edges and bounce
// ge:summary links
// ge:keywords relight light-field living-lightmap visibility lamp-slots tile sheet lattice
// ge:keywords view-page
// ge:keywords rest bounce radiosity links gain mood build_field shadow lightmap dynamic-light
// ge:skill render
// ge:test tests/relight_field_test.cpp
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

#include "bake/scene.hpp"
#include "relight/fixture.hpp"
#include "relight/learn.hpp"

namespace ge::relight {

inline constexpr int kCells = 8;       // cells a tile's side
inline constexpr int kPoints = 9;      // view points a tile's side (its border's included)
inline constexpr int kRestPoints = 5;  // rest points a tile's side
inline constexpr int kSlots = 8;       // lamps a tile names
inline constexpr int kPageLamps = 4;   // lamps a view page holds
inline constexpr float kOpenMost = 1.6f;
inline constexpr uint32_t kNone = 0xffffffffu;
// On a tile in `lent_table`: no face covers this place, the tile is the nearest one a face does.
inline constexpr uint32_t kLent = 0x80000000u;
inline constexpr uint16_t kNoLamp = 0xffffu;
// A GATE: the doors a way crosses, into Field::doors, one in each half of the number; kNoDoor in a
// half: no more.
inline constexpr uint32_t kNoDoor = 0xffffu, kNoGate = 0xffffffffu;

struct Spec {
  double spacing = 0.08;        // m a cell; widened until the tiles fit `max_tiles`
  uint32_t max_tiles = 400000;  // tiles at most
  int lamp_samples = 32;        // points over a lamp's disc where its shadow edge falls
  int gather = 128;             // rays a tile corner sends for the bounce
  int bounces = 12;  // times the light goes round; fewer than the GPU's and a lamp put out
                     // takes more away than it gave
  // How much more than their paint the faces give back: a map's textures are painted dark, shadows
  // and dirt included, and a room lit by its lamps alone then has black shade. Half of it at a mood
  // of 1.
  double fill = 6;
  double occlusion = 0.6;  // m: how far a crevice darkens the rest (0: not at all)
  double faint = 0.004;    // a lamp giving a tile less than this at its best is not traced
  // How far the field keeps to a lightmap the map came with: 0 the lamps' own light, 1 the
  // lightmap's brightness everywhere (over a metre or two; the edges and the colour are the
  // field's own). At 0 a room that no lamp explains still takes the lightmap's, and a corner the
  // lamps light far past what was painted there is held down (relight/unsaid.hpp).
  double mood = 0;
  // Whether each lamp's colour and the sky's are first worked back out of the lightmap the map came
  // with (relight/learn.hpp), 0 not at all: for a map that names its lamps but not how bright its
  // compiler made them. 0.03 is a good value: how hard a lamp keeps to what it was said to give.
  double learn = 0;
  size_t workers = 0;  // 0: one a hardware thread
  // Set by another thread, and left set, once nobody waits for the field: build_field then returns
  // an empty one (no tiles) within a few hundredths of a second. It says nothing about the field,
  // so it is no part of a key.
  const std::atomic<bool>* stop = nullptr;
};

// The irradiance a map's own lightmap gives at point `p` of triangle `tri`; false: it has none
// there.
using MoodSample = std::function<bool(uint32_t tri, const double p[3], float rgb[3])>;

struct Sheet {
  double u[3], v[3], n[3];  // the lattice's axes (unit) and the side its faces turn to
  double d = 0;             // the plane: n . p = d
  int32_t tx = 0, ty = 0;   // its first tile (a tile is kCells cells, counted from the origin)
  uint32_t w = 0, h = 0;    // tiles
  uint32_t first = 0;       // its first entry in Field::table, a row after a row
};

struct Tile {
  uint16_t lamps[kSlots];  // into Scene::lights: the first `partial` have shadow edges here
  uint8_t partial = 0;     // lamps whose share seen is in the view pages, four a page
  uint8_t named = 0;       // lamps named; those past `partial` are lit whole
  uint32_t page[2];        // view pages (kNone: not needed)
  uint32_t node[4];        // its corners (0,0) (1,0) (0,1) (1,1), into Field::nodes
  float share[kSlots];     // each named lamp's mean light here per unit of colour, before the gain
  float albedo[3];         // what its faces give back: their mean paint times Spec::fill
  float gain[4];           // at its corners
  uint32_t sheet = 0;
  int32_t x = 0, y = 0;         // its place on the sheet, tiles from the origin
  float centre[3], radius = 0;  // the round it fills, m
  // A bit a view point: whether a moving lamp is looked for from it. It is a place on a face, where
  // it stands: one just past a face's rim lies in the wall there, and sees what the wall's other
  // side does. All a face reads, where none is on one.
  uint32_t used[3] = {0, 0, 0};
};

struct Node {
  float p[3], n[3];
  uint32_t first = 0, count = 0;  // its links
  float light[3] = {0, 0, 0};     // the irradiance bounced to it with every lamp at its own level
};

struct Link {
  uint32_t tile;  // past the last tile: Field::glows, from 0 again, the sky's pieces, `through`
  float weight;   // the share of the corner's view it fills
};

inline constexpr double kGlowPiece = 4;  // m

// A piece of what glows by itself (faces whose material has `emit`): what the corners see of one
// material in one cube of kGlowPiece. The rest holds its light; its links let it flicker.
struct Glow {
  uint32_t material = 0;  // into Scene::materials
  float centre[3] = {0, 0, 0};
  float emit[3] = {0, 0, 0};
};

// What a corner sees through a doorway: the sender's stand-in, one a sender and gate.
struct Through {
  uint32_t tile = kNone;  // as a link names it, never a stand-in; kNone: a sky that never changes
  uint32_t gate = kNoGate;
  float light[3] = {0, 0, 0};  // what it sends as built
};
// A named lamp's light on a tile that comes by a gate.
struct DoorLamp {
  uint32_t tile = 0;
  uint32_t lamp = 0;
  uint32_t gate = kNoGate;
  float share = 0;  // of Tile::share, what comes that way
};

struct Field {
  double spacing = 0;
  std::vector<Sheet> sheets;
  std::vector<uint32_t> tri_sheet;  // one a triangle of the scene; kNone: it takes no light
  std::vector<uint32_t> table;      // sheet entry -> tile, kNone where nothing covers it
  std::vector<Tile> tiles;
  std::vector<uint8_t> pages;  // kPoints x kPoints x 4 bytes a view page, the share seen
  std::vector<float> rest;     // kRestPoints x kRestPoints x 3 a tile, irradiance
  // Four a rest point: the way its light comes from (a vector, short when it comes from all round),
  // so a bump shows in the shade too; then how open the point is against its tile's corners, over
  // kOpenMost (a corner may be the one in the crevice). Each x 127.
  std::vector<int8_t> lean;
  std::vector<Node> nodes;
  std::vector<Link> links;
  std::vector<Glow> glows;
  // The sky the field was built under, by its pieces (bake/dome.hpp), when the scene had one. The
  // corners keep links to the pieces they see, so the sky may change as it is drawn: a cloud
  // before the sun, a storm coming on (render/relight.hpp's set_relight_sky).
  std::optional<bake::SkyDome> dome;
  // What a link may name: the tiles, what glows and the sky.
  // Past them come the stand-ins of those seen through a doorway.
  size_t senders() const {
    return tiles.size() + glows.size() + (dome ? size_t{bake::kDomePieces} : 0);
  }
  std::vector<bake::DoorBox> doors;  // the scene's, shut; the field has them open (doors.hpp)
  std::vector<Through> through;
  std::vector<DoorLamp> door_lamps;  // tile by tile
  // The gain was put on what the tiles send, so the bounce reaches a corner past it (a lightmap at
  // a mood of 0); false: the corner's own gain is on the bounce too.
  bool sent_held = false;
  std::vector<Fixture> fixtures;  // each lamp's size and hue as the field took them
  Learnt learnt;  // Spec::learn: the lamps' colours and the sky's; no lamps: the scene's own
  size_t page_count() const { return pages.size() / (size_t{kPoints} * kPoints * kPageLamps); }
};

struct Stats {
  uint64_t rays = 0;                              // whole-tree rays
  uint64_t shafts = 0;                            // tile-and-lamp pairs asked
  uint64_t lit_whole = 0, hidden = 0, edged = 0;  // how they came out
  uint64_t crowded = 0;                           // lamps past a tile's eight, put in the rest
  double ms_lattice = 0, ms_lamps = 0, ms_gather = 0, ms_finish = 0;
};

// The scene's field. Charts are not read. `now_ms` times the stages for `stats` (null: untimed).
// One that `spec.stop` cut short has no tiles and is not to be kept: ask the flag, since a scene
// that takes no light has none either.
Field build_field(const bake::Scene& scene, const Spec& spec, const MoodSample& mood = {},
                  Stats* stats = nullptr, double (*now_ms)() = nullptr);

// Lamp `i` of the scene as the field was worked out with it: its size, its colour or the learnt
// one.
bake::Light field_lamp(const Field& field, std::span<const bake::Light> lights, size_t i);

// A lamp's irradiance per unit of colour at a point `dist` m away, before the angle: the bake's
// falling-off, its near limit and its reach.
double lamp_fall(const bake::Light& light, double dist);
// How far a face is turned to a lamp `dist` m away and `off` m in front of its plane, 0..1: the
// cosine of a point, eased for a lamp whose near limit is wide. Such a lamp glows as a ball about
// it does, so the wall it hangs on is lit along its length and not only in a spot behind the flame.
// A spot is a beam: its near limit is how its light falls, so it is only as big as its radius.
double lamp_turn(const bake::Light& light, double off, double dist);

// The field read at a point of a triangle, as the shader reads it (shader's CPU twin, for tests and
// for lighting what stands there): the irradiance on the flat face with lamp i at `levels[i]` times
// its colour (null: all at 1; the bounce stays as built).
void field_light(const Field& field, const bake::Scene& scene, uint32_t tri, const double p[3],
                 const float* levels, float out[3]);

}  // namespace ge::relight
