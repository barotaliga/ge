// A THROW PICKED BY FLYING IT FIRST: a grenade, a bouncing shell or anything lobbed at a place.
// Aiming at the place itself lands short, bounces back or bursts among friends; here every try is
// flown to where it bursts, through the game's own flight, and the best that harms nobody wrong
// is thrown.
//
// - **The tries** (`pick_throw`): toward the target at a few heights (`ThrowAsk::pitches`), then
//   the best few again a half, a quarter and an eighth of a step above and below, so a coarse
//   list still lands close (`finer`).
// - **Refused** (each with its reason, `ThrowNo`): a flight that never bursts, one whose blast
//   reaches the thrower or a team mate, one that bursts further off the target than is worth it,
//   and one with something solid between the burst and the target.
// - **The best** is the one that bursts nearest to where the target will be, a second in the air
//   counted as so many units off (`per_second`): a target moves on.
// - **A lit grenade** (`burns`): the fuse runs in the hand. It is flown with the fuse it has left
//   and, where it lands with time to spare, kept in the hand (`ThrowPick::hold`) until it would
//   go off just after it lands, never so long that less than `least_fuse` is left.
//
// The game hands in its flight (`fly`), its line of sight (`clear`) and who stands where; no
// number of any game's weapon is written here.
//
// ge:summary A throw picked by flying each height to its burst: friends spared, a lit one held
// ge:keywords bot-throw grenade lob throw-pick foresee-flight burst fuse cook-grenade hold-grenade
// ge:keywords teammate-in-blast self-blast walled-off pick_throw throw_let_go
// ge:skill shooterbots bots
// ge:test tests/shooterbots_throw_pick_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <span>

#include "shooter/vec.hpp"

#include "shooterbots/kit.hpp"

namespace ge::shooterbots {

// How one try flies.
struct ThrowFlight {
  bool bursts = false;  // false: it goes out of the world, or lies there harmless
  Vec3f at = {};        // where it bursts
  float seconds = 0;    // from leaving the hand until then
  float lands = 0;      // from leaving the hand until it first touches something
};

enum class ThrowNo : uint8_t {
  none,       // it is a throw
  dud,        // no try bursts
  far_off,    // none bursts near the target
  own_blast,  // the nearest would reach the thrower
  mates,      // the nearest would reach a team mate
  walled,     // the nearest bursts behind something solid
};
const char* throw_no_name(ThrowNo no);

struct ThrowAsk {
  Vec3f from = {};                    // where it leaves the hand
  Vec3f self = {};                    // the thrower's middle
  Vec3f target = {};                  // the target's middle
  Vec3f target_rate = {};             // units a second the target moves (0: it stays)
  float lead_most = 0.6f;             // seconds its way is believed for at the most
  std::span<const Vec3f> mates = {};  // the team mates' middles
  float blast = 0;                    // how far the blast reaches a body's middle
  float self_spare = 32;              // kept over the blast's reach from the thrower
  float mate_spare = 24;              // and from a team mate
  float worth_within = 0;  // the furthest off the target it is worth throwing (0: half the blast)
  float per_second = 40;   // units off the target a second in the air counts as
  // Pitches tried (degrees, down positive, as a view's); empty: `kThrowPitches`.
  std::span<const float> pitches = {};
  // The try with this view (pitch, yaw, 0) and this much of its fuse left, flown.
  std::function<ThrowFlight(Vec3f angles, float fuse)> fly = {};
  // Whether nothing solid lies between two points.
  std::function<bool(Vec3f a, Vec3f b)> clear = {};
  float fuse = 0;      // seconds it burns from leaving the hand (from lighting, when it `burns`)
  bool burns = false;  // it is lit in the hand, `fuse` what is left
  // Rounds of looks beside the best few tries (0: only the pitches given, so the flights cost the
  // same every time), and whether only the try that bursts nearest is judged: then it is the throw
  // or there is none.
  int32_t finer = 3;
  bool nearest_only = false;
  float after_land = 0.15f;  // seconds it may lie before it goes off
  float least_fuse = 0.7f;   // never kept until less than this is left
};

struct ThrowPick {
  ThrowNo no = ThrowNo::dud;
  Vec3f angles = {};  // the view it is thrown with
  float hold = 0;     // seconds to keep it lit in the hand first
  float off = 0;      // how far off the target it bursts
  ThrowFlight flight = {};
  int32_t flown = 0;  // tries flown
  explicit operator bool() const { return no == ThrowNo::none; }
};

inline constexpr float kThrowPitches[] = {-65, -50, -38, -28, -19, -11, -4, 4, 14, 28};

ThrowPick pick_throw(const ThrowAsk& ask);

// A lit one in the hand, for a game that flies its tries again with the fuse left rather than
// foretell `hold`: let go once the fuse left suits and the throw is good and aimed, and near its
// end whatever, before it goes off in the hand.
struct ThrowHeld {
  float suits = 2.3f;
  float last = 0.9f;
};
constexpr bool throw_let_go(const ThrowHeld& held, float fuse_left, bool good, bool aimed) {
  return fuse_left <= held.last || (fuse_left <= held.suits && good && aimed);
}

}  // namespace ge::shooterbots
