// WHAT BREAKS in Return to Castle Wolfenstein's campaign: the map's crates, panes, planks and
// walls (`func_explosive`), brushes that stand until something breaks them and then go to pieces
// at the client.
//
// - **Spawn** (`rtcw_break_spawn`): its health (100; 0: nothing shot at it breaks it), what may
//   hurt it (anything; explosives only; dynamite only, by its flags), what it is made of, how much
//   of it flies, and the sound it goes with, all kept for the client on its entity. One that
//   starts unseen is out of the space until something names it.
// - **Broken** by a blow that takes the last of its health (`rtcw_break_harm`), by a body that
//   touches one meant to give way, or by whatever names it (`rtcw_break_use`). It then can be hurt
//   no more, its own charge goes off (`dmg`, felt 40 units further than it is strong), what it
//   names is used, and it says so to every client who sees it. It stands a tenth of a second more,
//   and `wait` seconds if the map asks (for good with -1).
// - **A missile** that meets one breaks through only what its strike can break outright
//   (`rtcw_break_struck`): a rocket nearly anything, a grenade only the frailest pane; a round goes
//   on through what it breaks.
//
// Naming (`rtcw_use_named`) reaches other breakables, doors and the map's effects (a puff, a
// blast). Doors are left in `RtcwBreaks::doors` for the rules to open; anything else named is
// counted.
//
// Not yet: the way a character's path is freed where one stood, and the crosshair's hint over it.
//
// ge:summary Return to Castle Wolfenstein's breakable brushes and what a thing names: health, what
// ge:summary hurts them, breaking, their own blast
// ge:keywords rtcw breakable func_explosive crate glass pane break debris target targetname
// ge:keywords target_effect use-targets explosive-only dynamite-only
// ge:skill shooter
// ge:test tests/rtcw_game_breaks_test.cpp
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "shooters_edge/rtcw/server/rtcw_entity.hpp"
#include "shooters_edge/rtcw/server/rtcw_game_doors.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpEntity;

inline constexpr int32_t kRtcwTypeBreakable = 12;
// Single player's events of one going to pieces, and of a map's effect.
inline constexpr int32_t kRtcwSpEventBreak = 101, kRtcwSpEventEffect = 102;
// The config text of the first sound a client is to load, less one.
inline constexpr int32_t kRtcwSpTextSounds = 288, kRtcwSpTextModels = 32;

enum class RtcwBreakState : uint8_t { kUnseen, kWhole, kBroken, kGone };
// What it can be hurt by.
enum class RtcwBreakBy : uint8_t { kAnything, kExplosives, kDynamite };

struct RtcwBreakable {
  int32_t entity = 0;
  RtcwBreakState state = RtcwBreakState::kWhole;
  RtcwBreakBy by = RtcwBreakBy::kAnything;
  bool gives_way = false;  // to a touch
  bool light = false;      // its pieces fall slowly
  int32_t health = 0;      // left; none to begin with: no blow breaks it
  bool tough = false;      // it had none to begin with
  int32_t blast = 0;       // its own charge
  int32_t mass = 0, stuff = 0;
  float wait = 0;        // seconds it lies there broken; below 0 for good
  int32_t goes_ms = -1;  // broken: level time it is taken away (-1: never)
  std::string target;    // what it uses as it breaks
};

struct RtcwDoorNamed {
  int32_t entity = 0;
  int32_t by = -1;  // the thing that names it
  int32_t user = -1;
  RtcwDoorManner manner = RtcwDoorManner::kPlain;
};

struct RtcwBreaks {
  std::vector<RtcwBreakable> all;
  // How what is being used now was: the doors it names open so.
  RtcwDoorManner manner = RtcwDoorManner::kPlain;
  std::vector<RtcwDoorNamed> doors;  // to be opened, for whoever set it off
  int32_t broken = 0;
  int32_t unanswered = 0;  // things named that these rules cannot use yet
};

// Entity `e.number` (its brush model linked) set up from its spawn; false when it is no breakable.
bool rtcw_break_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
// Whether a round or a missile passes on through `entity`: it is a breakable and broken.
bool rtcw_is_broken(const RtcwGameRules& r, int32_t entity);
// Whether one more blow of `damage` would break the breakable `entity`, or it is broken.
bool rtcw_break_nearly(const RtcwGameRules& r, int32_t entity, int32_t damage);
// Whether a blow can do something to `entity`, no body: a breakable, a fitting that can be shot (an
// alarm box, a searchlight), a mounted gun, a chair or a barrel.
bool rtcw_break_frail(const RtcwGameRules& r, int32_t entity);
// A blow at `entity`; true when it is one of those, whether or not that blow could hurt it. `with`
// is what struck: the missile, the world for a blast, -1 for the attacker's own hand or gun.
bool rtcw_break_harm(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t damage,
                     int32_t cause, int32_t with = -1);
// A missile of `attacker` met `entity`, able to break through `strength` of health.
void rtcw_break_struck(RtcwGameRules& r, int32_t entity, int32_t attacker, int32_t strength,
                       int32_t cause);
// A body touched `entity`.
void rtcw_break_touch(RtcwGameRules& r, int32_t entity, int32_t body);
// Everything of the map named `name`, but `by` itself, used on behalf of the client `user` (-1:
// nobody's).
void rtcw_use_named(RtcwGameRules& r, std::string_view name, int32_t by, int32_t user);
// The one entity `entity` used so.
void rtcw_use_entity(RtcwGameRules& r, int32_t entity, int32_t user, int32_t by = -1);
// Each frame: the broken whose time is up are taken away.
void rtcw_breaks_frame(RtcwGameRules& r);

}  // namespace shooters_edge::server
