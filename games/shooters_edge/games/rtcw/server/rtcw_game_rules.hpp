// THE GAME'S RULES ON THE SERVER, for both releases: what a served match (net/rtcw_serve.hpp) puts
// a level, a client and a command to. They hold the level's state (`RtcwGame`), its entity space,
// and in single player the campaign beside it; they know no connection.
//
// - **A level** (`rtcw_rules_start`): the game made ready for the release's game type, the map's
//   entity text read. Single player spawns it by the campaign's table (`rtcw_sp_spawn_level`),
//   puts each entity's single-player half in `game.sp`, and starts the campaign on the map's two
//   script files; multiplayer numbers its brush-model blocks from the first entity past the
//   clients. Either way every block with a brush model is linked into the space with that model,
//   so players collide with doors, crates and walls of brushes; triggers are linked unsent. The
//   spots players appear at are read from the text by class.
// - **A client** (`rtcw_rules_connect`, `rtcw_rules_begin`): connected with its info (its name
//   told everyone as the player's text), then begun. In single player the player appears at the
//   level's start (the one marked initial, else one nobody stands on, picked by the dice); in
//   multiplayer a new client watches from the intermission spot until it picks a side
//   (`team r|b|s`, typed), then appears at one of its side's spots. Nine units above the spot,
//   facing its angles.
// - **A command** (`rtcw_rules_move`): the player's move (defs/rtcw_move.hpp) through the space
//   (the single player server traces the player's capsule, the multiplayer one its box), then the
//   player written as the entity others see (defs/rtcw_player_entity.hpp) and linked again.
// - **A frame** (`rtcw_rules_frame`): the level's time advances, the campaign's step runs (single
//   player), the movers move (a team as one, put back whole when blocked), the doors whose run
//   ended reach their end or start to shut, then each player's entity is written once more,
//   snapped whole, as the frame ends.
// - **Doors** (single player): the map's sliding and swinging doors (rtcw_game_doors.hpp) opened
//   by the characters' uses the campaign leaves after their moves; a blocked door turns back.
//   After every single player move (the player's and each character's, its body linked where it
//   ends) the campaign is shown what the move touched (`rtcw_campaign_moved`), and each door it
//   leaves in `campaign.uses` is used as that character at once.
// - **What a player reaches** (single player): the activate button going down uses what lies within
//   96 units straight ahead of the eye (a trigger in between stops the reach), softly while walk
//   is held; the kick, once a second and never while leaning, kicks it, which only a swinging
//   door minds. What opens and what is found locked are noises the campaign's characters hear, a
//   soft use none.
//
// - **Bodies** play their figures' animation scripts (rtcw_body_anims.hpp) as they move, are hurt
//   and die, and the sound a script names with a clip is heard from the body.
//
// What the rules ask of the server is left for it to read and empty: changed texts (by number),
// lines to clients and clients to drop, doors that opened or shut, console lines, what they
// printed, and a fault when the level cannot run.
//
// ge:summary Return to Castle Wolfenstein's rules on the server: level start, clients, commands,
// ge:summary the frame with the campaign's step
// ge:keywords rtcw rules game-rules level-start spawn-spot connect begin team move frame
// ge:keywords campaign-step brush-model player-text limbo spectator use-key kick reach
// ge:skill shooter net
// ge:test tests/rtcw_serve_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_shots.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_frame.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_flag_things.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_foreign_parts.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_bats.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_breaks.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_devices.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_doors.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_dressing.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_fires.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_furniture.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_items.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_lights.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_mounted.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_perils.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_switches.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_targets.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_told.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_space.hpp"

namespace shooters_edge::server {

// What a match leaves out, by the bits of `dmflags`.
inline constexpr int32_t kRtcwPlaySoftFalls = 8, kRtcwPlaySilent = 32, kRtcwPlayNoClips = 64;

// The setting `sv_wear`, one thing in the campaign and in a match.
inline constexpr const char* kRtcwWearHelp =
    "Whose weapons the players' fire as, from the next map on: another classic game's numbers and "
    "shots from this game's own.";
inline constexpr const char* kRtcwWearValues =
    "empty: this game's own (the default); q1: Quake's; q2: Quake II's; q3: Quake III Arena's";

// The settings `sv_grapple` and `sv_techs` (rtcw_flag_things.hpp): the first in both, the techs in
// a match alone.
inline constexpr const char* kRtcwGrappleHelp =
    "Whose grapple the players have on a key of its own (+hook), from the next map on.";
inline constexpr const char* kRtcwGrappleValues = "empty: none (the default); q2: Quake II's";
inline constexpr const char* kRtcwTechsHelp =
    "Whose techs lie about the match, one to a player, from the next map on.";
inline constexpr const char* kRtcwTechsValues =
    "empty: none (the default); q2: Quake II's four (Disruptor Shield, Power Amplifier, Time "
    "Accel, AutoDoc)";

// The setting `sv_monsters` (rtcw_campaign_guest.hpp), the campaign's alone.
inline constexpr const char* kRtcwMonstersHelp =
    "Whose monsters stand in the place of the campaign's enemies, from the next level on: another "
    "classic game's, each with its own attacks and voice.";
inline constexpr const char* kRtcwMonstersValues =
    "empty: this game's own (the default); q1: Quake's; q2: Quake II's";
// The setting `cr_monsters_match` (rtcw_cast_might.hpp), beside it.
inline constexpr const char* kRtcwMonstersMatchHelp =
    "Whether another game's monsters are as hard as the enemies they replace, from the next level "
    "on: with their health, and doing as much harm.";
inline constexpr const char* kRtcwMonstersMatchValues =
    "1: as hard as those they replace (the default); 0: by their own numbers";

// The setting `g_enableBreath`, in both the campaign and the match.
inline constexpr const char* kRtcwBreathHelp = "Whose breath is seen in the cold.";
inline constexpr const char* kRtcwBreathValues =
    "0: no one's; 1: those whose map says it is cold (the default); 2: everyone's";
// The settings `sv_physics` and `sv_body` (rtcw_worn_move.hpp), in both as well.
inline constexpr const char* kRtcwPhysicsHelp =
    "Whose physics the players run, jump and collide by, at once: another classic game's or this "
    "game's own.";
inline constexpr const char* kRtcwBodyHelp =
    "Whose player's box the players have, and how they crouch in it, from the next map on: another "
    "classic game's or this game's own.";

// The setting `cr_items_look`, in both too: told to who joins, and nothing the rules read.
inline constexpr const char* kRtcwLookHelp =
    "What the weapons and items look and sound like to the players, by rules that stay as they "
    "are.";
inline constexpr const char* kRtcwLookValues =
    "empty: this game's own (the default); se: Shooter's Edge's own";

struct RtcwRulesSettings {
  gc::RtcwRelease release = gc::RtcwRelease::kSingle;
  int32_t game_type = gc::kRtcwGameSingle;
  int32_t skill = 1;
  int max_clients = 64;
  std::string map_name;
  // Whose weapons the players' fire as: "q1", "q2" or "q3", empty: their own (rtcw_worn_arms.hpp).
  std::string wear;
  // Whose movement the players have, and whose box (rtcw_worn_move.hpp): named the same way.
  std::string physics, body;
  std::string grapple, techs;  // "q2" or empty: none (rtcw_flag_things.hpp)
  std::string items_look;  // "se": the players see Shooter's Edge's own things; empty: the game's
  // The campaign: whose monsters stand in for its enemies ("q1", "q2"; empty: none do).
  std::string monsters;
  bool monsters_match = true;  // each as hard as the one it stands for
  std::string breath = "1";    // the campaign: `g_enableBreath`, told to the player
  bool cheats = false;         // the player may type them (rtcw_game_cheats.hpp)
  // Multiplayer: the map is another game's (rtcw_foreign_map.hpp), which the sides fight over for
  // kills alone, and does what no map of this game's does (rtcw_foreign_parts.hpp).
  bool foreign = false;
  // Multiplayer (rtcw_match.hpp): how often each side's fallen come back (the Axis, the Allies),
  // how many bodies a player has in all (0: no end), and a fight with knives alone.
  std::array<int32_t, 2> wave_ms{30000, 30000};
  int32_t most_lives = 0;
  // The same for each side alone, in its place where either is set.
  std::array<int32_t, 2> side_lives{};
  // Who is let in, and who is removed (rtcw_match_gate.hpp): the addresses kept out (or, with
  // `bans_shut_out` off, the only ones let in), the password, whether one whose lives ran out may
  // not come back as a new player, and the seconds a player may do nothing for (0: no end).
  std::string bans, password;
  bool bans_shut_out = true, lives_once = true;
  int32_t idle_s = 0;
  // The seconds the fallen may lie waiting for a medic (0: until they ask to go), how many may be
  // on the two sides together (0: any number), and the line a joining player reads.
  int32_t force_limbo_s = 0, most_fighting = 0;
  std::string motd, web_page;
  // What a recording of a player's controls joins as: his side, class and gun (`g_hostPlays`).
  std::string host_plays;
  // The minutes a round lasts where the map's script sets none (0: no end); the server's own, in
  // place of the script's (0: the script's), as for the seconds between waves.
  double time_limit = 0;
  int32_t own_time_limit = 0;
  std::array<int32_t, 2> own_wave_s{};
  bool knives_only = false;
  bool friendly_fire = true;  // a teammate's blows hurt
  // How bodies move and are moved: the running speed, what they fall at (0: as the map says), and
  // how hard blows drive them, 1000 the usual; harmless falls, silent steps, guns without clips;
  // moves cut into steps of `step_ms` where they are cut at all.
  int32_t run_speed = gc::kRtcwDefaultSpeed, own_gravity = 0, knockback = 1000;
  int32_t play_flags = 0;  // kRtcwPlay*
  bool cuts_moves = false;
  int32_t step_ms = 8;
  // The revived are up at once, and guarded for `quick_guard_ms` (rtcw_match_revive).
  int32_t quick_revival = 0, quick_guard_ms = 1000;
  bool aims_at_seen = false;  // rounds meet the others where the shooter saw them
  bool swaps_always = false;  // a stopwatch's sides change places at every start
  // The match's stages (rtcw_match_stage.hpp): the seconds a warmup counts (below 0: a match is
  // fought at once), and whether players keep their sides through a match, which then waits for
  // `least_players`.
  int32_t warmup_s = -1;
  bool hold_sides = false;
  int32_t least_players = 8;
  bool even_sides = false;  // nobody joins the side that has more
  // Votes and complaints (rtcw_match_votes.hpp): a bit for each kind of vote, what a teammate may
  // be complained of before it is removed, and the line that changes the map (empty: none).
  int32_t votes_allowed = 255, most_complaints = 3;
  std::string next_map;
  // Chat (rtcw_match_talk.hpp): how many voice lines a player may call in half a minute, and
  // whether the server's log keeps what is said.
  int32_t voice_calls = 4;
  bool keeps_talk = false;
  // The match's log (rtcw_match_log.hpp) is written, and each step of the map's script printed.
  bool keeps_log = false, tells_scripts = false;
  bool smooth_others = true;  // clients are told how the others move, not only where they are
  // How long each class's charge bar takes to fill.
  int32_t soldier_charge_ms = 20000, medic_charge_ms = 45000, engineer_charge_ms = 30000,
          lieutenant_charge_ms = 40000;
  // The map's entity script (`maps/<map>.script`; a match: rtcw_match_script_file says which) and
  // single player's cast script (`.ai`).
  std::string entity_script, cast_script;
  // Single player: the map's two bot maps (`maps/<map>_b0.aas` small, `_b1.aas` large), which the
  // characters walk over; empty leaves them standing.
  std::vector<uint8_t> bot_small, bot_large;
  // Single player: the bot maps' route caches (`maps/<map>_b0.rcd`, `_b1.rcd`), which let a
  // character that cannot reach a noise look towards it; empty, it does not.
  std::vector<uint8_t> route_small, route_large;
  // Where the figures' animation tables and scripts are read from; none, bodies play none.
  RtcwAnimFiles anims;
  // Single player: what the player carried out of the level before (rtcw_passage.hpp), taken by the
  // level it is for; and the host's clock as the level starts, which its own saves are dated by.
  RtcwLuggage carried;
  int64_t started_unix = 0;
};

// The length every move of a match is cut into; 0: none.
inline int32_t rtcw_step_of(const RtcwRulesSettings& set) {
  return set.release == gc::RtcwRelease::kMulti && set.cuts_moves ? set.step_ms : 0;
}

// Whether players have only so many lives.
inline bool rtcw_lives_counted(const RtcwRulesSettings& set) {
  return set.most_lives > 0 || set.side_lives[0] > 0 || set.side_lives[1] > 0;
}

// A save the level made of itself (rtcw_opening.hpp), and the slot it is for.
struct RtcwOwnSave {
  std::string slot;
  std::vector<uint8_t> bytes;
};

// A line the rules send a client (-1: everyone).
struct RtcwClientText {
  int client = -1;
  std::string text;
};

// A door that opened or shut, for the server's sight.
struct RtcwDoor {
  int32_t entity = 0;
  bool open = false;
};

// Where a player may appear: its class's spot.
struct RtcwSpot {
  std::string class_name;
  sh::Vec3f origin, angles;
  int32_t spawnflags = 0;
  int32_t entity = -1;  // its number in the level
  std::string name;     // what a flag moves it by
};

// The camera of a scene the player watches: its entity (-1: none), and where it is.
struct RtcwCamera {
  int32_t entity = -1;
  sh::Vec3f at;
};

enum class RtcwSeatState : uint8_t { kEmpty, kConnected, kPlaying };

// The sides of a multiplayer match (and the kept value that says which one a player is on).
inline constexpr int32_t kRtcwTeamFree = 0, kRtcwTeamAxis = 1, kRtcwTeamAllies = 2,
                         kRtcwTeamSpectator = 3;
inline constexpr int kRtcwKeptTeam = 3;
// The kept value that says how far through its kick a player is (0: not kicking), by 50 ms.
inline constexpr int kRtcwKeptKick = 15;

struct RtcwSeat {
  RtcwSeatState state = RtcwSeatState::kEmpty;
  std::string info, name;
  int32_t team = kRtcwTeamFree;
  int32_t ping = 0;  // ms, as the server measured it
  gc::RtcwMoveKeep keep;
  gc::RtcwCommand last;
  gc::RtcwRecoil recoil;     // single player: the last shot through a scope
  bool tireless = false;     // a cheat: its legs never tire
  int32_t recoil_until = 0;  // level ms it throws the view about until
  int32_t hint_due = 0;      // level ms what it looks at is next looked up (rtcw_game_hints.hpp)
  int32_t kick_until = 0;    // level ms: the leg is out, and no other kick starts, until then
  // Another game's weapon pressed and yet to strike or let go (rtcw_worn_shots.hpp): the level ms
  // it does, 0 when none is on its way, and the weapon it was pressed with.
  int32_t strike_due = 0, strike_weapon = 0;
  bool left_barrel = false;  // Quake's nailgun fires its other barrel next
};

// Text numbers the rules write: when the level began, and each player's text.
inline constexpr int32_t kRtcwTextLevelStart = 13;
constexpr int32_t rtcw_player_text(gc::RtcwRelease release) {
  return release == gc::RtcwRelease::kSingle ? 544 : 576;
}

struct RtcwGameRules {
  RtcwRulesSettings set;
  RtcwGame game;
  RtcwSpace space;
  ge::bsp::BrushTracer* tracer = nullptr;  // what sweeps the map in `space` (null: no brushes)
  RtcwCampaign campaign;
  RtcwSpLevel level;  // what the map spawned
  // Single player: a level read from a save (rtcw_save.hpp) stands still until its player is back.
  bool held = false;
  int32_t fell_at = -1;  // single player: the level ms its player died, -1 while he lives
  std::vector<RtcwSeat> seats;
  // Single player: each seated character's move state and last command, by client slot (the
  // campaign fills `campaign.cast_commands`; the frame runs them through the player's move).
  std::array<gc::RtcwMoveKeep, kRtcwGameClients> cast_keep{};
  std::array<gc::RtcwCommand, kRtcwGameClients> cast_last{};
  // How unsteady each player's aim was as its last move began: a shot goes by this, its own kick
  // unsettles only the next.
  std::array<int32_t, kRtcwGameClients> aim_was{};
  // The campaign's cast each slot's move state belongs to: a slot seated anew starts afresh.
  std::array<int32_t, kRtcwGameClients> cast_owner = [] {
    std::array<int32_t, kRtcwGameClients> none{};
    none.fill(-1);
    return none;
  }();
  // The level's doors (rtcw_game_doors.hpp).
  RtcwDoors door_parts;
  RtcwBreaks breaks;            // what can be broken (rtcw_game_breaks.hpp)
  RtcwItems items;              // what lies about (rtcw_game_items.hpp)
  RtcwSwitches switches;        // what sets other things off (rtcw_game_switches.hpp)
  RtcwFittings fittings;        // lights, alarms and the like (rtcw_game_lights.hpp)
  RtcwFurnishings furnishings;  // chairs and barrels (rtcw_game_furniture.hpp)
  RtcwDressings dressings;      // the models that dress a level (rtcw_game_dressing.hpp)
  RtcwDevices devices;          // turning brushes, wall rockets, emitters
  std::vector<RtcwHung> hung;   // what level scripts hung on other things
  RtcwSwarms swarms;            // single player: bats and the spirits' gates
  RtcwForeignParts foreign;     // multiplayer: what another game's map does
  RtcwTargets targets;          // moving parts a shot uses or hurts
  RtcwFlagThings flag;          // Quake II's grapple and techs (rtcw_flag_things.hpp)
  RtcwMatch match;              // multiplayer: sides, waves, the fallen (rtcw_match.hpp)
  RtcwRounds rounds;            // kept from one round to the next
  RtcwCamera camera;            // single player: the scene watched (rtcw_game_camera.hpp)
  int32_t noises = 0;  // single player: steps, landings and doors the characters could hear
  // Single player: what each client's body took this frame, and the events told at places.
  std::array<RtcwWounds, kRtcwGameClients> wounds{};
  std::array<RtcwPeril, kRtcwGameClients> perils{};  // single player: fire, air and depth
  RtcwFires fires;                 // single player: the flames in the air and whom they met
  std::vector<RtcwCrush> crushed;  // single player: by the movers of this frame
  std::vector<RtcwTold> told;
  std::vector<int32_t> speaking;  // things that are no body and said something, until hushed
  std::vector<RtcwMissileInAir> missiles;  // single player: the charges thrown and launched
  std::vector<RtcwSpot> spots;
  int entity_count = 0;  // one past the highest entity number in use
  ge::core::Rng dice = ge::core::make_rng(1);
  gc::RtcwExertVoice voice;
  // What the server reads and empties.
  std::vector<std::string> texts;
  std::vector<int32_t> texts_changed;
  std::vector<RtcwClientText> out, drops;
  std::vector<RtcwDoor> doors;
  std::vector<RtcwOwnSave> saves;
  std::vector<std::string> console;
  std::string printed, fault;
};

// A level on `entities` (the map's entity text) through `map` (its collision), at the server's
// clock `time` (ms). False with `r.fault` when it cannot start.
bool rtcw_rules_start(RtcwGameRules& r, std::string_view entities, const RtcwCollide& map,
                      int32_t time, uint32_t seed);
void rtcw_rules_end(RtcwGameRules& r);
void rtcw_rules_frame(RtcwGameRules& r, int32_t level_ms);
// Single player, within the frame: each character's command the campaign made this frame
// (`campaign.cast_fresh`) run through the player move, its entity linked where it ends.
void rtcw_rules_run_casts(RtcwGameRules& r);
// A player's name as everyone reads it: at most 35 letters, none of them black, no spaces before it
// and at most three together; one with no letters is "UnnamedPlayer".
std::string rtcw_seemly_name(std::string_view asked);
// "" lets the client in; else why not, in a player's words.
std::string rtcw_rules_connect(RtcwGameRules& r, int slot, std::string info, bool first);
void rtcw_rules_begin(RtcwGameRules& r, int slot);
// A held level's player is back in the body its save kept, looking where it looked: it goes on.
void rtcw_rules_resume(RtcwGameRules& r, int slot);
void rtcw_rules_move(RtcwGameRules& r, int slot, const gc::RtcwCommand& cmd);
void rtcw_rules_typed(RtcwGameRules& r, int slot, const std::vector<std::string_view>& words);
void rtcw_rules_info(RtcwGameRules& r, int slot, std::string info);
void rtcw_rules_gone(RtcwGameRules& r, int slot);

}  // namespace shooters_edge::server
