// THE FLAMETHROWERS' FIRE AS THE CLIENT THROWS IT: the same stream the server judges by
// (genres/shooter/flame_stream.hpp), thrown again here from what
// the rules tell. The rules send a line for each flame they light (`ge_flame`: the nozzle, and
// where the fire would end in the open) and nothing after it; between two lines the nozzle goes
// with whoever holds it. A nozzle not told for `kNozzleHeldS` has been let go.
//
//   tell_fire(f, e.entity, e.at, e.end, t)              each line as it comes
//   step_fire(f, world_hull, t, follow)                 once a frame; then f.stream is this frame's
//
// Denser than the rules' (a flame each `kPictureGapU` units), so it reads as a jet; where a flame
// is, how wide and what it does at a wall are the law's, the same. No GPU: the picture of it is
// world_fx_fire.cpp's.
//
// HEARD (`hum_fire`, drawn_sounds.hpp): each jet roars from the point of it nearest the listener,
// so one swept past is loud as it passes, and swells as it fills; a body the rules say is burning
// (`tell_burning`) crackles until they stop saying so. The game's own torch recording is the
// sound of both.
//
// ge:summary The client's own throw of a flamethrower's fire, from the nozzles the rules tell
// ge:keywords thrown-fire flamethrower ge_flame nozzle tell_fire step_fire flame-stream
// ge:keywords hum_fire tell_burning fire-sound burning-sound
// ge:skill shooter render
// ge:test tests/shooters_edge_q1_flamethrower_test.cpp
#pragma once

#include <functional>
#include <vector>

#include "shooter/flame_stream.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/client/sound/drawn_sounds.hpp"

namespace shooters_edge::client {

inline constexpr double kNozzleHeldS = 0.16;  // over a row's 0.1 s between flames
inline constexpr float kPictureGapU = 7;
// How long a flame burns and how wide the fire is at its end, a share of its reach: the line tells
// its reach alone, so a row that fires `flame` keeps near these.
inline constexpr float kPictureLifeS = 0.9f, kPictureWide = 0.22f;

struct FireNozzle {
  int holder = 0;          // the entity, or below 0 one of our own numbers (a line with no entity)
  ge::shooter::Vec3f at;   // as told
  ge::shooter::Vec3f way;  // as told, length one
  ge::shooter::Vec3f stood;  // where its holder was when it was told
  bool known = false;        // `stood` is known
  float reach = 0;           // u
  double told_s = 0;
};

inline constexpr double kBurningHeldS = 0.25;  // over the rules' 0.1 s between tellings

struct BurningBody {
  int number = 0;  // ours: the rules name none
  ge::shooter::Vec3f at{};
  double lit_s = 0, told_s = 0;
};

struct ThrownFire {
  std::vector<FireNozzle> nozzles;
  ge::shooter::FlameStream stream;
  int unnamed = 0;  // the last number given to a nozzle with no entity
  std::vector<BurningBody> burning;
  int burnt = 0;  // the last number given to a burning body
};

// Where a holder is now, map units: false when the client has no such body.
using FireHolder = std::function<bool(int holder, ge::shooter::Vec3f& at)>;

// A line as it came: `entity` 0 when the message names none (it is then told apart by its place).
void tell_fire(ThrownFire& f, int entity, ge::shooter::Vec3f from, ge::shooter::Vec3f to, double t,
               const FireHolder& holder);

// The fire at the moment `t`, stopped by `world` (null: by nothing).
void step_fire(ThrownFire& f, const ge::shooter::Hull* world, double t, const FireHolder& holder);

// A body burning at `at` as the rules told at `t`: the one told near there before, or another.
void tell_burning(ThrownFire& f, ge::shooter::Vec3f at, double t);
// This frame's fire told to `into`, for a listener at `ear`.
void hum_fire(ThrownFire& f, ge::shooter::Vec3f ear, double t, DrawnSounds& into);

}  // namespace shooters_edge::client
