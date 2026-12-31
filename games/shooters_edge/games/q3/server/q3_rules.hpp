// QUAKE III ARENA'S RULES, FILE TO FILE: what the rules' own files call in each other
// (q3_game.hpp says what a server calls and which file owns which part). Nothing outside
// games/shooters_edge/games/q3/server includes this.
//
// ge:summary Quake III Arena's rules' internal calls, file to file: slots, events, spawns, combat
// ge:keywords q3 q3-rules internal pool spawn temp-entity add-event use-targets pick-target
// ge:keywords damage radius-damage player-die touch-item respawn teleport kill-box
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "server/match.hpp"
#include "shooter/flag_rules.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/classic/match_log.hpp"
#include "shooters_edge/classic/protocol/directions.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/profiles/arsenal.hpp"

namespace shooters_edge::server {

// A text an entity may hold: set (even when empty) or not there at all.
inline bool q3_has(std::string_view s) { return s.data() != nullptr; }
// An entity's slot.
inline int32_t q3_num(const Q3Game& g, const Q3Ent& e) { return static_cast<int32_t>(&e - g.ents); }

inline bool q3_is_bot(const Q3Ent& e) { return (e.r.sv_flags & kQ3SvBot) != 0; }
// The player in slot `n`: null when the slot is none (-1) or not a player's.
inline Q3Client* q3_player(Q3Game& g, int32_t n) {
  return n >= 0 && g.ents[n].is_client ? &g.clients[n] : nullptr;
}
// The rules cannot go on: the first reason is kept for the server to show.
inline void q3_fault(Q3Game& g, std::string why) {
  if (g.fault.empty()) g.fault = std::move(why);
}
// Who is sent an entity: one client alone, or everyone but one.
inline void q3_only_for(Q3Ent& e, int32_t client) {
  e.r.single_client = client;
  e.r.sv_flags |= kQ3SvSingleClient;
}
inline void q3_not_for(Q3Ent& e, int32_t client) {
  e.r.single_client = client;
  e.r.sv_flags |= kQ3SvNotSingleClient;
}
// The flag a player carries (its power's number), 0 for none.
inline int32_t q3_carried_flag(const gc::Q3PlayerState& ps) {
  for (const int32_t flag : {gc::kQ3PowerRedFlag, gc::kQ3PowerBlueFlag, gc::kQ3PowerNeutralFlag})
    if (ps.powerups[flag]) return flag;
  return 0;
}

// The byte a direction is told to clients as: the nearest of the protocol's 162.
inline int32_t q3_dir_byte(sh::Vec3f d) {
  const float way[3] = {d.x, d.y, d.z};
  return gc::protocol::direction_index(way);
}

// The team whose flag a carried flag's power is (the neutral flag: nobody's).
inline int32_t q3_flag_team(int32_t power) {
  return power == gc::kQ3PowerRedFlag    ? gc::kQ3TeamRed
         : power == gc::kQ3PowerBlueFlag ? gc::kQ3TeamBlue
                                         : gc::kQ3TeamFree;
}

// SLOTS, EVENTS AND TARGETS (q3_pool.cpp).

// Keeps a copy of `s` for as long as the match lasts.
std::string_view q3_keep(Q3Game& g, std::string_view s);
// The lowest free slot past the players', made an entity of class "noclass".
Q3Ent& q3_spawn(Q3Game& g);
// Unlinks `e` and frees its slot (a body-queue corpse is only unlinked).
void q3_free(Q3Game& g, Q3Ent& e);
// An entity that is only an event at `origin` (cut to whole units), removed once it was sent.
Q3Ent& q3_temp_entity(Q3Game& g, sh::Vec3f origin, int32_t event);
// Rests `e` at `origin`.
void q3_set_origin(Q3Ent& e, sh::Vec3f origin);
// An event on `e` for everyone who sees it (a player's goes in his player state).
void q3_add_event(Q3Game& g, Q3Ent& e, int32_t event, int32_t parm);
// An event a client also predicts (a pad's launch, a pickup): players only.
void q3_add_predictable_event(Q3Game& g, Q3Ent& e, int32_t event, int32_t parm);
// A sound's index played once at `e`'s place.
void q3_sound(Q3Game& g, Q3Ent& e, int32_t sound);
// The index of a model's or a sound's name among the numbered texts (given one when new).
int32_t q3_model_index(Q3Game& g, std::string_view name);
int32_t q3_sound_index(Q3Game& g, std::string_view name);
void q3_set_config(Q3Game& g, int index, std::string text);
// A command for client `client`'s console (-1: everyone's), and one for a team's.
void q3_send(Q3Game& g, int32_t client, std::string text);
void q3_team_send(Q3Game& g, int32_t team, const std::string& text);
void q3_print(Q3Game& g, const std::string& line);

// The next entity in use after `from` (-1: from the start) whose target name, or class name,
// is `match` without regard to case; -1 when there is none.
int32_t q3_find_target_name(const Q3Game& g, int32_t from, std::string_view match);
int32_t q3_find_class(const Q3Game& g, int32_t from, std::string_view match);
// One of the entities named `target_name`, drawn at random (of the first 32); -1 when none.
int32_t q3_pick_target(Q3Game& g, std::string_view target_name);
// Uses every entity `e`'s target names, in slot order, for `activator`.
void q3_use_targets(Q3Game& g, Q3Ent& e, int32_t activator);
// Team Arena: the team textures repainted with each side's team picture (`g_redteam`,
// `g_blueteam`), as a level starts; nothing in the base game.
void q3_swap_team_textures(Q3Game& g);
// A map's angles as a direction: 0 -1 0 is up, 0 -2 0 down, else the angles' forward. The
// angles are cleared.
void q3_set_move_dir(sh::Vec3f& angles, sh::Vec3f& move_dir);
// The same of an entity's own angles.
inline void q3_take_facing(Q3Ent& e, sh::Vec3f& dir) {
  sh::Vec3f angles = gc::q3_vec(e.s.angles);
  q3_set_move_dir(angles, dir);
  gc::q3_put(e.s.angles, angles);
}
// Gives `e` the map's inline model its `model` key names ("*7") as its box, and links it.
void q3_wear_inline_model(Q3Game& g, Q3Ent& e);
// Kills every player whose box meets `e`'s at its player's place (`e` unlinked first).
void q3_kill_box(Q3Game& g, Q3Ent& e);

float q3_random(Q3Game& g);   // 0 to 1
float q3_crandom(Q3Game& g);  // -1 to 1

// A line for the match's log, stamped with the level's minutes and seconds.
void q3_log(Q3Game& g, std::string_view line);

// WHAT AN ENTITY DOES (q3_frame.cpp sends each call on to the file that owns the behaviour).

// A death: what dealt the last hit and who is to blame (slots; -1: the world), how much the hit
// took and how the death is told.
struct Q3Kill {
  int32_t inflictor = -1, attacker = -1;
  int32_t damage = 0;
  int32_t means = 0;
};
// `e`'s think, when its time has come.
void q3_run_think(Q3Game& g, Q3Ent& e);
// Each connected player's session put by for the next start (q3_frame.cpp).
void q3_store_sessions(Q3Game& g);
// `self` is touched by `other`, used for `activator` (-1: nobody), or killed.
void q3_touch(Q3Game& g, Q3Ent& self, Q3Ent& other);
void q3_use(Q3Game& g, Q3Ent& self, int32_t activator);
void q3_die(Q3Game& g, Q3Ent& self, const Q3Kill& how);
// `who` is touched by `by`, when touching does anything to it.
inline void q3_touched(Q3Game& g, Q3Ent& who, Q3Ent& by) {
  if (who.touch != Q3Touch::none) q3_touch(g, who, by);
}

// A MAP'S ENTITIES (q3_spawn.cpp).

// Reads `text`'s entities into the match: the world's first, then each as its class spawns it.
void q3_spawn_entities(Q3Game& g, std::string_view text);
// A key of the map entity being read: false (and `fallback`) when it has none.
bool q3_spawn_text(const Q3Game& g, std::string_view key, std::string_view fallback,
                   std::string_view& out);
bool q3_spawn_float(const Q3Game& g, std::string_view key, std::string_view fallback, float& out);
bool q3_spawn_int(const Q3Game& g, std::string_view key, std::string_view fallback, int32_t& out);

// What a map entity's class makes of it, each in the file that owns the behaviour.
void q3_sp_player_deathmatch(Q3Game& g, Q3Ent& e);  // q3_players.cpp
void q3_sp_player_start(Q3Game& g, Q3Ent& e);
void q3_sp_nothing(Q3Game& g, Q3Ent& e);  // q3_triggers.cpp from here
void q3_sp_removed(Q3Game& g, Q3Ent& e);
void q3_sp_place(Q3Game& g, Q3Ent& e);
void q3_sp_timer(Q3Game& g, Q3Ent& e);
void q3_sp_trigger_always(Q3Game& g, Q3Ent& e);
void q3_sp_trigger_multiple(Q3Game& g, Q3Ent& e);
void q3_sp_trigger_push(Q3Game& g, Q3Ent& e);
void q3_sp_trigger_teleport(Q3Game& g, Q3Ent& e);
void q3_sp_trigger_hurt(Q3Game& g, Q3Ent& e);
void q3_sp_target_give(Q3Game& g, Q3Ent& e);
void q3_sp_target_remove_powerups(Q3Game& g, Q3Ent& e);
void q3_sp_target_delay(Q3Game& g, Q3Ent& e);
void q3_sp_target_speaker(Q3Game& g, Q3Ent& e);
void q3_sp_target_print(Q3Game& g, Q3Ent& e);
void q3_sp_target_laser(Q3Game& g, Q3Ent& e);
void q3_sp_target_score(Q3Game& g, Q3Ent& e);
void q3_sp_target_teleporter(Q3Game& g, Q3Ent& e);
void q3_sp_target_relay(Q3Game& g, Q3Ent& e);
void q3_sp_target_kill(Q3Game& g, Q3Ent& e);
void q3_sp_target_location(Q3Game& g, Q3Ent& e);
void q3_sp_target_push(Q3Game& g, Q3Ent& e);
void q3_sp_portal_surface(Q3Game& g, Q3Ent& e);
void q3_sp_portal_camera(Q3Game& g, Q3Ent& e);
void q3_sp_shooter_rocket(Q3Game& g, Q3Ent& e);
void q3_sp_shooter_grenade(Q3Game& g, Q3Ent& e);
void q3_sp_shooter_plasma(Q3Game& g, Q3Ent& e);
void q3_sp_plat(Q3Game& g, Q3Ent& e);  // q3_movers.cpp from here
void q3_sp_button(Q3Game& g, Q3Ent& e);
void q3_sp_door(Q3Game& g, Q3Ent& e);
void q3_sp_secret_door(Q3Game& g, Q3Ent& e);
void q3_sp_static(Q3Game& g, Q3Ent& e);
void q3_sp_rotating(Q3Game& g, Q3Ent& e);
void q3_sp_bobbing(Q3Game& g, Q3Ent& e);
void q3_sp_pendulum(Q3Game& g, Q3Ent& e);
void q3_sp_train(Q3Game& g, Q3Ent& e);
void q3_sp_path_corner(Q3Game& g, Q3Ent& e);

// PLAYERS (q3_players.cpp).

void q3_init_body_queue(Q3Game& g);
// A spawn point for a player last at `avoid`: its entity (-1: none), place and angles.
int32_t q3_select_spawn_point(Q3Game& g, sh::Vec3f avoid, sh::Vec3f& origin, sh::Vec3f& angles);
void q3_client_spawn(Q3Game& g, Q3Ent& e);
void q3_respawn(Q3Game& g, Q3Ent& e);
void q3_set_view_angle(Q3Game& g, Q3Ent& e, sh::Vec3f angles);
// Leaves the player's corpse where he fell.
void q3_copy_to_body_queue(Q3Game& g, Q3Ent& e);
void q3_think_body_sink(Q3Game& g, Q3Ent& e);
// Players on `team` but client `ignore`; the team's leader (-1: none); the team a newcomer is
// put on.
int32_t q3_team_count(const Q3Game& g, int32_t ignore, int32_t team);
int32_t q3_team_leader(const Q3Game& g, int32_t team);
int32_t q3_pick_team(const Q3Game& g, int32_t ignore);
// A team game's start for a player of `team`: one of his side's first starts while `fresh`
// (he has not played since joining), else one of its later ones, drawn among those nobody
// stands on; a map that has none gives an ordinary start. Its entity (-1: none), place, angles.
int32_t q3_select_team_spawn_point(Q3Game& g, int32_t team, bool fresh, sh::Vec3f& origin,
                                   sh::Vec3f& angles);

// A PLAYER'S COMMAND AND FRAME'S END (q3_turn.cpp).

// The newest command the server has from client `n` is run (not a bot's, nor anyone's when
// clients think with the frame).
void q3_client_think(Q3Game& g, int32_t n);
// A frame's turn for the players who think with it.
void q3_run_client(Q3Game& g, Q3Ent& e);
void q3_client_end_frame(Q3Game& g, Q3Ent& e);
// Uses every trigger the player's box is in.
void q3_touch_triggers(Q3Game& g, Q3Ent& e);

// A client the rules put out: taken out of the match now, its connection the server's to close.
void q3_drop_client(Q3Game& g, int32_t n, std::string reason);

// COMBAT (q3_combat.cpp).

// One hit: how hard, of what kind (a means of death), how it is taken (`kQ3Damage*`), what hit
// and who is to blame (-1: the world), the way it pushes (made unit length in place) and where
// it landed.
struct Q3Strike {
  int32_t damage = 0;
  int32_t means = 0;
  int32_t flags = 0;
  int32_t inflictor = -1, attacker = -1;
  sh::Vec3f* dir = nullptr;
  const sh::Vec3f* point = nullptr;
  // Whose push it gives a player (genres/shooter/hit_rules.hpp): the game's own unless a weapon
  // from another game dealt it.
  const sh::HitRules* hits = &sh::kQ3Hits;
  // The points its push on a player counts in the damage's place (below 0: the damage), for a
  // weapon whose knockback is a number of its own.
  int32_t knock = -1;
};
void q3_damage(Q3Game& g, Q3Ent& target, Q3Strike hit);
// A blast: everything hurtable within `radius` of `origin` and in sight of it, but `ignore`,
// takes `damage` less by its distance. True when it hurt a player `attacker`'s hits count on.
// Whom it reaches, the points that arrive, the lines that must be clear and the way it pushes are
// a hit set's (genres/shooter/hit_rules.hpp): the game's own unless the blast names another, as
// a weapon brought from another game does.
struct Q3Blast {
  sh::Vec3f origin;
  float damage = 0, radius = 0;
  int32_t attacker = -1, ignore = -1;
  int32_t means = 0;
  const sh::HitRules* hits = &sh::kQ3Hits;
};
bool q3_radius_damage(Q3Game& g, const Q3Blast& blast);
// Whether a blast at `origin` reaches `target` past the map's walls, by `hits`' lines.
bool q3_can_damage(Q3Game& g, const Q3Ent& target, sh::Vec3f origin,
                   const sh::HitRules& hits = sh::kQ3Hits);
// `score` points to `e` (a number floats up at `origin` for him), and the ranks counted again.
void q3_add_score(Q3Game& g, Q3Ent& e, sh::Vec3f origin, int32_t score);
// The awards a player's client shows over his head, one at a time.
inline constexpr int32_t kQ3EfAwards = gc::kQ3EfAwardImpressive | gc::kQ3EfAwardExcellent |
                                       gc::kQ3EfAwardGauntlet | gc::kQ3EfAwardAssist |
                                       gc::kQ3EfAwardDefend | gc::kQ3EfAwardCapture;
// Shows award `flag` over `c` for a while and counts it in his `counter`.
void q3_award(const Q3Game& g, Q3Client& c, int32_t flag, int32_t counter);
// A dead player's weapon and running powers thrown where he fell.
void q3_toss_client_items(Q3Game& g, Q3Ent& self);
void q3_die_player(Q3Game& g, Q3Ent& self, const Q3Kill& how);
void q3_die_body(Q3Game& g, Q3Ent& self);
// The item a power's or a flag's number is picked up as, or 0.
int32_t q3_item_of_power(int32_t power);

// WEAPONS FIRED (q3_weapons.cpp).

// Whether a hit on `target` by `attacker` counts toward his accuracy: a living player of
// another side.
bool q3_counts_as_hit(const Q3Game& g, const Q3Ent& target, int32_t attacker);

// A shot's line from `start` to `end` (not through `pass`) as a hit set tests it
// (genres/shooter/hit_rules.hpp). The game's own set is its own trace; another game's meets every
// living player in that set's box about his place and stops that set's skin short of it, and
// everything else as the game's own trace does.
gc::Q3Trace q3_shot_trace(Q3Game& g, const sh::HitRules& hits, sh::Vec3f start, sh::Vec3f end,
                          int32_t pass);

void q3_fire_weapon(Q3Game& g, Q3Ent& e);
// The worn shots the player's clock still owes: the BFG's ball after its charge, the chaingun's
// burst after attack is let go (Quake II's).
void q3_fire_charged(Q3Game& g, Q3Ent& e);
// A worn blade swung a moment ago lands: what stands before `e` now takes `row`'s cut.
void q3_worn_cut_lands(Q3Game& g, Q3Ent& e, const profiles::WeaponRow& row);
// `weapon`'s missile set off from `start` along the unit vector `aim`, `owner`'s: its entity.
Q3Ent& q3_launch_missile(Q3Game& g, Q3Ent& owner, int32_t weapon, sh::Vec3f start, sh::Vec3f aim);
// Whether the gauntlet touches someone (who is hurt at once).
bool q3_check_gauntlet_attack(Q3Game& g, Q3Ent& e);
void q3_weapon_hook_free(Q3Game& g, Q3Ent& hook);
// A missile's frame (q3_missile_flight.cpp), and what one does when its time is up.
void q3_run_missile(Q3Game& g, Q3Ent& e);
// The beat of another game's BFG ball's lasers, ms.
inline constexpr int32_t kQ2LaserMs = 100;
void q3_weapons_think(Q3Game& g, Q3Ent& e);
// A missile of `weapon` on `path`, `owner`'s, by the numbers of `row`.
Q3Ent& q3_launch_on(Q3Game& g, Q3Ent& owner, int32_t weapon, const gc::Q3Trajectory& path,
                    const gc::Q3Missile& row);
// A missile's time is up in the air: it goes off where it is.
void q3_missile_time_out(Q3Game& g, Q3Ent& m);

// TEAM ARENA'S PERSISTENT POWERS (q3_team_arena_powers.cpp).

// `taker` takes the persistent power `power`: the seconds until it is back (never).
int32_t q3_take_persistent(Q3Game& g, Q3Ent& power, Q3Ent& taker);
// A dying or leaving player's persistent power stands at its place again.
void q3_drop_persistent(Q3Game& g, Q3Ent& player);
// The ammo regen's rounds grown back over `msec`.
void q3_regrow_ammo(Q3Client& c, int32_t msec);
// The most health a dealer's handicap scales his blows by (the guard's halved).
int32_t q3_dealer_most(const gc::Q3PlayerState& ps);

// TEAM ARENA'S WEAPONS (q3_team_arena_arms.cpp): the nailgun's nails and the proximity mines.

void q3_fire_nails(Q3Game& g, Q3Ent& by, sh::Vec3f muzzle, const sh::ViewAxes& aim, float harm);
void q3_fire_mine(Q3Game& g, Q3Ent& by, sh::Vec3f muzzle, sh::Vec3f aim, float harm);
// A flying mine met `other` at `hit`: it sticks there, or on him.
void q3_mine_land(Q3Game& g, Q3Ent& mine, const gc::Q3Trace& hit, Q3Ent& other);
// Whom a missile's sweep passes through: one whose sphere it glanced off, else its owner, until
// a mine has left him.
int32_t q3_missile_pass(const Q3Ent& m);
void q3_mine_left_owner(Q3Game& g, Q3Ent& mine);
void q3_mine_think(Q3Game& g, Q3Ent& mine);
void q3_mine_die(Q3Game& g, Q3Ent& mine);
void q3_mine_touch(Q3Game& g, Q3Ent& watch, Q3Ent& other);
// A mine in `pusher`'s way as it moves (by `shift` where the mine is): one stuck on the mover
// rides along or goes off where it has no room; any other goes off when crushed. True when
// `mine` is a mine (the push is done with it).
bool q3_mine_meets_mover(Q3Game& g, Q3Ent& mine, const Q3Ent& pusher, sh::Vec3f shift);
// A player who dies takes the mine ticking on him with him.
void q3_mine_dies_with(Q3Game& g, Q3Ent& player);
// True when a mine's blast must leave `target` whole (its owner and his side).
bool q3_mine_spares(const Q3Game& g, const Q3Ent& target, const Q3Strike& hit);

// TEAM ARENA'S HELD ITEMS (q3_team_arena_holdables.cpp): the kamikaze, the portal and the
// invulnerability sphere.

// A held item of the pack's used (its use event; others are left alone).
void q3_use_team_arena_item(Q3Game& g, Q3Ent& player, int32_t event);
// The kamikaze goes off at `from` (a player, or the timer a dead one left behind).
void q3_start_kamikaze(Q3Game& g, Q3Ent& from);
// A player dying with the kamikaze leaves a timer that sets it off 5 seconds later; his body
// carries it on, and a body that bursts takes it away.
void q3_kamikaze_death_timer(Q3Game& g, Q3Ent& player);
void q3_kamikaze_to_body(Q3Game& g, int32_t player, int32_t body);
void q3_kamikaze_defused(Q3Game& g, const Q3Ent& body);
void q3_holdables_think(Q3Game& g, Q3Ent& e);
void q3_portal_touch(Q3Game& g, Q3Ent& gate, Q3Ent& other);
// The sphere grows to its full size before a move unless that would trap another player in it.
void q3_sphere_widen(Q3Game& g, Q3Ent& player);

// WHAT MEETS THE SPHERE (q3_team_arena_sphere.cpp).

// True while `target` is in the sphere and `hit` may not reach him (a juiced mine does); a hit
// with a direction and a point ripples it.
bool q3_sphere_spares(Q3Game& g, const Q3Ent& target, const Q3Strike& hit);
// What comes at `target` along `dir` and reaches `point`: strikes him (no sphere), glances off
// the sphere at `met` (rippled there), which faces out along `off`, or passes him by.
enum class Q3Glance : uint8_t { strikes, bounces, passes };
Q3Glance q3_sphere_glance(Q3Game& g, const Q3Ent& target, sh::Vec3f dir, sh::Vec3f point,
                          sh::Vec3f& met, sh::Vec3f& off);
// Where a line from `from` that glanced off a sphere at `met` (facing out along `off`) goes on to,
// `far` units on.
sh::Vec3f q3_glance_end(sh::Vec3f from, sh::Vec3f met, sh::Vec3f off, float far);
// A shot's line from `from` to `end` that glances off spheres, going on `far` units from where it
// met one (ten glances at most): what it struck last, the start of its last stretch, and each
// sphere it glanced off or passed (`struck` false: it ran out of glances and struck nothing).
struct Q3ShotStretch {
  gc::Q3Trace hit;
  sh::Vec3f from;
};
struct Q3ShotPath {
  gc::Q3Trace hit;
  sh::Vec3f from;
  std::array<Q3ShotStretch, 10> glanced{};
  int32_t glances = 0;
  bool struck = true;
};
Q3ShotPath q3_shot_path(Q3Game& g, const sh::HitRules& hits, sh::Vec3f from, sh::Vec3f end,
                        int32_t pass, float far);

// WHAT MOVES IN A MAP (q3_movers.cpp).

// A mover's frame, and what a door, a lift, a button or a train does when due, touched or used.
void q3_run_mover(Q3Game& g, Q3Ent& e);
void q3_movers_think(Q3Game& g, Q3Ent& e);
void q3_movers_touch(Q3Game& g, Q3Ent& self, Q3Ent& other);
void q3_movers_use(Q3Game& g, Q3Ent& self, int32_t activator);

// TRIGGERS, TARGETS AND PLACES (q3_triggers.cpp).

// What a trigger, a target, a portal or a shooter does when used, touched or due.
void q3_triggers_use(Q3Game& g, Q3Ent& self, int32_t activator);
void q3_triggers_touch(Q3Game& g, Q3Ent& self, Q3Ent& other);
void q3_triggers_think(Q3Game& g, Q3Ent& e);
// Puts `player` at `origin` facing `angles`, thrown forward, killing whoever stands there.
void q3_teleport_player(Q3Game& g, Q3Ent& player, sh::Vec3f origin, sh::Vec3f angles);
// A living player stood at `origin` as he stood there before, looking and going the same way: no
// flash, no throw and nobody hurt. False when he is dead or watching.
bool q3_stand_player(Q3Game& g, Q3Ent& player, sh::Vec3f origin, sh::Vec3f angles,
                     sh::Vec3f velocity);

// TEAMS AND FLAGS (q3_team.cpp).

bool q3_same_team(const Q3Game& g, const Q3Ent& a, const Q3Ent& b);
// What each team deed is worth: the base game's points or Team Arena's.
const sh::FlagPoints& q3_team_points(const Q3Game& g);
// Points for a side, the call (scored, took the lead, tied) made at `at` for everyone.
void q3_team_score(Q3Game& g, sh::Vec3f at, int32_t team, int32_t points);
// Every player of `team` gestures.
void q3_team_gesture(Q3Game& g, int32_t team);
// A line for a console (-1: everyone's).
void q3_team_tell(Q3Game& g, int32_t client, std::string line);
// A capture game starts: both flags are told to be at their bases.
void q3_team_flags_start(Q3Game& g);
// What a kill earns the killer beyond the frag: for a carrier killed, a carrier or a base
// defended. One bonus at most, the first that fits.
void q3_team_frag_bonuses(Q3Game& g, Q3Ent& victim, int32_t inflictor, int32_t attacker);
// `team`'s flag goes home, called out and told to everyone.
void q3_team_return_flag(Q3Game& g, int32_t team);
// A hit on a flag's carrier by the other side is remembered against whoever dealt it.
void q3_team_check_hurt_carrier(Q3Game& g, Q3Ent& victim, Q3Ent& attacker);
// A flag touched: 0 when it stays as it is (or went home), -1 when `other` took it.
int32_t q3_team_pickup(Q3Game& g, Q3Ent& flag, Q3Ent& other);
void q3_team_dropped_flag(Q3Game& g, Q3Ent& dropped);  // a flag just thrown
void q3_team_free_entity(Q3Game& g, Q3Ent& e);         // a flag lost where nothing may lie
// A dropped flag nobody came for, or one a door shut on, goes home.
void q3_team_flag_home(Q3Game& g, Q3Ent& flag);
// The name of the map's place nearest `e` that it can see, as a team reads it (in the place's
// colour when it has one): false when the map names none `e` can see.
bool q3_team_place_text(Q3Game& g, const Q3Ent& e, std::string& text);
// Once a second every team player's place is looked up and his team's state sent to him.
void q3_team_check_status(Q3Game& g);

// TEAM ARENA'S GOALS (q3_obelisks.cpp): Overload's obelisks and Harvester's cubes.

// `team_redobelisk`, `team_blueobelisk`, `team_neutralobelisk`.
void q3_sp_obelisk(Q3Game& g, Q3Ent& e);
void q3_obelisk_think(Q3Game& g, Q3Ent& e);
void q3_obelisk_touch(Q3Game& g, Q3Ent& e, Q3Ent& other);
void q3_obelisk_die(Q3Game& g, Q3Ent& e, int32_t attacker);
// A hit on an obelisk that leaves it standing.
void q3_obelisk_pain(Q3Game& g, Q3Ent& e, int32_t attacker, int32_t take);
// True when `e` is an obelisk the hit must leave whole (its own side's); a hit by the other side
// is called out to the side it belongs to, at most every twenty seconds.
bool q3_obelisk_spared(Q3Game& g, const Q3Ent& e, const Q3Ent& by);
// A harvest player killed or gone: a cube of his side rises from the middle obelisk, and the
// cubes he carried are lost.
void q3_toss_cubes(Q3Game& g, Q3Ent& self);
// A harvest player teleporting away: the cubes he carried fall where he stood.
void q3_drop_cubes(Q3Game& g, Q3Ent& self);

// WHAT PLAYERS TYPE (q3_commands.cpp).

void q3_broadcast_team_change(Q3Game& g, const Q3Client& c, int32_t old_team);
void q3_stop_following(Q3Game& g, Q3Ent& e);
// A spectator steps to the next (`dir` 1) or the last (-1) player to watch.
void q3_follow_cycle(Q3Game& g, Q3Ent& e, int32_t dir);
// The scores sent to client `e`'s scoreboard.
void q3_send_scores(Q3Game& g, Q3Ent& e);
// Whether the address filters keep `address` ("10.1.2.3:27960") out, and the filters read
// from the server's setting at a match's start.
bool q3_address_banned(const Q3Game& g, std::string_view address);
void q3_read_bans(Q3Game& g);
// Puts `e`'s player where `want` says: a team's name or its first letter, "s" to watch, "f" to
// play in a game without teams, "follow1" and the like.
void q3_set_team(Q3Game& g, Q3Ent& e, std::string_view want);

// ITEMS (q3_pickups.cpp).

void q3_register_item(Q3Game& g, int32_t item);
void q3_clear_registered_items(Q3Game& g);
void q3_save_registered_items(Q3Game& g);
void q3_spawn_item(Q3Game& g, Q3Ent& e, int32_t item);
void q3_run_item(Q3Game& g, Q3Ent& e);
// An item thrown from `from`, `angle` degrees round from where it faces: its entity.
int32_t q3_drop_item(Q3Game& g, Q3Ent& from, int32_t item, float angle);
// An item thrown from `origin` at `velocity`: its entity.
int32_t q3_launch_item(Q3Game& g, int32_t item, sh::Vec3f origin, sh::Vec3f velocity);
// A running power or a flag thrown likewise, with the whole seconds it had left (one at least).
Q3Ent& q3_throw_power(Q3Game& g, Q3Ent& from, int32_t item, int32_t power, float angle);
void q3_touch_item(Q3Game& g, Q3Ent& e, Q3Ent& other);
void q3_think_item_finish(Q3Game& g, Q3Ent& e);
void q3_think_item_respawn(Q3Game& g, Q3Ent& e);

// THE SINGLE-PLAYER ENDING (q3_podium.cpp).

// A single-player match's intermission begins: the person's report asked of the server's console
// (`postgame`) and the winners' stand put up with the first three on it (nothing in another game).
void q3_podium_begin(Q3Game& g);
// The stand put before the view again, the winner's gesture and its end.
void q3_podium_think(Q3Game& g, Q3Ent& e);
// `abort_podium`: the winner's gesture cut short.
void q3_podium_abort(Q3Game& g);

// THE MATCH'S RULES (q3_match.cpp).

void q3_calculate_ranks(Q3Game& g);
void q3_check_warmup(Q3Game& g);
void q3_check_exit_rules(Q3Game& g);
void q3_check_votes(Q3Game& g);
// The match stops where it is: everyone goes to the intermission point and is sent the scores.
void q3_begin_intermission(Q3Game& g);
// The match's phase the rules hold: warm-up until they start the match (no warm-up asked: the
// match from the start), the countdown, the match, the scores once they end it.
ge::server::LobbyPhase q3_match_phase(const Q3Game& g);
void q3_move_to_intermission(Q3Game& g, Q3Ent& e);
void q3_find_intermission_point(Q3Game& g);
// Makes `client` his team's leader, and gives a team that has none one.
void q3_set_leader(Q3Game& g, int32_t team, int32_t client);
void q3_check_team_leader(Q3Game& g, int32_t team);

}  // namespace shooters_edge::server
