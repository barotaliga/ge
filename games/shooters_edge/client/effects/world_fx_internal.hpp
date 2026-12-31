// What the world's effects files share (world_fx.cpp, world_fx_flights.cpp, world_fx_effects.cpp,
// world_fx_lights.cpp): step_fx's stages in the order it runs them, and the helpers more than one
// of them calls. Not part of the API: world_fx.hpp is.
//
// ge:summary The world's effects: step_fx's stages and the helpers shared by its files
// ge:keywords world-fx internal step_fx stages
// ge:skill render shooter
#pragma once

#include "bsp/srgb.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "camera/pose.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "detail/receivers.hpp"
#include "detail/surfaces.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/face_hit.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

// The frame's own shots begun (own_shots.hpp): the gun's shift off FxState::held along the eye's
// axes, in map units; none without a local player or settings.
void begin_own_shots(const FxScene& l, FxState& s);
// The muzzle and the gun's end drawn a frame ago (FxState::own_shots, gun_end), moved and turned
// with the eye to `eye`.
void carry_own_muzzle(FxState& s, const ge::camera::Pose& eye);
// A point held in the hand (map units), drawn for the eye `from`, where the eye `to` has it.
ge::shooter::Vec3f moved_with_eye(const ge::shooter::Vec3f& p, const ge::camera::Pose& from,
                                  const ge::camera::Pose& to);
// step_fx's stages, in the order it runs them (world_fx.cpp's step_fx).
void step_fx_models(const FxScene& l, FxState& s, double t, FxFrame& out, Placed& self,
                    bool has_self, std::vector<Missile>& missiles);
void step_fx_flights(const FxScene& l, FxState& s, double t, double dt, FxFrame& out,
                     std::vector<Missile>& missiles);  // world_fx_flights.cpp
void step_fx_blasts(const FxScene& l, FxState& s, double t, FxFrame& out);
void step_fx_warps(const FxScene& l, FxState& s, double t, double dt, FxFrame& out,
                   const Placed& self, bool has_self);
// The teleporters' water (world_fx_portals.cpp): a round's way to the wall it struck, this frame's
// warps told the way each came or went (WarpWay) with its splash, and what flew, after every
// other stage.
void portal_round(const FxState& s, const sh::Vec3f& from, const sh::Vec3f& at,
                  const ge::render::StrikeRound& round, FxFrame& out);
void portal_warps(const FxScene& l, FxState& s, FxFrame& out);
void step_fx_portals(FxState& s, double t, std::span<const Missile> missiles, FxFrame& out);
void step_fx_effects(const FxScene& l, FxState& s, double t, FxFrame& out);  // world_fx_effects.cpp
void step_fx_lights(const FxScene& l, FxState& s, double t, double dt,
                    FxFrame& out);  // world_fx_lights.cpp
// A flamethrower's fire (world_fx_fire.cpp): a line the rules told, a burning body's flames thrown
// at `at` (engine m), who holds a nozzle, and the frame of it all, after the effects are read.
void take_flame_line(const FxScene& l, FxState& s, const Effect& e, double t);
void throw_burning(const double at[3], FxState& s, effects::Particles& births);
FireHolder fire_holder(const FxScene& l);
void step_fx_fire(const FxScene& l, FxState& s, double t, double dt, FxFrame& out);

namespace detail::world_fx {

constexpr double kUpWay[3] = {0, 1, 0};  // a scripted burst's way where nothing else gives one

void put(const ge::camera::Vec3& v, double out[3]);

// A direction in the map's axes as a unit one in the engine's.
void engine_dir(const sh::Vec3f& d, double out[3]);

// The surface nearest `at` (map units) within kNearSurfaceU along the six axes: its normal (out of
// it, engine axes, unit) and how far off it is (m); false in the open.
constexpr float kNearSurfaceU = 40;

// A map of brushes (the 38 family) has no clip hulls to trace: the face a line through `at` from
// `back` units behind it along `dir` crosses there (face_hit), its normal (engine axes) and how far
// off it `at` is, square to it; `behind`, asked for, as face_hit's.
bool brush_face_near(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& dir, float back,
                     double normal[3], double* off_m, bool* behind = nullptr);

bool surface_near(const LoadedMap& m, const sh::Vec3f& at, double normal[3], double* off_m);
// The same along the way the shot that flew nearest `at` was going, which says which face it met;
// `off_m` is how far off that face `at` is, square to it.
bool struck_along(const LoadedMap& m, const std::unordered_map<int, FxState::Flight>& flights,
                  const sh::Vec3f& at, double normal[3], double* off_m);

// The floor under a hit at `at` (map units) by a round from `shooter`: the first solid a line
// straight down from two units back along the round's line meets, as world y (m); far below when
// none is within kFloorReachU.
constexpr float kFloorReachU = 1024;

// A map point (units) from an engine one (metres).
inline sh::Vec3f map_point(const ge::camera::Vec3& e) {
  const double u = 1 / ge::bsp::kUnitM;
  return {static_cast<float>(e.x * u), static_cast<float>(e.z * u), static_cast<float>(e.y * u)};
}

double floor_under(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& shooter);

int press(FxState& s, const ge::detail::DecalAt& placed);

// The seed of a blast at `at` from what the server sent every viewer: its place, and how many of
// `before` (this level's blasts up to it) went off on that very spot (world_fx_room.cpp).
uint32_t sent_seed(std::span<const sh::Vec3f> before, const sh::Vec3f& at);
// What feels the room for each ball of a blast at `at` (engine m), by r_explosions_bend; empty
// without a map or at 0.
effects::FeelBall room_feeler(const FxScene& l, FxState& s, const double at[3]);

// The player's own arc gun's beam, turned to the aim (cl_fakeshaft): not the grappling beam, not
// a rail's or a bolt's streak, and only with a map to trace and a player to be.
bool turned_own(const FxScene& l, const FxState& s, const HeldBeam& b);

// The edge `b` crossed since last frame, now pointing along `dir` from `from` (map units): kept in
// `b.edges` for its burns (own_beam.hpp's `beam_edge`).
void cross_edge(const FxScene& l, HeldBeam& b, const sh::Vec3f& from, const sh::Vec3f& dir);

}  // namespace detail::world_fx

}  // namespace shooters_edge::client
