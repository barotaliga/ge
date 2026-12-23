// QUAKE II'S OWN EFFECTS STATE: what its model effects keep from frame to frame in the shared
// effects state (client/world_fx.hpp's `FxState::game_fx`): the explosions' balls, the cables,
// the BFG's lasers, Ground Zero's held lines and its nukes' blasts. `q2_fx` makes it on the
// first effect; the shared state drops it with the map's effects.
//
// ge:summary Quake II's effects state kept in the shared FxState: model fx, cables, lasers, nukes
// ge:keywords q2 fx-state model-fx cables lasers held-lines nukes game-fx game-module
// ge:skill render shooter
// ge:test tests/shooters_edge_q2_pack_fx_test.cpp
#pragma once

#include <cstddef>
#include <vector>

#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/q2/client/q2_model_fx.hpp"

namespace shooters_edge::client {

struct Q2FxState {
  // QUAKE II'S MODEL EFFECTS in the classic look (q2_model_fx.hpp): the explosions' balls, the
  // bolts' flares, the bullets' smoke and flashes, the BFG's bursts, at most kModels (the
  // oldest taken by a new one); its cables (a monster's drain or line, the grapple) by their
  // source, each until `until` (the picture's clock); the BFG's lasers until theirs.
  static constexpr size_t kModels = 256;
  std::vector<Q2ModelFx> models;
  size_t models_next = 0;
  struct Cable {
    int entity = 0;
    sh::Vec3f from, to;  // map units
    sh::Vec3f offset;    // the grapple's start off its holder (the player's own drawn origin)
    bool ctf = false;    // the grapple's segment, else a monster's
    double until = 0;
  };
  std::vector<Cable> cables;
  struct Laser {
    sh::Vec3f from, to;
    float rgb[3] = {0, 1, 0};
    double born = 0;
    float width_u = 4;  // the strip's width, map units
    bool arc = false;   // drawn as an arc of green lightning instead (HeldBeam::bfg)
  };
  std::vector<Laser> lasers;
  // GROUND ZERO'S HELD LINES (q2_model_fx.hpp's kQ2HeldLineS): a tesla's bolt by its source and
  // what it strikes, a heat beam by its source (`monster`: a monster's, no rings), each until
  // `until`; the A-M bomb's blasts growing (engine m, the picture's clock).
  struct HeldLine {
    int entity = 0, struck = 0;
    sh::Vec3f from, to;  // map units
    bool bolt = false, monster = false;
    double until = 0;
  };
  std::vector<HeldLine> held;
  struct Nuke {
    double at[3] = {0, 0, 0};
    double born = 0;
  };
  std::vector<Nuke> nukes;
};

// Quake II's effects state in `s`, made on first use.
Q2FxState& q2_fx(FxState& s);

}  // namespace shooters_edge::client
