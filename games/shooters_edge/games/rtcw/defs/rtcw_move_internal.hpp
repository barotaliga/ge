// ONE STEP OF RETURN TO CASTLE WOLFENSTEIN'S MOVE, as its files share it (rtcw_move.cpp, the
// order; rtcw_move_ways.cpp, the ways of moving; rtcw_move_ground.cpp, the ground, the ladder,
// landings and footsteps). Not part of the public API.
//
// The body half is the game's: what the player wants, the stamina, the lean, the ladder, the
// timers, the sounds. It meets the kit twice: the move core (gen3/body_move.hpp) for the view,
// the water's depth, friction, the wish and its pull; and the shooter's collision set
// (shooter/collision_sets.hpp) for the slide and the ground, with the game's own step up on top
// of the set's slide.
//
// Precision: the game's code runs natively, so a double enters wherever its arithmetic names
// one (a constant with a decimal point and no `f`, a square root) and the result is rounded to
// float where it is kept; everything else is a 32-bit float operation in the order written. Where
// the kit's float form of a step would round differently, the step is written here.
//
// ge:summary Return to Castle Wolfenstein's move: the step its files share and each release's
// ge:summary numbers
// ge:keywords rtcw rtcw-move step release-numbers ladder lean sprint exert collision-set
// ge:skill classic shooter move
// ge:test tests/rtcw_move_test.cpp
#pragma once

#include "shooters_edge/games/rtcw/defs/rtcw_built.hpp"

#include <cstdint>
#include <initializer_list>

#include "shooter/collision.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_move.hpp"

namespace ge::classic::detail::rtcw_move {

// Each release's own numbers where the two differ; -1: the release has no such thing.
struct ReleaseNumbers {
  int32_t exert_event;  // the first of the three breaths
  int power_no_fatigue, pers_mounted, item_binoculars;
  int32_t venom, venom_full, panzerfaust, flamethrower;
  int32_t grenade, pineapple, dynamite, dynamite_two;
  int32_t sniper_rifle, snooper_scope, fg42_scope;
  int32_t heinrich, super_soldier, proto_soldier, helga, fem_zombie;
  int32_t weapon_binoculars;  // the weapon the body is told it holds while zoomed
  int32_t firing_state;       // the weapon's state while it fires
  int32_t jump_wait_ms;       // the least time between two jumps (single player: the campaign's)
  float lean_in_ms, lean_out_ms;
  Vec3f lean_mins, lean_maxs;
};
const ReleaseNumbers& numbers_of(RtcwRelease release);

// The move's constants.
inline constexpr float kStopSpeed = 100, kAccelerate = 10, kAirAccelerate = 1, kWaterAccelerate = 4,
                       kSlimeAccelerate = 2, kFlyAccelerate = 8;
inline constexpr float kFriction = 6, kWaterFriction = 1, kSlimeFriction = 1, kFlightFriction = 3,
                       kLadderFriction = 14, kSpectatorFriction = 5;
inline constexpr float kSwimScale = 0.5f, kSlimeSwimScale = 0.3f;
inline constexpr float kOverclip = 1.001f;
inline constexpr float kStep = 18;
inline constexpr float kJumpVelocity = 270;
inline constexpr int32_t kEfDead = 0x1, kEfCrouching = 0x20, kEfMountedGun = 0x40,
                         kEfFiring = 0x100, kEfBreath = 0x400, kEfMelee = 0x800, kEfTalk = 0x1000,
                         kEfZooming = 0x400000, kEfCigarette = 0x4000000;
inline constexpr int32_t kAllTimes =
    kRtcwFlagTimeWaterJump | kRtcwFlagTimeLand | kRtcwFlagTimeKnockback | kRtcwFlagTimeLoad;
inline constexpr int kPowerFlight = 6;
inline constexpr int32_t kSurfNoDamage = 0x1, kSurfSlick = 0x2, kSurfMetal = 0x1000,
                         kSurfNoSteps = 0x2000, kSurfWood = 0x40000, kSurfGrass = 0x80000,
                         kSurfGravel = 0x100000, kSurfSnow = 0x400000, kSurfRoof = 0x800000,
                         kSurfCarpet = 0x2000000, kSurfMonsterSlick = 0x4000000;
inline constexpr int32_t kEvFootstep = 1, kEvFootstepMetal = 2, kEvFootstepWood = 3,
                         kEvFootstepGrass = 4, kEvFootstepGravel = 5, kEvFootstepRoof = 6,
                         kEvFootstepSnow = 7, kEvFootstepCarpet = 8, kEvFootSplash = 9,
                         kEvSwim = 11, kEvStep4 = 12, kEvFallShort = 16, kEvFallDie = 19,
                         kEvFallHurt10 = 20, kEvFallHurt15 = 21, kEvFallHurt25 = 22,
                         kEvFallHurt50 = 23, kEvJump = 25, kEvWaterTouch = 26, kEvWaterLeave = 27,
                         kEvWaterUnder = 28, kEvWaterClear = 29;
inline constexpr int32_t kTeamSpectator = 3;
inline constexpr int32_t kPersTeam = 3;  // the slot of persistant[] that holds the team
inline constexpr int32_t kFallen = 17;   // the movetype a dead multiplayer body plays

struct Step {
  RtcwPlayerState& ps;
  RtcwMoveKeep& keep;
  RtcwMove& m;
  const RtcwWorld& world;
  const RtcwMoveRules& rules;
  const ReleaseNumbers& n;
  // The step's own, zero at its start.
  Vec3f forward{}, right{}, up{};  // the view's axes
  int32_t msec = 0;
  float seconds = 0;
  bool dummy = false;         // a cast's look-ahead: no clock clamp, view, timers or hands
  bool walking = false;       // on ground flat enough to stand on
  bool ground_plane = false;  // a plane under the feet, walkable or not
  bool ladder = false;        // climbing
  bool onto_ladder = false;   // pulled flat against the rungs
  Vec3f ladder_normal{};
  RtcwTrace ground{};
  Vec3f previous_origin{}, previous_velocity{};
  int32_t previous_water_level = 0;
  ge::shooter::CollideBody body{};

  bool multi() const { return rules.release == RtcwRelease::kMulti; }
  bool campaign() const { return rules.game_type == kRtcwGameSingle; }
  bool cast() const { return ps.ai_character != 0; }
  // Another game's movement under a player on his feet, in the air or down; null: the game's own.
  const RtcwWornMove* worn_ground() const {
    const bool walks = ps.move_type == kRtcwMoveNormal || ps.move_type == kRtcwMoveDead;
    return walks && !cast() && ps.powerups[kPowerFlight] == 0 ? m.physics : nullptr;
  }
  // The same for how fast he goes: a ladder is climbed as this game climbs one.
  const RtcwWornMove* worn() const { return ladder ? nullptr : worn_ground(); }
  // The player's box from `start` to `end`.
  RtcwTrace trace(Vec3f start, Vec3f end) const {
    return world.trace(world.ctx, start, m.mins, m.maxs, end, ps.client, m.trace_mask);
  }
  int32_t contents(Vec3f point) const { return world.contents(world.ctx, point, ps.client); }
  void event(int32_t e, int32_t parm = 0) const { rtcw_add_event(ps, e, parm); }
  void body_event(int32_t e, bool keep_going, bool force) const {
    if (m.anim.event != nullptr) m.anim.event(m.anim.ctx, ps, e, keep_going, force);
  }
  // A dead body plays nothing but multiplayer's fallen clips.
  int32_t body_move(int32_t movetype) const {
    if ((ps.entity_flags & kEfDead) && movetype != kFallen) return -1;
    return m.anim.move != nullptr ? m.anim.move(m.anim.ctx, ps, movetype) : -1;
  }
  void condition(int32_t cond, int32_t value) const {
    if (m.anim.condition != nullptr) m.anim.condition(m.anim.ctx, ps.client, cond, value);
  }
};

// True when `w` is one of `list` (-1 in the list stands for no such thing and never matches).
inline bool one_of(int32_t w, std::initializer_list<int32_t> list) {
  for (const int32_t x : list)
    if (x >= 0 && w == x) return true;
  return false;
}

// An angle in degrees brought into one turn through the 16-bit turn the wire carries, then
// into (-180, 180].
inline float half_turn(float degrees) {
  const auto turns = static_cast<int32_t>(static_cast<double>(degrees) * (65536 / 360.0));
  auto a = static_cast<float>((360.0 / 65536) * (turns & 65535));
  if (a > 180.0) a = static_cast<float>(a - 360.0);
  return a;
}

// A command's byte-sized wish read as a whole number.
inline int32_t wide(int32_t wish) { return wish; }

inline Vec3f vec(const float v[3]) { return {v[0], v[1], v[2]}; }
inline void put(float v[3], Vec3f x) {
  v[0] = x.x;
  v[1] = x.y;
  v[2] = x.z;
}

// THE WAYS OF MOVING (rtcw_move_ways.cpp).
void friction(Step& s);
float command_scale(Step& s, RtcwCommand& cmd);
void fly_move(Step& s);
void noclip_move(Step& s);
void ladder_move(Step& s);
void water_jump_move(Step& s);
void water_move(Step& s);
void walk_move(Step& s);
void air_move(Step& s);
void dead_move(Step& s);

// THE GROUND AND WHAT HAPPENS ON IT (rtcw_move_ground.cpp).
// The box carried by its velocity for the step, sliding along what it meets and stepping up a
// ledge; the game's own steps up in every medium but water.
void carry(Step& s, ge::shooter::CollideMedium medium, bool gravity);
void find_ground(Step& s);
void check_ladder(Step& s);
void jump_animation(Step& s, bool force);
void crash_land(Step& s);
void footsteps(Step& s);
void water_events(Step& s);
void exert(Step& s);
void touch(RtcwMove& m, int32_t entity);
int32_t footstep_for_surface(const Step& s);

}  // namespace ge::classic::detail::rtcw_move
