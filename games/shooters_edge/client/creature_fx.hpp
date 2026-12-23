// THE CREATURES' ATTACKS IN THE ENGINE'S OWN EFFECTS (r_missiles, the modern look): what a frame
// draws of them and what is kept from one frame to the next. What each creature does with its body
// (its wind-up, its claws, what it holds) is a row of its game's module
// (classic/creature_moves.hpp) placed on the model as it is posed; what it threw is a glob of its
// stuff in the air, and what landed a splat on the wall. No rule reads any of it.
//
// ge:summary The creatures' attacks a frame draws (globs, splats, gathers, swings, tethers), kept
// ge:keywords creature-fx monsters r_missiles glob splat gather swipe tether
// ge:keywords wind-up claws
// ge:skill render shooter
// ge:test tests/shooters_edge_creature_moves_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "render/gather.hpp"
#include "render/glob.hpp"
#include "render/morph.hpp"
#include "render/splat.hpp"
#include "render/swipe.hpp"
#include "render/tether.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/classic/creature_moves.hpp"

namespace shooters_edge::client {

namespace sh = ge::shooter;

// An edge swung this frame: its two ends, laid on the swing `id` (a new one each time it swings).
struct SwungEdge {
  uint64_t id = 0;
  const ge::render::SwipeLook* look = nullptr;
  ge::render::SwipeNode node;
};

// This frame's. The light on each is the drawer's to add (world_draw_creatures.cpp).
struct CreatureFrame {
  std::vector<ge::render::Glob> globs;
  std::vector<ge::render::Splat> splats;  // what landed this frame
  std::vector<ge::render::Gather> gathers;
  std::vector<SwungEdge> swings;
  std::vector<ge::render::Tether> tethers;
  void clear() {
    globs.clear();
    splats.clear();
    gathers.clear();
    swings.clear();
    tethers.clear();
  }
};

struct CreatureState {
  // A model's rows with their spots found on it: the corners it follows (below 0: the muzzle).
  struct Worked {
    const ge::classic::CreatureMove* move = nullptr;
    int a = -1, b = -1;
  };
  struct Kind {
    std::string path;    // the model these were found on
    uint32_t first = 0;  // and its first shape
    std::vector<Worked> rows;
  };
  std::vector<Kind> kinds;  // by model index
  // A row a creature is in the middle of, by its entity and the row's place.
  struct Acting {
    const ge::classic::CreatureMove* move = nullptr;
    double began = 0, seen = 0, laid = -1;
    double thrown = -1;    // when what it holds left the hand
    double followed = -1;  // when its creature was last seen going on past its frames
    int frame = 0;
    uint64_t swing = 0;
    uint32_t seed = 0;
    double a[3]{}, b[3]{};  // where it was last
    float scale = 1;
  };
  std::unordered_map<uint64_t, Acting> acting;
  uint64_t swings = 0;  // begun so far
  // A glob in the air, by the entity it is: kept a little after it is gone, for its drops.
  struct Thrown {
    ge::render::Glob glob;
    double born = 0, seen = 0, moved = 0;
    bool landed = false;
  };
  std::unordered_map<int, Thrown> thrown;
  // A tongue, a cable or an arm that holds something, told once a server frame, by its creature.
  struct Held {
    ge::render::Tether tether;
    double born = 0, told = 0, eased = 0;
    double from[3]{}, to[3]{};  // where it was last told to be: its ends come up to it
    int root = -1;              // the corner of its creature's model it grows out of; -1: none
    int root_model = 0;         // that model's index; 0: not looked for yet
    const ge::render::TetherLook* told_as = nullptr;  // the look told, its model's row aside
    double sunk = 0;                                  // how far inside the body it starts, m
  };
  std::unordered_map<int, Held> held;
};

struct FxScene;
struct FxState;
struct FxFrame;
struct Placed;
struct WorldModels;

// The corner of `shape` nearest to `spot` as the spot's frame poses it; -1 for none within a few
// units (or a spot with no frame).
int nearest_corner(const ge::render::MorphModel& shape, const ge::classic::CreatureSpot& spot);
// Where `corner` of `p`'s model is at `t` (world m), between its frames as it is drawn; below 0,
// the point of it furthest ahead. False for a body gone limp or no such model.
bool posed_spot(const WorldModels& models, const Placed& p, double t, int corner, double at[3],
                bool curved = false);
// The hand that just threw the shot of `kind` first seen at `at` (world m): where it starts, so a
// shot the game starts before its creature's chest is drawn leaving the hand that held it. False:
// nobody near held such a thing. `held_s`: how long it was held.
bool leave_hand(FxState& s, effects::MonsterShot kind, const double at[3], double t, double hand[3],
                double* held_s);
// Where a rail or a beam the rules start at `from` (world m), somewhere in its creature, is seen to
// leave: the barrel that has just drawn its charge in beside it. False: no such barrel, `at` as it
// was.
bool leave_barrel(const FxState& s, const double from[3], double t, double at[3]);
// A monster's shot drawn as a glob of what it is made of in its model's place, at `at` (world m)
// flying `way`. True once: on the frame it came to rest.
// `held_s`: how long a hand held it before it was thrown.
double glob_radius(effects::MonsterShot kind);  // m; 0: it flies as no glob
bool fly_glob(FxState& s, FxFrame& out, int entity, effects::MonsterShot kind, const double at[3],
              const double way[3], double speed, double t, double held_s = 0);
// What a shot of `kind` leaves where it ends, flying `dir` (engine axes) into `at` (map units).
void land_splat(const FxScene& l, FxState& s, effects::MonsterShot kind, const sh::Vec3f& at,
                const double dir[3], double t, FxFrame& out, float scale = 1);
// The scald a hot bolt that ended at `at` flying `dir` melts into the wall it struck.
void burn_in(const FxScene& l, FxState& s, const sh::Vec3f& at, const double dir[3], double t,
             FxFrame& out);
// The tongue, cable or arm `look` by which `entity` holds something, from `from` to `to` (world m);
// told again each server frame while it holds.
void hold_tether(FxState& s, int entity, std::string_view look, const double from[3],
                 const double to[3], double t);
// The frame's: after the shots have flown (step_fx_flights) and the server's effects are read.
void step_fx_creatures(const FxScene& l, FxState& s, double t, FxFrame& out);

}  // namespace shooters_edge::client
