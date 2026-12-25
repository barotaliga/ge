// QUAKE'S AND QUAKE II'S MONSTERS IN THE PLACE OF THIS GAME'S ENEMIES (classic remix's
// `cr_monsters q1|q2`, the server's `sv_monsters`): which monster stands for which character, and
// each one whole: its health, its speeds, its blows and shots with their timing, its cries, its
// frames and the test it decides to attack by.
//
//   const int32_t guest = rtcw_guest_for("q2", character, weapon);  // 0: he stays himself
//   const RtcwGuest& g = rtcw_guest(guest);
//   const int32_t attack = rtcw_guest_picks(guest, view, dice);     // -1: it goes on closing in
//
// - **A guest** keeps the place of the character it stands for: his spawner, name, side, script
//   and targets, so a level's story and its counts go on. Those the story names stay themselves
//   (Heinrich, Helga, the player's own side): `rtcw_guest_for` has no guest for them.
// - **The numbers** come from the two games' own rosters (their `defs/`), turned into
//   milliseconds and shares of the way forward here, so nobody above this file reads those; the
//   table is empty in a build without the games.
// - **The choice**: Quake's monsters by Quake's tests and Quake II's by its own, asked ten times a
//   second as those games do, at this game's skill (its four are theirs).
// - **Quake's walking dead** falls and gets up again as this game's does and stays down in the
//   end: in Quake only a blast ends it, and a level here may hold a dozen and no blast.
//
// ge:summary Quake's and Quake II's monsters in the place of this game's enemies, as rows
// ge:keywords rtcw classic-remix cr_monsters sv_monsters worn-casts guest rtcwguest
// ge:keywords rtcw_guest_for rtcw_guest_picks monster-roster stand-in enemy-swap
// ge:skill classic shooter
// ge:test tests/rtcw_worn_casts_test.cpp
#pragma once

#include "shooters_edge/rtcw/defs/rtcw_built.hpp"

#include <array>
#include <cstdint>
#include <string_view>

#include "core/prng.hpp"
#include "shooters_edge/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/rtcw/defs/rtcw_charges.hpp"

namespace ge::classic {

// A run of a model's frames, ten a second; `last` under 0: it has none.
struct RtcwGuestRun {
  int32_t first = 0, last = -1;
  bool set() const { return last >= first; }
  int32_t count() const { return last - first + 1; }
};

enum class RtcwGuestHit : uint8_t {
  kNone,
  kBlow,   // a hand, a blade or a club within reach
  kLines,  // rounds, pellets, a rail or a bolt of lightning: they strike at once
  kSent,   // it flies
  kLeap,   // the monster itself does, and hurts what it strikes
};

struct RtcwGuestAttack {
  std::string_view cry;         // as it begins
  std::string_view shot;        // as each blow or shot leaves
  std::string_view model;       // what it sends
  RtcwCharge charge;            // and how that behaves (kSent)
  int32_t least = 0, most = 0;  // the damage of a blow, a line or a strike
  int32_t kick = 0;             // the speed a blow gives the body; under 0 it pulls
  int32_t lines = 1;
  float aim_across = 0, aim_up = 0;  // how far one shot's aim strays, a share of the way
  float across = 0, up = 0;          // and each of its lines beside
  float lift = 0;                    // thrown this fast upwards as well; a leap's speed up
  int32_t windup_ms = 300, every_ms = 0, recover_ms = 300;
  int32_t shots_least = 1, shots_most = 1;
  int32_t loop_ms = 0;            // from its first shot until it starts to recover, or goes on
  float again = 0;                // the chance of another loop
  int32_t again_most = 0;         // loops more at the most; 0: no limit
  int32_t again_shots = 0;        // of a later loop; 0: as many as the first
  int32_t again_skill = 0;        // the least skill that goes on
  float closest = 0;              // it holds its fire nearer than this
  float reach = 0;                // its lines go no farther; 0: as far as a round does
  float lead_s = 0;               // it aims this far along the enemy's motion
  int32_t early_ms = 0;           // it took its aim this long before the shot
  int32_t follow = -1;            // the attack that follows one that landed
  std::array<float, 3> muzzle{};  // ahead, right, up of its middle
  RtcwGuestRun run;               // its frames
  int32_t held = -1;              // the frame it holds through the loop
  RtcwGuestHit hit = RtcwGuestHit::kNone;
  bool pierces = false;  // through every body on the way
  bool bolt = false;     // its lines are seen as lightning, a rail's as a rail
};

inline constexpr int32_t kRtcwGuestBlows = 2;  // attacks 0 and 1 are blows, 2 to 4 are not
inline constexpr int32_t kRtcwGuestAttacks = 5;
inline constexpr float kRtcwGuestReach = 80;  // a blow's, from middle to middle

struct RtcwGuest {
  std::string_view name;  // its class in its own game
  std::string_view game;  // "q1" or "q2"
  std::string_view model;
  std::array<std::string_view, 4> sights;  // one of the set ones
  std::array<std::string_view, 2> pains;
  std::array<std::string_view, 2> deaths;
  std::string_view gibbed;  // as it comes apart; empty: this game's
  std::array<RtcwGuestAttack, kRtcwGuestAttacks> attacks;
  int32_t health = 0;
  int32_t gib = 0;   // thrown apart at this health or under it
  int32_t skin = 0;  // the model's
  float walk = 0, run = 0;
  float floor = -24;  // where its model has its feet, from the model's middle
  RtcwGuestRun stand, walks, runs;
  std::array<RtcwGuestRun, 3> flinches;
  std::array<RtcwGuestRun, 6> falls;
  RtcwGuestRun rises;  // up again, for one that gets up
};

// The guest that stands for `character` holding `weapon` where the server's `sv_monsters` is
// `game`; 0 when he stays himself.
int32_t rtcw_guest_for(std::string_view game, RtcwCastCharacter character, int32_t weapon);
int32_t rtcw_guest_count();                  // guests are 1 to this
const RtcwGuest& rtcw_guest(int32_t guest);  // an empty row for a number that names none
// The guest of that class; 0 when there is none.
int32_t rtcw_guest_named(std::string_view name);

// What it knows of its enemy as it asks itself whether to attack.
struct RtcwGuestView {
  float away = 0;           // from middle to middle
  float eyes = 0;           // from eye to eye
  float ground = 0;         // across the ground
  float feet = 0, top = 0;  // its own
  float his_feet = 0, his_height = 0;
  int32_t skill = 0;
  bool clear = false;  // nothing between its eye and him
  bool faces = false;  // it looks his way
  bool ready = false;  // the wait since its last shot is over
};
// The attack it begins now, or -1. `wait_ms` is then how long until it is ready again, counted from
// now; it is left alone where nothing was decided.
int32_t rtcw_guest_picks(int32_t guest, const RtcwGuestView& view, ge::core::Rng& dice,
                         int32_t& wait_ms);
// Whether attack `attack` goes round again after `loops` more loops already.
bool rtcw_guest_goes_on(int32_t guest, int32_t attack, int32_t loops, const RtcwGuestView& view,
                        ge::core::Rng& dice);

// What a blow of `damage` that left it `health` does to it.
struct RtcwGuestFlinch {
  std::string_view cry;  // empty: none
  RtcwGuestRun run;      // unset: it does not flinch
  int32_t held_ms = 0;   // it does nothing else for this long
  int32_t wait_ms = 0;   // it feels nothing more for this long
};
RtcwGuestFlinch rtcw_guest_flinches(int32_t guest, int32_t damage, int32_t health, int32_t skill,
                                    ge::core::Rng& dice);

// A missile a guest sent carries this with the guest and its attack in its entity's
// `damage_flags`: whoever draws it knows it by that.
inline constexpr int32_t kRtcwGuestMissile = 0x1000;
constexpr int32_t rtcw_guest_missile(int32_t guest, int32_t attack) {
  return kRtcwGuestMissile + guest * kRtcwGuestAttacks + attack;
}
// A guest's rail or bolt of lightning, told as an event of this number, one the game itself does
// not use: from `origin2` to `origin`, by `other_entity`; a bolt where `frame` is 1.
inline constexpr int32_t kRtcwEventGuestLine = 170;
// The attack that sent it; null for a missile of anyone else's.
const RtcwGuestAttack* rtcw_guest_sender(int32_t damage_flags);

// A save names a guest's missile in the air with one number, above every worn weapon's.
inline constexpr int32_t kRtcwGuestCharges = 2000;
int32_t rtcw_guest_charge_number(const RtcwCharge* charge);  // 0: no guest's
const RtcwCharge* rtcw_guest_charge(int32_t number);         // null: names none

}  // namespace ge::classic
