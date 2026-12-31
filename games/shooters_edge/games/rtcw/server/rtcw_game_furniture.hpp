// Return to Castle Wolfenstein's loose furniture in single player: chairs a player shoves about,
// carries as a shield, throws and breaks, and the barrels that blow up (rtcw_game_barrels.hpp).
//
// - **Standing**: a player walking into a chair shoves it ahead with a creak, a character breaks it
//   underfoot. One with nothing under it falls.
// - **Carried**: the use key takes a chair up in the free hand of a player whose gun needs only the
//   other. It stays with its bearer, solid to everyone else, until the key throws it, a kick lands
//   with it, or the bearer dies.
// - **In the air** it breaks on the first thing it can hurt, and hurts it a little. Where it lands
//   it is caught by a player standing there with a free hand; it breaks on anyone else, and on a
//   long flight's end.
// - **Broken** it falls to pieces over a second, then uses what it names, and is gone two seconds
//   later.
//
// ge:summary Return to Castle Wolfenstein's chairs and barrels: shoved, carried, thrown, broken
// ge:keywords rtcw props_chair props_flamebarrel chair barrel furniture push pick-up carry throw
// ge:keywords melee shield break shards kick
// ge:skill shooter
// ge:test tests/rtcw_game_furniture_test.cpp
#pragma once

#include <cstdint>
#include <vector>

#include "shooters_edge/games/rtcw/server/rtcw_entity.hpp"

namespace shooters_edge::server {

struct RtcwGameRules;
struct RtcwSpEntity;

// Single player's type of a thing carried, the flag of a client that carries one, and the event of
// something flying to pieces.
inline constexpr int32_t kRtcwTypeCarried = 32, kRtcwFlagCarries = 0x800, kRtcwSpEventShards = 114;

enum class RtcwFurnitureState : uint8_t { kStands, kCarried, kFlies, kBroken, kGone };
// What it is made of, by the number its pieces are told as.
enum class RtcwStuff : uint8_t { kGlass, kWood, kMetal, kCeramic };

struct RtcwFurniture {
  int32_t entity = 0;
  int32_t due_ms = 0;  // level ms it next acts by itself
  int32_t health = 0;
  int32_t shards = 0;  // how many pieces it goes to
  int32_t frames = 0;  // the last frame of its breaking
  int32_t held_frame = 0;
  int32_t ground = 0;     // what it stands on, kRtcwEntityNone in the air
  int32_t met = -1;       // what it ran into in the air
  int32_t creaks_ms = 0;  // level ms before which it creaks no more
  sh::Vec3f left{};       // where it was thrown from
  RtcwFurnitureState state = RtcwFurnitureState::kStands;
  RtcwStuff stuff = RtcwStuff::kWood;
  bool barrel = false;
  bool released = false;  // carried until its next move, then thrown

  // A barrel's (rtcw_game_barrels.hpp).
  bool slick = false;  // its oil is on the floor
  int32_t dealt = 0, dealt_by = -1;
  int32_t blast_ms = -1, lid_ms = -1, dry_ms = -1, puff_ms = -1;  // level ms each comes (-1: not)
  int32_t puffs = 0;
};

// A jet of flame a map lets fly, by the entity it leaves from.
struct RtcwFireColumn {
  int32_t entity = 0;
  bool wanted = false;  // to be let fly this frame
};

struct RtcwFurnishings {
  std::vector<RtcwFurniture> all;
  std::vector<RtcwFireColumn> columns;
  int32_t carried = -1;  // the entity the player carries
  int32_t broken = 0;
};

// Entity `e.number` set up from its spawn; false when it is no furniture.
bool rtcw_furniture_spawn(RtcwGameRules& r, const RtcwSpEntity& e);
bool rtcw_is_furniture(const RtcwGameRules& r, int32_t entity);
// Whether a blow can do something to `entity`.
bool rtcw_furniture_frail(const RtcwGameRules& r, int32_t entity);
// `damage` dealt to `entity` by `by` (whoever or whatever struck it, the world for a blast); true
// when it is one of those.
bool rtcw_furniture_harm(RtcwGameRules& r, int32_t entity, int32_t by, int32_t damage);
// The client in `slot` has moved, touching these.
void rtcw_furniture_moved(RtcwGameRules& r, int32_t slot, const std::vector<int32_t>& touched);
// The use key, with `ahead` in reach: whether it took a chair up or threw the one carried.
bool rtcw_furniture_ahead(RtcwGameRules& r, const RtcwTrace& ahead, int32_t slot);
// The player's leg out with a chair in its hand: the chair swings with it, and flies off when the
// kick lands.
void rtcw_furniture_swing(RtcwGameRules& r, int32_t frame);
void rtcw_furniture_let_go(RtcwGameRules& r);
// Used by name: true when `entity` answers to it, or is furniture and does not.
bool rtcw_furniture_use(RtcwGameRules& r, int32_t entity);
// Each frame: what stands, flies, is carried or falls to pieces.
void rtcw_furniture_frame(RtcwGameRules& r);

// Its pieces told, flying away from `by` (-1: up).
void rtcw_tell_shards(RtcwGameRules& r, const RtcwFurniture& f, int32_t by);

}  // namespace shooters_edge::server
