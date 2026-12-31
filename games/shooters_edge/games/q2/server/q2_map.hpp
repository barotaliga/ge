// QUAKE II'S MAP AT WORK: the movers and triggers of its maps, run by Quake II runner
// (q2_server.hpp). The facts are the clean-room note's
// (porting/shooters-edge/q2-movers.md); the words a player reads are our own.
//
// - **Movers** (doors, buttons, plats, trains) slide their brush model at a constant speed (the
//   plain move: whole frames of speed × 0.1, then the remainder) or, for a plat, speed up and slow
//   down (the accelerated move, in units per frame). Each frame's push is rounded to eighths; the
//   players riding a mover (standing on it) or in its way move with it. A player that would end in
//   a solid stays where he was when he fits there, else the push is undone and the mover is
//   blocked: it crushes (`dmg`) and a door or plat turns back.
// - **func_door** opens along its angle by its size less `lip`, waits `wait` and closes; it opens
//   by a trigger field round its team (60 units wider in x and y), by a use, or by being shot
//   (with `health`). **func_button** moves in, fires its targets, and comes back after `wait`.
//   **func_plat** rests at the bottom and rises when a player steps into the field above it, waits
//   3 s at the top (held up while someone stands there) and goes down. **func_train** follows its
//   `path_corner`s, its lowest corner on each. **func_wall** toggles, **func_timer** fires on its
//   own.
// - **Triggers**: `trigger_once` and `trigger_multiple` fire their targets when a living player
//   enters them (facing their angle, when they have one); `trigger_relay`, `trigger_always`;
//   `trigger_push` sets a player's velocity; `trigger_hurt` hurts each frame; `misc_teleporter`
//   moves a player to its destination, killing whoever stands there.
// - **Targets**: a use waits `delay`, prints `message` to its activator, removes `killtarget` and
//   uses every entity its `target` names, in map order. `target_changelevel` ends the level (in
//   deathmatch only with `dmflags` 4096), `target_speaker`, `target_explosion`, `target_secret`
//   and `target_goal`.
// - **Quake's maps** (classic remix): a map's own teleporters come with it. Quake's
//   `trigger_teleport` takes a living player or monster whose box meets its brush's (grown a unit
//   a side) to the first entity its `target` names: 27 units over it, turned its way, leaving at
//   300 units/s the way it faces, with no hold, killing whoever stands there. One with a
//   `targetname` works only for 0.2 s after each use.
//   Its doors, buttons and plats arrive in this game's keys (classic/hosted_movers.hpp); a door or
//   a button slides by its brushes' own size, without the 2 units Quake II adds, and a button
//   pushes a player in its way instead of stopping against them.
//
// - **Turning movers**: `func_door_rotating` turns `distance` degrees (90) about its origin by the
//   angular plain move (whole frames, then what is left, so it ends on its angles), on its yaw,
//   roll (64) or pitch (128); `func_rotating` spins at `speed` while on, carrying its riders round
//   and turning their view, crushing what blocks it. A turned brush is traced in its own frame.
// - **Area portals** (`func_areaportal`, by `style`) open while the door that targets them is open;
//   a named `light` with a style of 32 or more switches it on and off by a use.
//
// ge:summary Quake II's movers and triggers: doors, buttons, plats, trains, triggers, targets
// ge:keywords q2 func-door func-button func-plat func-train trigger-multiple trigger-push
// ge:keywords trigger-hurt teleporter target-changelevel use-targets plain-move accelerated-move
// ge:keywords mover-push riders crush killtarget func-door-rotating func-rotating angular-move
// ge:keywords area-portal light-switch light-style
// ge:skill shooter
// ge:test tests/shooters_edge_q2_map_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "shooters_edge/games/q2/defs/q2_move.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

struct Q2Entity;
struct Q2Server;

// The models the map's own points show (the disc of a teleporter, its exits and the deathmatch
// spots), listed before the player's, which stays last.
void map_precache(Q2Server& s);
// Sets up every map entity the runner keeps (movers, triggers, targets): their keys read, their
// places and fields made. After the items; adds the door fields and plat triggers as entities.
void map_spawn(Q2Server& s);

// A player put at `origin` (10 units up), stopped and held 160 ms, facing `angles`; whoever
// stands there is telefragged. A teleporter's pad adds its flashes and sounds round it.
void map_place_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles);
// A living player stood at `origin` as he stood there before, looking and going the same way:
// no lift, no hold and nobody hurt. False when he is not alive.
bool map_stand_player(Q2Server& s, int slot, sh::Vec3f origin, sh::Vec3f angles,
                      sh::Vec3f velocity);

// One rules frame of the map: the delayed uses, the timers, every mover's push and step.
void map_frame(Q2Server& s);

// The triggers and pads player `slot`'s box overlaps after his move, and the door brushes he
// leans on (a door's message).
void map_touch(Q2Server& s, int slot);

// How far a brush trigger's field reaches past its brush, units: its bounds are kept a unit wide,
// and both it and whoever comes by are linked a unit wider again, so a player pressed flat against
// a case with a trigger let into it sets it off (strike's receptacle for the airstrike marker, a
// thirty-second of a unit out of his reach before). One of Quake's teleporters is as its own.
float field_past(const Q2Entity& e);

// An activator that is nobody at all: not a player (-1 is that) and not the entity firing. A
// put-off use handed it says `Think_Delay with no activator` on the console.
inline constexpr int kNoActivator = -1000;

// Uses entity `e`'s targets (its delay, message, killtarget and targets), `activator` a player's
// slot, -1 or kNoActivator.
void map_use_targets(Q2Server& s, int e, int activator);

// Monster `entity` (alive) touching the map: a door's touch field opens the door, unless it says
// NOMONSTER (8); a trigger_multiple with MONSTER (1) fires; a hurt harms it; a push throws it.
void map_monster_touch(Q2Server& s, int entity);
// The triggers, pushes, teleporters and door fields listed into `Q2Server::touch_triggers`.
void map_list_touch(Q2Server& s);

// A blow of `damage` from `attacker` (a slot or -1) to entity `e`: a door or button with health is
// opened or pressed when it reaches 0. False when the entity takes no damage.
// `dir`, `splash` and `point` reach a monster's blow (monster_damage).
bool map_damage(Q2Server& s, int e, int attacker, int damage, sh::Vec3f dir = {},
                bool splash = false, const sh::Vec3f* point = nullptr);

// A teleporter's disc, the pad and its exit alike: the solid box one stands on about its origin.
inline constexpr sh::Vec3f kDiscMins{-32, -32, -24}, kDiscMaxs{32, 32, -16};

// A box swept from `start` to `end` through the map, every solid mover, every teleporter's disc
// when `mask` has the solid bit and, when it has the monster bit, every living monster but map
// entity `skip` (`mask` the contents that stop it). The hit entity is the world row (0 the world,
// a mover's, disc's or monster's row) or -1 for none.
// What is at `p`: the world's contents and every brush mover's that holds it, where it stands now
// (a func_water's water moves with it: base3's tank a button floods). 0 without a map.
int32_t map_contents(const Q2Server& s, sh::Vec3f p);
ge::classic::Q2Trace map_trace(const Q2Server& s, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                               sh::Vec3f end, int32_t mask, int skip = -1);

// Box (`mins`, `maxs`) swept from `start` to `end` into the box `lo`..`hi`: the fraction it enters
// at and the face's normal, or -1 when it misses. Started inside: 0 when it ends inside too, -1
// when it leaves (a box a player or a monster is caught in a fraction is walked out of).
float sweep_box(sh::Vec3f start, sh::Vec3f end, sh::Vec3f mins, sh::Vec3f maxs, sh::Vec3f lo,
                sh::Vec3f hi, sh::Vec3f& normal);

// The world a player's move collides through: the map and the movers.
struct MapWorld {
  const Q2Server* s = nullptr;
  int32_t mask = 0;
  // The entities a move can meet at all, by number in the map's order: a move asks some ten traces
  // and nothing changes between them. More than there is room for: `count` -1, every one asked.
  int count = -1;
  std::array<int32_t, 256> meets = {};
  ge::classic::Q2World world();  // fills the list
};

// A map's text as the player reads it: each backslash-n a new line.
std::string map_text(std::string text);

// The world row of entity `e` (the map's entities follow the world and the players).
int map_row(int e);
// The entity of world row `row`, or -1 when it is no map entity.
int map_entity_of_row(const Q2Server& s, int row);

// The movers' world rows: their places and whether they are shown.
void map_rows(Q2Server& s);
// AREAS (q2_areas.cpp): whether the areas of points `a` and `b` are joined through the open area
// portals (a shut door between them cuts them apart; a map with no areas joins everything); and
// whether a noise at `to` is heard at `from`: `to`'s cluster in `from`'s hearable set, then their
// areas joined.
bool map_areas_connected(const Q2Server& s, sh::Vec3f a, sh::Vec3f b);
bool map_hears(const Q2Server& s, sh::Vec3f from, sh::Vec3f to);
// The areas an eye at `eye` sees into, one bit an area (area n bit n % 8 of byte n / 8): those
// joined to its own; every area when it stands in none (outside or in solid); empty when the map
// has no areas (every area shown).
void map_area_bits(const Q2Server& s, sh::Vec3f eye, std::vector<uint8_t>& out);
// Each area's group over the open portals (bsp/areas.hpp's flood_areas), flooded again when a
// portal changed; empty when the map has no areas.
const std::vector<int32_t>& map_area_groups(const Q2Server& s);

// A kept level read back (q2_save.hpp): every cross-level target not yet fired checks again
// its `delay` from now.
void map_revisit(Q2Server& s);

// Ground Zero's pushers, gravity triggers, barrels and plats (q2_gz_triggers.cpp), each nothing
// outside the pack: a pusher's spawn, its use (true when it was switched), SILENT; a gravity
// trigger's spawn and use (true for any trigger_gravity: its use is done), a player's touch after
// his move; a barrel's liquids each frame; a dead blocker's crush, the rising plats' bad areas, a
// blocked walker's ride (true when it sent a plat its way).
struct Q2Monster;
void gz_push_spawn(Q2Server& s, Q2Entity& e);
bool gz_push_use(Q2Server& s, Q2Entity& e);
bool gz_push_silent(const Q2Server& s, const Q2Entity& e);
void gz_gravity_spawn(const Q2Server& s, Q2Entity& e);
bool gz_gravity_use(Q2Server& s, int i);
void gz_gravity_touch(Q2Server& s, int slot);
void gz_barrel_liquids(Q2Server& s, int i);
void gz_plat_blocked(Q2Server& s, const Q2Entity& plat, int slot);
void gz_plat_areas(Q2Server& s);
bool gz_plat_ride(Q2Server& s, Q2Monster& m, sh::Vec3f move);

}  // namespace shooters_edge::server
