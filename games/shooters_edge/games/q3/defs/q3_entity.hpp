// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// ONE ENTITY OF QUAKE III ARENA'S RULES, in three parts.
//
// - **What clients are told** (`s`, shooters_edge/games/q3/defs/q3_state.hpp): the record the wire
// sends.
// - **What the server reads** (`r`, `Q3Shared`): whether the entity is linked into the entity
//   space, who may be sent it (`sv_flags`, `single_client`), its box and contents, its place as
//   the rules know it this frame (`origin`, `angles`: the state's trajectory worked out), the
//   absolute box the space keeps, and the owner a trace passes with it.
// - **What only the rules keep**: the rest. What an entity DOES is named by small enums (its
//   think, its touch, its use, its pain, its death, a mover's arrival and its being blocked), run
//   by one switch each in the file that owns the behaviour, so an entity is plain data: copied,
//   saved and compared whole. Entities name each other by number (-1: none); the texts a map
//   gives one (`class_name`, `target` ...) are views into the level's own text store.
//
// ge:summary One entity of Quake III Arena's rules: the wire state, the server's part, the rules'
// ge:keywords q3 q3-entity entity-shared sv-flags linked contents absmin absmax owner think touch
// ge:keywords use pain die reached blocked mover-state physics-object free-after-event
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_space_test.cpp
#pragma once

#include <cstdint>
#include <string_view>

#include "shooter/hit_rules.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"

namespace ge::classic {
struct Q3OtherBounce;  // q3_arms.hpp
}  // namespace ge::classic

namespace shooters_edge::server {

namespace gc = ge::classic;
namespace sh = ge::shooter;

// Who an entity is sent to, and how the server treats it (`Q3Shared::sv_flags`).
inline constexpr int32_t kQ3SvNoClient = 0x1,  // sent to no client, whatever its effects
    kQ3SvClientMask = 0x2,         // sent to the clients below 32 whose bits `single_client` holds
    kQ3SvBot = 0x8,                // a bot's player
    kQ3SvBroadcast = 0x20,         // sent to every client
    kQ3SvPortal = 0x40,            // a second view from `origin2` joins a snapshot
    kQ3SvUseCurrentOrigin = 0x80,  // culled by `r.origin`, not `s.origin`
    kQ3SvSingleClient = 0x100,     // sent to `single_client` alone
    kQ3SvNoServerInfo = 0x200,     // a player told no change of the server info
    kQ3SvNotSingleClient = 0x800;  // sent to all but `single_client`

// `s.solid` of an entity whose box is a brush model's.
inline constexpr int32_t kQ3SolidBrushModel = 0xffffff;

struct Q3Shared {
  bool linked = false;     // in the entity space
  int32_t link_count = 0;  // times linked
  int32_t sv_flags = 0;
  int32_t single_client = 0;
  bool brush_model = false;  // its box is inline model `s.model`'s brushes, not `mins`/`maxs`
  sh::Vec3f mins, maxs;
  int32_t contents = 0;
  sh::Vec3f absmin, absmax;  // set by the link: the box in the world, a unit wider each way
  sh::Vec3f origin, angles;  // where it is this frame
  int32_t owner = gc::kQ3EntityNone;
};

// What an entity does when its `next_think` comes.
enum class Q3Think : uint8_t {
  none,
  free,             // the entity is removed
  body_sink,        // a corpse sinks into the floor
  item_finish,      // an item settles on the floor a frame after the map starts
  item_respawn,     // a taken item comes back
  missile_explode,  // a grenade's fuse, a rocket's end of flight
  weapon_hook,      // a grapple pulls
  multi_wait,       // a trigger may fire again
  always_fire,      // trigger_always
  aim_at_target,    // a jump pad works out its launch
  timer,            // func_timer
  delay,            // target_delay
  laser_start,
  laser,
  location_link,
  portal_locate,
  shooter_finish,
  mover_return,         // a door or a button goes back
  mover_spawn_trigger,  // a door makes its trigger field
  mover_match_team,
  train_setup,       // a train finds its corners
  train_next,        // a train's wait at a corner is over
  secret_next,       // a secret door's rest between two legs is over
  team_return_flag,  // a dropped flag goes home
  obelisk_regen,     // an obelisk grows back some health
  obelisk_respawn,   // a destroyed obelisk stands again
  mine_arm,          // a stuck mine starts watching
  mine_burst,        // a mine goes off where it is
  mine_on_player,    // a mine stuck on a player goes off on him
  kamikaze,          // a kamikaze's blast grows, a tenth of a second at a time
  kamikaze_timer,    // a dead holder's kamikaze goes off
  portal_open,       // a portal's way in starts to work
  podium_place,      // the single-player winners' stand is put before the view again
  podium_celebrate,  // the winner on the stand gestures
  podium_rest,       // the winner's gesture is over
  count
};

enum class Q3Touch : uint8_t {
  none,
  item,
  multi,
  push,
  teleport,
  hurt,
  door_trigger,
  plat_center,
  plat,
  button,
  obelisk,       // a harvest's base: cubes brought in
  mine_trigger,  // the room a mine watches
  portal,        // a portal's way in
  tech,          // one of Quake II's techs (classic remix)
  count
};

enum class Q3Use : uint8_t {
  none,
  item,
  multi,
  hurt,
  timer,
  push,
  give,
  remove_powerups,
  delay,
  score,
  print,
  speaker,
  laser,
  teleporter,
  relay,
  kill,
  shooter,
  mover,        // a door, a platform, a button: start moving
  secret_door,  // a secret door at home sets off
  count
};

enum class Q3Die : uint8_t { none, player, body, obelisk, mine, portal, count };
enum class Q3Reached : uint8_t { none, mover, train, secret_door, count };
enum class Q3Blocked : uint8_t { none, door, count };

// A mover's place on its way between its two ends.
enum class Q3MoverAt : uint8_t { first = 0, second, to_second, to_first };

// The rules' own flags on an entity.
inline constexpr int32_t kQ3FlGodMode = 0x10, kQ3FlNoTarget = 0x20, kQ3FlTeamSlave = 0x400,
                         kQ3FlNoKnockback = 0x800, kQ3FlDroppedItem = 0x1000, kQ3FlNoBots = 0x2000,
                         kQ3FlNoHumans = 0x4000, kQ3FlForceGesture = 0x8000;

struct Q3Ent {
  gc::Q3EntityState s{};
  Q3Shared r{};

  bool in_use = false;
  bool is_client = false;   // one of the first `max_clients`: its player is `Q3Game::client_of`
  bool never_free = false;  // a body-queue corpse: freeing only unlinks it
  std::string_view class_name;
  int32_t spawn_flags = 0;
  int32_t flags = 0;
  std::string_view model, model2;
  int32_t free_time = 0;   // level time it was freed
  int32_t event_time = 0;  // an event set then is cleared `kQ3EventValidMs` later
  bool free_after_event = false, unlink_after_event = false;
  bool physics_object = false;  // falls and is carried by movers (items)
  float physics_bounce = 0;
  int32_t clip_mask = 0;  // what stops it when it moves

  // Movers.
  Q3MoverAt mover_at = Q3MoverAt::first;
  int32_t sound_first = 0, sound_to_second = 0, sound_to_first = 0, sound_second = 0,
          sound_loop = 0;
  int32_t parent = -1;
  int32_t next_train = -1, prev_train = -1;
  sh::Vec3f pos1, pos2;
  sh::Vec3f pos3;  // a secret door's far place (home `pos1`, aside `pos2`)

  std::string_view message;
  int32_t timestamp = 0;
  float angle = 0;
  std::string_view target, target_name, team, shader_name, shader_new_name;
  int32_t target_ent = -1;
  float speed = 0;
  sh::Vec3f move_dir;

  int32_t next_think = 0;
  Q3Think think = Q3Think::none;
  Q3Reached reached = Q3Reached::none;
  Q3Blocked blocked = Q3Blocked::none;
  Q3Touch touch = Q3Touch::none;
  Q3Use use = Q3Use::none;
  Q3Die die = Q3Die::none;

  int32_t pain_debounce_time = 0, fly_sound_debounce_time = 0, last_move_time = 0;
  int32_t health = 0;
  bool take_damage = false;
  int32_t damage = 0, splash_damage = 0, splash_radius = 0;
  // A missile of another game's weapon: the hit set it flies, lands and bursts by; null: the
  // game's own.
  const ge::shooter::HitRules* hits = nullptr;
  // Another game's grenade: how it comes off a wall (null: the game's own, by its flags).
  const ge::classic::Q3OtherBounce* other_bounce = nullptr;
  bool lent_hook = false;  // Quake II's hook thrown from a key (classic remix, q3_flag_things.hpp)
  int32_t knock = -1;      // a missile's own hit pushes by these points (below 0: its damage)
  // Quake II's BFG ball: its lasers next strike at this level time (0: not a ball), and it
  // bursts on all its owner and it can both see.
  int32_t lasers_at = 0;
  int32_t means = 0,
          splash_means = 0;  // how a kill by it is told (shooters_edge/games/q3/defs/q3_arms.hpp)
  int32_t count = 0;
  // A kamikaze's blast and its shock wave pass over an entity they reached until these times.
  int32_t kamikaze_hit_until = 0, kamikaze_shock_until = 0;
  int32_t chain = -1, enemy = -1, activator = -1;
  int32_t team_chain = -1, team_master = -1;
  int32_t water_type = 0, water_level = 0;
  int32_t noise = 0;  // a sound's index
  float wait = 0, random = 0;
  int32_t item =
      0;  // its row of the item table (shooters_edge/games/q3/defs/q3_items.hpp); 0: not an item
};

}  // namespace shooters_edge::server
