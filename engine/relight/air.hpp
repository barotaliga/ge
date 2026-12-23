// THE LIGHT IN THE AIR: what the light field (field.hpp) is for a world's faces, this is for the
// space between them, so that what floats there (fog, dust, smoke) is lit by the lamps it can see
// and no others. The world's box is cut into even cells. A cell names up to six lamps, each with
// the share of the cell that sees it, so the light itself stays live as it does on a wall: a lamp
// flickers, changes colour or goes out and the fog round it does the same. The rest is the room:
//
// - the light its walls send back, and which way most of it comes from;
// - how much open sky is seen from it, and which way, so the sky's own light (whatever sky is drawn
//   this minute) reaches the fog under it and never the fog in a closed room;
// - how far the walls stand each way, so fog on one side of a wall is not lit by the cell on the
//   other.
//
// A cell in solid rock is marked so and lends itself to nobody, unless fog in a corner has no
// other: it then holds what its neighbours do.
//
// UNITS are the field's: a room's light is what a white wall there would show, so fog that is thick
// and evenly lit looks as bright as the walls round it.
//
// ge:summary The light in a world's air: cells that name the lamps they see, the room and the sky
// ge:keywords relight air-field air-cell build_air fog-light volume-light light-in-air sky-openness
// ge:keywords light-leak wall-distance froxel probe-grid
// ge:skill render
// ge:test tests/relight_air_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "bake/trace.hpp"
#include "relight/field.hpp"

namespace ge::relight {

inline constexpr int kAirLamps = 6;
inline constexpr float kAirWallStep = 1.0f / 64;  // cells a step of AirCell::wall

struct AirSpec {
  double cell = 1.6;  // m a side; widened until the box holds no more than `max_cells`
  uint32_t max_cells = 160000;
  int lamp_points = 4;                      // places in a cell asked about each lamp
  int rays = 48;                            // sent round a cell for the room and the sky
  double faint = 0.004;                     // a lamp giving a cell less than this is left out
  size_t workers = 0;                       // 0: one a hardware thread
  const std::atomic<bool>* stop = nullptr;  // as Spec::stop
};

// A cell as the GPU reads it (render/living_fog.wgsl's AirCell), ten words.
struct AirCell {
  uint16_t lamp[kAirLamps];  // into Scene::lights, the strongest first; kNoLamp: no more
  uint8_t seen[kAirLamps];   // the share of the cell that sees each
  uint8_t sky;               // the share of the whole round that is open sky, 255 all of it
  uint8_t open;              // 0 in solid, and none near it has any; 1 lent by its neighbours; 255
  uint8_t wall[6];           // to the nearest wall toward -x +x -y +y -z +z, in kAirWallStep
  uint8_t spare[2];
  uint32_t room;       // store.hpp's pack_light: the room's light, evenly over the round
  int8_t room_way[4];  // where from: its mean direction, short when from everywhere; x 127
  int8_t sky_way[4];   // the same for the open sky
};
static_assert(sizeof(AirCell) == 40);

// A lamp as the fog has it. `near2`: the near limit of its light there, squared, m2. A lamp by a
// wall, a floor or a ceiling is a torch or a fitting and has its halo; one hung in the open air is
// there to light a room and has nothing to see, so the fog brightens round it with no ball in it.
// `full`: one over its brightest colour with nothing put out, so what it gives now says its level.
struct AirLamp {
  float near2 = 0, full = 0;
};

struct AirField {
  double lo[3] = {0, 0, 0};  // the first cell's low corner, m
  double cell = 0;           // m
  uint32_t n[3] = {0, 0, 0};
  std::vector<AirCell> cells;  // x fastest, then y, then z
  std::vector<AirLamp> lamps;  // one a lamp of the field
  bool empty() const { return cells.empty(); }
};

// The air of the scene `field` was built from; `tree` is the scene's. The same to the byte whatever
// the worker count. Empty for a scene with no faces, or once `spec.stop` is set.
AirField build_air(const Field& field, const bake::Scene& scene, const bake::Bvh& tree,
                   const AirSpec& spec = {});

}  // namespace ge::relight
