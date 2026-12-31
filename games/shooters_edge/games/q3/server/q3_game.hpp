// Copyright (C) 1999-2005 Id Software, Inc. (GPL-2.0-or-later)
// Changed for gameengine2: rewritten in C++ in this engine's structure, names and number rules.
//
// QUAKE III ARENA'S RULES IN C++: one match's whole state (`Q3Game`) and the calls a server
// makes on it. The rules are plain data and free functions over it: nothing here knows a socket,
// a file or a clock, so a match is run, saved, copied and compared whole, and replayed to the bit.
//
// - **A server drives it** with a handful of calls: `q3_game_start` (a map's entity text and the
//   collision it is played through), `q3_client_connect`, `q3_client_begin`,
//   `q3_client_command_arrived` (a move command: the player thinks at once), `q3_client_typed` (a
//   typed command), `q3_client_disconnect` and `q3_game_frame` (the level's clock moved on:
//   every entity runs, then every player's frame ends). Between calls it reads what clients are
//   told: each entity's `s` and `r` (q3_entity.hpp), each player's `ps`, the numbered texts
//   (`config`, the map's models and sounds among them) and the commands queued for clients
//   (`out`).
// - **The order things happen in is part of the result.** Entities take the lowest free slot
//   past the players' (one freed within the last second is skipped once the map is two seconds
//   old), a frame runs them in slot order, and every random choice draws from the one
//   generator (`rand`), so the same calls give the same match.
// - **Settings** (`Q3Settings`) are what a server's console sets: the game type, the limits,
//   gravity, speed, the knockback and quad factors, respawn times. They are read when used, so a
//   change takes hold on the next frame (the game type, latched, at the next start).
//
// The files beside this one each own a part: q3_pool.cpp (slots, events, targets),
// q3_spawn.cpp (a map's entities), q3_players.cpp (connecting, spawning, the body queue),
// q3_turn.cpp (a player's command and frame's end), q3_combat.cpp, q3_pickups.cpp,
// q3_weapons.cpp, q3_triggers.cpp, q3_movers.cpp, q3_team.cpp, q3_commands.cpp (what players
// type) and q3_frame.cpp (the frame, the ranks, the match's end).
//
// ge:summary Quake III Arena's rules in C++: the match's state and the calls a server makes
// ge:keywords q3 q3-game q3-rules match-state level settings client session persistent
// ge:keywords config-strings server-commands game-start client-connect client-begin game-frame
// ge:keywords slot-order deterministic
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_game_test.cpp
#pragma once

#include <cstdint>
#include <deque>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "server/talk_debt.hpp"
#include "shooter/antilag.hpp"
#include "shooters_edge/games/q3/defs/q3_arms.hpp"
#include "shooters_edge/games/q3/defs/q3_config_strings.hpp"
#include "shooters_edge/games/q3/defs/q3_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_player_entity.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/games/q3/net/q3_space.hpp"
#include "shooters_edge/server/lent_fire.hpp"

namespace shooters_edge::server {

inline constexpr int32_t kQ3FrameMs = 100;  // the step most timers are counted in
inline constexpr int kQ3BodyQueue = 8;
inline constexpr int32_t kQ3RankTied = 0x4000, kQ3ScoreNotPresent = -9999;
inline constexpr int32_t kQ3VoteMs = 30000, kQ3RewardWindowMs = 3000, kQ3RewardShownMs = 2000;
inline constexpr int32_t kQ3IntermissionDelayMs = 1000;
inline constexpr int kQ3MaxItems = 256;
inline constexpr int kQ3NameChars = 36;

// How a hit is taken (`q3_damage`'s flags).
inline constexpr int32_t kQ3DamageRadius = 1, kQ3DamageNoArmor = 2, kQ3DamageNoKnockback = 4,
                         kQ3DamageNoProtection = 8, kQ3DamageNoTeamProtection = 16;

// `dmflags`.
// A player's `persistant` events slot: each bit flips to tell his client of one.
inline constexpr int32_t kQ3PlayerEventDenied = 1, kQ3PlayerEventGauntlet = 2,
                         kQ3PlayerEventHolyShit = 4;

inline constexpr int32_t kQ3DfNoFalling = 8, kQ3DfFixedFov = 16, kQ3DfNoFootsteps = 32;

struct Q3Wear;
struct Q3ModVm;  // q3_mod_host.cpp

struct Q3Settings {
  int32_t game_type = gc::kQ3GameFreeForAll;
  int32_t max_clients = 8;
  int32_t max_game_clients = 0;
  int32_t dm_flags = 0;
  int32_t frag_limit = 20, time_limit = 0, capture_limit = 8;
  bool friendly_fire = false;
  bool team_auto_join = false;
  int32_t team_force_balance = 0;
  int32_t warmup = 20;
  bool do_warmup = false;
  bool dedicated = false;
  bool remixed = false;  // the level is another game's map (classic remix), as clients are told
  float speed = 320, gravity = 800, knockback = 1000, quad_factor = 3;
  // Another game's physics under the players (the server's `sv_physics`, read each frame):
  // the body's numbers, the running speed in place of `speed` (0: `speed`) and the collision set
  // (null: the game's own). The fall's harm stays the rules' own.
  // `physics` is that game's id ("": the game's own), as clients are told it.
  std::string_view physics;
  gc::Q3Feel feel{};
  float worn_speed = 0;
  const ge::shooter::CollisionSet* collision = nullptr;
  // Another game's boxes for the players' body (the server's `sv_body`, read as a map starts;
  // shooter/body_boxes.hpp): standing, crouched and dead; null: the game's own.
  const ge::shooter::BodyBoxes* body = nullptr;
  // Another game's weapons in the slots (the server's `sv_wear`, read as a map starts;
  // q3_worn_arms.hpp); null: the game's own.
  const Q3Wear* wear = nullptr;
  // Whose grapple and whose techs a match has (the server's `sv_grapple` and `sv_techs`, read as a
  // map starts; q3_flag_things.hpp): "q2", or "" the game's own.
  std::string grapple, techs;
  // Its armour, health and ammunition in the items' places (games/q3/defs/q3_worn_items.hpp; the
  // wear's own); null: the game's own.
  const gc::Q3WornItems* worn_items = nullptr;
  int32_t weapon_respawn = 5, weapon_team_respawn = 30;
  int32_t force_respawn = 20;
  // The single-player winners' stand: how far in front of the intermission's view and how far
  // below it.
  int32_t podium_dist = 80, podium_drop = 70;
  int32_t inactivity = 0;
  ge::server::TalkRule talk;  // sv_talkdebt: how far ahead of the clock a player may talk
  bool synchronous_clients = false;
  bool smooth_clients = true;
  // Lag compensation (q3_antilag.hpp): on above 0; the most ms a shot goes back (0: any); whether
  // cover reached since the shooter saw him saves a player.
  int32_t antilag = 0, antilag_max = 500;
  bool antilag_cover = true;
  bool pmove_fixed = false;
  int32_t pmove_msec = 8;
  bool allow_vote = true;
  bool cheats = false;
  bool blood = true;  // off: nobody is gibbed
  // The rules play Team Arena (its folder over the base game's): its item table (q3_items.hpp),
  // its game types and what they place. Off, nothing of the pack is met.
  bool team_arena = false;
  // Team Arena's goals: an obelisk's health, the seconds between its regrowths and the health
  // each gives back, the seconds a destroyed one stays down; the seconds a dropped cube lies.
  int32_t obelisk_health = 2500, obelisk_regen_period = 1, obelisk_regen_amount = 15,
          obelisk_respawn_delay = 10, cube_timeout = 30;
  int32_t prox_mine_timeout = 20000;  // ms an armed mine waits before it goes off by itself
  // Team Arena's teams' names, stated to every client, which dresses each side's figures from the
  // folder of its team's name ("Stroggs/"); the rules read them not.
  std::string red_team = "Stroggs", blue_team = "Pagans";
  // A host's looks inside the rules, each printed on the console: what every player's move met,
  // every hit's numbers, and the whole entity table once (the rules clear it after the list).
  bool debug_move = false, debug_damage = false, list_entities = false;
  bool keeps_log = false;                   // the host writes the match log to a file
  std::string game_date;                    // the rules' build, told as a map starts
  std::vector<std::string> disabled_items;  // item classes the server keeps out of its maps
  // Set by the rules when a warm-up ends and they ask for the restart that starts the match
  // proper, read (and cleared) by that start: no second warm-up.
  bool restarted = false;
  std::string password;
  std::string motd;
  std::string map_name;
  std::string server_info;  // what the server tells of itself: the log's first line of a match
  std::string next_map;     // what the server runs when a match ends: a map vote keeps it
  // The address filters between maps ("10.0.*.* 192.168.1.7 ", a space after each), written by
  // the rules whenever one is added or removed; and whether they keep out whom they fit (else
  // everyone they do not fit).
  std::string ban_ips;
  bool filter_ban = true;
};

// An address filter: the address's bytes under `mask` must be `want`. One whose `want` is all
// 255 is a spare slot.
struct Q3Ban {
  uint8_t mask[4] = {}, want[4] = {};
};

// Where a flag is, as clients are told it. A capture game tells its two flags' (taken by
// either side reads the same there); a one-flag game its one flag's.
enum Q3FlagAt : uint8_t {
  kQ3FlagAtBase = 0,
  kQ3FlagTaken,
  kQ3FlagTakenRed,
  kQ3FlagTakenBlue,
  kQ3FlagDropped,
};

enum class Q3Connected : uint8_t { no = 0, connecting, yes };
enum class Q3Spectator : uint8_t { no = 0, free, follow, scoreboard };

// A team game's notes on one player.
struct Q3TeamNotes {
  int32_t state = 0;  // 0: spawn at the base next; 1: playing
  int32_t location = 0;
  int32_t captures = 0, base_defense = 0, carrier_defense = 0, flag_recovery = 0, frag_carrier = 0,
          assists = 0;
  float last_hurt_carrier = 0, last_returned_flag = 0, flag_since = 0, last_fragged_carrier = 0;
};

// What is kept of a player through map restarts.
struct Q3Session {
  int32_t team = gc::kQ3TeamFree;
  int32_t spectator_time = 0;  // who is next in line to play
  Q3Spectator spectator = Q3Spectator::no;
  int32_t spectator_client = 0;  // whom a follower watches (-1, -2: the first two players)
  int32_t wins = 0, losses = 0;
  bool team_leader = false;
};

// What is kept of a player through respawns.
struct Q3Persist {
  Q3Connected connected = Q3Connected::no;
  gc::Q3Command cmd{};
  bool local_client = false;
  bool initial_spawn = false;
  bool predict_item_pickup = false;
  bool pmove_fixed = false;
  std::string name;  // cleaned: at most kQ3NameChars - 1 bytes
  int32_t max_health = 0;
  int32_t enter_time = 0;
  Q3TeamNotes team_notes;
  bool team_info = false;
};

struct Q3Client {
  gc::Q3PlayerState ps{};
  Q3Persist pers;
  Q3Session sess;

  // Cleared at every spawn.
  bool ready_to_exit = false;
  bool noclip = false;
  int32_t last_cmd_time = 0;
  int32_t buttons = 0, old_buttons = 0, latched_buttons = 0;
  sh::Vec3f old_origin;
  // A frame's hits summed, so a shotgun blast is one kick.
  int32_t damage_armor = 0, damage_blood = 0, damage_knockback = 0;
  sh::Vec3f damage_from;
  bool damage_from_world = false;
  int32_t accurate_count = 0;
  int32_t accuracy_shots = 0, accuracy_hits = 0;
  int32_t last_killed_client = 0, last_hurt_client = 0, last_hurt_means = 0;
  int32_t respawn_time = 0;
  int32_t inactivity_time = 0;
  bool inactivity_warning = false;
  ge::server::TalkDebt talk_debt;  // what his lines still cost him (sv_talkdebt)
  int32_t reward_time = 0;
  int32_t air_out_time = 0;
  int32_t last_kill_time = 0;
  bool fire_held = false;
  int32_t hook = -1;
  // Worn weapons (q3_worn_arms.hpp): the rounds the last shot took, the nailgun's barrel, the
  // chaingun's fire frame (0: not firing) with the command time of its last step, and the
  // command time the BFG's ball leaves its charge (0: none charging).
  int32_t worn_spent = 0;
  bool worn_left_barrel = false;
  int32_t worn_run = 0, worn_run_time = 0;
  int32_t worn_ball_at = 0;
  int32_t lent_cut_at = 0;   // the command time a worn blade's cut lands (0: none swung)
  int32_t alight_until = 0;  // level time his body burns until (`q3_set_alight`)
  int32_t switch_team_time = 0;
  int32_t time_residual = 0;
  // Team Arena: the persistent power held (its item entity; -1: none), and the ammo regen's
  // clock for each weapon.
  int32_t persistent_item = -1;
  int32_t ammo_times[gc::kQ3MaxWeapons] = {};
  // Team Arena's held items: the sphere's end (level time), and the portal whose way out he
  // dropped and whose way in he still holds (0: none).
  int32_t invulnerable_until = 0;
  int32_t portal_id = 0;
  // Quake II's grapple and techs (q3_flag_things.hpp): no fall hurts until then after letting go;
  // his tech is next heard, and he next told he has one, then (level times); the AutoDoc's next
  // dose, in seconds of the level.
  int32_t hook_soft_until = -1;
  int32_t tech_heard_at = 0, tech_told_at = 0;
  double tech_heals_s = 0;
};

struct Q3Level {
  int32_t entity_count = gc::kQ3MaxClients;  // slots in use or once used
  int32_t warmup_time = 0;
  int32_t warmup_seen = -1;  // the warm-up's length when its countdown was last started
  int32_t max_clients = 0;
  int32_t frame = 0;
  int32_t moves = 0;  // the players' moves run on this map, counted for `debug_move`
  int32_t time = 0, previous_time = 0, start_time = 0;
  int32_t team_scores[gc::kQ3TeamCount] = {};
  int32_t last_team_location_time = 0;
  // The flags by team (slot 0: a one-flag game's), and when each one's taking was last called
  // out.
  int32_t flag_at[gc::kQ3TeamSpectator] = {};
  int32_t flag_called_time[gc::kQ3TeamSpectator] = {};
  // Team Arena's goals: the harvest's middle obelisk (cubes rise from it; -1: none), and when
  // each side was last told its obelisk is under attack.
  int32_t middle_obelisk = -1;
  int32_t obelisk_called_time[gc::kQ3TeamSpectator] = {};
  int32_t portal_sequence = 0;  // the last portal's number
  // The game played on this map: its sessions are kept under it, even when the next map's game
  // type was set before this one ended.
  int32_t game_type = 0;
  bool new_session = false;
  bool hooks = false, techs = false;  // Quake II's grapple and techs are on this map
  bool restarted = false;             // waiting for the restart it asked for
  // The gravity the map's world names: the server's setting from the next frame on. Empty once
  // taken.
  std::string world_gravity;
  // The watched settings as last told to everyone (q3_frame.cpp): empty until a level's first
  // frame notes them.
  std::vector<std::string> told_settings;
  int32_t connected_clients = 0, non_spectator_clients = 0, playing_clients = 0;
  int32_t sorted_clients[gc::kQ3MaxClients] = {};
  int32_t follow1 = -1, follow2 = -1;
  int32_t sound_fry = 0;
  // Votes.
  std::string vote_string, vote_display;
  int32_t vote_time = 0, vote_execute_time = 0, vote_yes = 0, vote_no = 0, voting_clients = 0;
  std::string team_vote_string[2];
  int32_t team_vote_time[2] = {}, team_vote_yes[2] = {}, team_vote_no[2] = {};
  int32_t team_voting_clients[2] = {};
  // The match's end.
  int32_t intermission_queued = 0, intermission_time = 0;
  bool ready_to_exit = false;
  int32_t exit_time = 0;
  sh::Vec3f intermission_origin, intermission_angle;
  int32_t podium[3] = {-1, -1, -1};  // the figures on the single-player winners' stand, by place
  bool location_linked = false;
  int32_t location_head = -1;
  int32_t body_queue_index = 0;
  int32_t body_queue[kQ3BodyQueue] = {};
  bool items_registered[kQ3MaxItems] = {};
  int32_t death_anim = 0;  // which of the three death animations the next death plays
};

// One command for a client's console (`client` -1: everyone's).
struct Q3ClientText {
  int32_t client = -1;
  std::string text;
};

// Lag compensation's (q3_antilag.hpp): the players' past places, and whose shot is being traced
// at which moment (s; `shooter` -1: nobody's, every line meets everyone where he is).
struct Q3Lag {
  ge::shooter::AntilagHistory history;
  int32_t shooter = -1;
  double moment = 0;
};

struct Q3Game {
  Q3Settings set;
  Q3Level level;
  Q3Ent ents[gc::kQ3MaxEntities];
  Q3Client clients[gc::kQ3MaxClients];
  Q3Space space;
  gc::Q3Rand rand;
  Q3Lag lag;
  LentFire lent_flames;  // a lent flamethrower's fire (q3_lent_wear.hpp)

  std::string config[kQ3CsCount];
  std::vector<int32_t> config_changed;  // the numbered texts changed since the server looked
  // The server's: each client's info text, and the newest move command it has from each.
  std::string user_info[gc::kQ3MaxClients];
  gc::Q3Command last_cmd[gc::kQ3MaxClients] = {};
  // What outlives a restart and a map change: each player's session, and the game type it was
  // kept under (another one starts every session anew).
  Q3Session session_store[gc::kQ3MaxClients];
  int32_t session_game_type = 0;
  // What the rules ask of the server since it last looked: texts for clients, lines for its own
  // console (a restart, a vote's command), clients to drop, lines to print.
  std::vector<Q3ClientText> out;
  size_t out_heard = 0;  // the texts of `out` the bots' brains have heard (q3_brain_hear)
  std::vector<std::string> console;
  std::vector<Q3ClientText> drops;
  std::string printed;
  std::string log;  // the match's log: a line an event, for whoever keeps one
  // Doors that opened or shut since the server looked: `entity`'s area portal lets the areas
  // on its two sides see each other while `open`.
  struct PortalChange {
    int32_t entity = 0;
    bool open = false;
  };
  std::vector<PortalChange> portals;
  std::vector<Q3Ban> bans;  // read from `set.ban_ips` when a match starts
  // Set when the rules cannot go on (no slot left, a map with no spawn point): the server ends
  // the match and shows this.
  std::string fault;
  // A mod's own compiled rules (q3_mod_host.hpp): while set, every call below is the module's.
  std::shared_ptr<Q3ModVm> module;

  std::deque<std::string> texts;  // the entities' texts: never moved once stored
  // The map entity being read: its keys and values.
  bool spawning = false;
  std::vector<std::pair<std::string, std::string>> spawn_vars;
  // Texture swaps the map's triggers made.
  struct Remap {
    std::string from, to;
    float offset = 0;
  };
  std::vector<Remap> remaps;

  Q3Ent& ent(int32_t n) { return ents[n]; }
  // A player's own record, by his entity's slot: the number in its state names the player he
  // watches while he follows one.
  Q3Client& client_of(const Q3Ent& e) { return clients[&e - ents]; }
  const Q3Client& client_of(const Q3Ent& e) const { return clients[&e - ents]; }
};

// THE SERVER'S CALLS (q3_frame.cpp, q3_players.cpp, q3_turn.cpp, q3_commands.cpp).

// Starts a match: `entities` is the map's entity text, `map` the collision it is played through,
// `time` the level clock (ms), `seed` the random generator's start.
void q3_game_start(Q3Game& g, std::string_view entities, const Q3Collide& map, int32_t time,
                   uint32_t seed, bool restart);
// A client asks in (`g.user_info[n]` set first): empty when let in, else the refusal.
std::string q3_client_connect(Q3Game& g, int32_t n, bool first_time, bool is_bot);
void q3_client_begin(Q3Game& g, int32_t n);
void q3_client_userinfo_changed(Q3Game& g, int32_t n);
void q3_client_disconnect(Q3Game& g, int32_t n);
// A move command arrived for client `n`.
void q3_client_command_arrived(Q3Game& g, int32_t n, const gc::Q3Command& cmd);
// A command client `n` typed, split into words as a console splits a line.
void q3_client_typed(Q3Game& g, int32_t n, std::span<const std::string_view> words);
// A line of the server's own console, tried after the server's own commands (its bots, its
// memory): false when the rules do not know it either. A dedicated server's rules know every
// line: whatever is no command of theirs is said to everyone.
bool q3_console_typed(Q3Game& g, std::span<const std::string_view> words);
// The level's clock moved on to `time`.
void q3_game_frame(Q3Game& g, int32_t time);
// The map ends or restarts: what the next start reads (each player's session) is put by.
void q3_game_end(Q3Game& g);

}  // namespace shooters_edge::server
