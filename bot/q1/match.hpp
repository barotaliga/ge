// A TEAM GAME OF BOTS OVER OUR SERVER, RECORDED: two teams of fighters (shooterbots/fighter.hpp,
// the team's plan shooterbots/team.hpp) play the baseline mod with `teamplay 1` on a map file, each
// fighter at the controls of a qw-protocol client (qw_client.hpp's `brain`) talking to our server
// (qw_server.hpp) over the simulated network, so every move goes through the protocol as a
// person's would; the server keeps a multiview recording of the whole game (qw_record.hpp),
// the file a demo player opens (`.mvd`).
//
// THE MAP: any map file (a version 29 or BSP2 map), its nav graph built off its world hull with
// its doors as movers the proofs leave out and its plats as movers ridden (the travel off the
// entity's `height`, else its model's height less 8). The fighters read the map's items off its
// entity text, as a client that loaded the map would.
//
// THE REPORT: each player's team, frags, deaths, shots, pickups and the commands spent in each
// mode and each role, the teams' totals and plans, the frag log, the paths (for a picture), and
// the recording's bytes. The server's clock and the network's are the run's only clocks, so a run
// replays to the bit: `digest` folds every player's origin and health a frame.
//
// ge:summary A recorded team game of bots over our server: fighters on clients, an MVD of it
// ge:keywords team-match run_team_match 4on4 teamplay bots fighters mvd multiview recording
// ge:keywords qw-server simulated-network nav doors plats team-game record client_fed mirror
// ge:skill shooter bots net
// ge:test tests/shooters_edge_team_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "bot/brain/bot_view.hpp"
#include "bot/brain/features.hpp"
#include "bot/brain/pilot.hpp"
#include "bot/brain/view_book.hpp"
#include "progs/file.hpp"
#include "shooter/vec.hpp"
#include "shooterbots/aim.hpp"
#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/hotspots.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/temper.hpp"
#include "shooterbots/traits.hpp"
#include "shooters_edge/bots/bot_table.hpp"
#include "shooters_edge/classic/locs.hpp"
#include "shooters_edge/labs/chase_read.hpp"
#include "shooters_edge/profiles/items.hpp"
#include "shooters_edge/q1/net/qw_hits.hpp"

namespace ge::shooterbots {
struct Fighter;
}
namespace shooters_edge::net {

namespace sh = ge::shooter;

namespace sb = ge::shooterbots;

struct TeamSide {
  TeamSide(std::string n = "red", int c = 4) : name(std::move(n)), colour(c) {}
  std::string name;
  int colour;  // top and bottom
  std::vector<sb::AimSkill> skills = {sb::AimSkill::expert, sb::AimSkill::average,
                                      sb::AimSkill::average, sb::AimSkill::novice};
  std::vector<sb::Temper> tempers;  // each player's temperament (missing: balanced)
  // Each player's traits over his skill's and temperament's preset ("aim_rl=9/timing=3",
  // shooterbots/traits.hpp; missing or empty: the preset).
  std::vector<std::string> traits;
  // The side's bot features over each skill's preset (shooterbots/features.hpp: "-dodge,+rj",
  // "plain"; empty: the preset), for every player on it.
  std::string features;
  std::vector<std::string> names;  // the players' (empty: the team's name and a number)
  // A trained where head its players claim their key areas with (shooterbots/where.hpp; null:
  // the mind's own rules).
  std::shared_ptr<const sb::Net> where;
};

struct TeamMatchOptions {
  std::span<const uint8_t> map;  // the map file
  std::string map_name = "halls";
  std::string entities;    // in place of the map's entity text (empty: the map's own)
  ge::classic::Locs locs;  // the map's place names, `from` where (none: named off its items)
  sb::ViewBook view_book;  // where people look on the map (none: the bots' own calm view)
  // The server's hot file for the map (shooterbots/hotspots.hpp; no events: none), its fights the
  // `hotspam` feature's blind rockets go to.
  sb::HotSpots hot;
  const ge::progs::Progs* progs = nullptr;  // the baseline mod, compiled
  TeamSide teams[2] = {TeamSide("red", 4), TeamSide("blue", 13)};
  int frames = 46154;  // server frames of 13 ms (ten minutes)
  int timelimit = 0;   // minutes the mod ends the match at (0: none)
  // The deathmatch mode: 1 the items on the map; 4 every spawn armed with everything and full of
  // it, nothing to gather (the baseline mod's rules/common_dmm4.cpp): the duel that tests aim and
  // move.
  int deathmatch = 1;
  // More of the server's settings, each a console line ("k_disallow_weapons 16"), set before
  // the map starts.
  std::vector<std::string> settings;
  uint32_t seed = 1;    // the mod's generator; fighter k's hands seed + 31 k
  bool record = true;   // keep the multiview recording
  bool packed = false;  // record it packed (qw_record.hpp: a `.mvdz`)
  // Every player's own client recording twice: his client's, kept from before it connects, and
  // the server's of what it sent him (sv_demo_pov, qw_pov_record.hpp); in `TeamMatchReport::pov`.
  bool pov = false;
  bool pov_clock =
      true;  // with `pov`: the clients send their clock (kGeClock); false: classic clients, none of
  // the game's own set
  int path_every = 8;  // a path point every this many frames
  // A weapon drill: every player holds only this weapon (its bit in the baseline mod), its
  // ammunition topped up, so the hit rates measure one weapon's aim over the whole match (0: a
  // normal match).
  int32_t drill = 0;
  // Every fighter reads only what its own client was sent (bot/q1/mirror.hpp), as it must on a
  // server it cannot read; false: it reads our server's world, as before.
  bool client_fed = false;
  // The network between every client and the server, one way (0: a LAN), with a jitter of a
  // tenth of it: 50 is a round trip of about 100 ms, a player across an ocean.
  double latency_ms = 0;
  double loss = 0;       // the share of packets the network loses each way, 0..1
  bool antilag = false;  // the server rewinds hitscan to what the shooter saw (its antilag)
  bool lead_lag = true;  // the fighters lead their shots on the round trip (false: as on a LAN)
  // Called after each fighter's command (player `k` of the match, the world it read, its
  // command) with `on_command_ctx`: a lab's per-command trace. Null: none.
  void (*on_command)(void* ctx, int k, const bots::Fighter& f, const ge::shooterbots::BotView& w,
                     const sh::MoveCmd& cmd) = nullptr;
  void* on_command_ctx = nullptr;
  // Every fighter's decisions recorded on this (`follow` by its slot; engine/ai/why.hpp), for a
  // lab's decision log (labs/why_log.hpp); recording decides nothing. Null: none.
  ge::ai::Why* why = nullptr;
  // A clock for a load test (nanoseconds, the caller's; null: nothing timed): the server's frame
  // and the clients' ticks are timed on it, measured and never in `digest`.
  int64_t (*clock_ns)() = nullptr;
};

struct TeamPlayer {
  std::string name;
  int team = 0;
  int slot = -1;
  sb::AimSkill skill = sb::AimSkill::average;
  sb::Temper temper = sb::Temper::balanced;
  sb::Traits traits;      // what he played with
  sb::Features features;  // and the behaviours he had (shooterbots/features.hpp)
  float frags = 0;
  int deaths = 0;
  int lava_deaths = 0;  // of them in lava or slime
  int64_t shots = 0, pickups = 0, switches = 0, packs = 0, held_fire = 0;
  int64_t reactions = 0,
          pre_aimed = 0;           // sightings reacted to, and pre-aimed (shooterbots/bot.hpp)
  int64_t strokes = 0, lifts = 0;  // the mouse hand's strokes and lifts (ai/mouse.hpp)
  int64_t target_kept = 0;         // commands the one in hand was kept over a nearer one (bot.hpp)
  int64_t sound_swipes = 0;        // the view swiped at a sound (bot.hpp `listen`)
  int64_t item_glances = 0;        // the view swiped at a key item's spot (bot.hpp `item_glance`)
  int64_t item_offers = 0;         // commands a key spot was offered to the calm view on
  double react_s = 0;              // the reactions' times, summed
  std::array<HitCount, kHitWeapons> hits{};  // shots and hits by weapon (qw_hits.hpp)
  double given = 0;                          // damage given to enemies (qw_hits.hpp)
  double lead_sum = 0, lead_abs = 0;         // hitscan shots' lead miss (qw_hits.hpp)
  int64_t lead_n = 0;
  // Sampled alive every 4 frames: an enemy in plain view (any way he looks), one seen (in his
  // cone), and an enemy in view while he roams with nobody known.
  int64_t view_n = 0, in_view = 0, seen_n = 0, unnoticed = 0;
  // Of the samples with an enemy in plain view: those it saw one (in its cone), aimed, and was
  // still reacting (no shot yet).
  int64_t in_view_seen = 0, in_view_aiming = 0, in_view_reacting = 0;
  // Of those with none seen: the nearest one in plain view by his yaw off the view, degrees:
  // within 60 (the screen's half width: out of its height, or not yet taken in), 60 to 90, 90 to
  // 135, behind; and of all of them, those while its view was the calm walker's.
  int64_t unseen_off[4] = {}, unseen_calm = 0;
  // Moving (over 100 units/s) with no enemy in plain view, by what held the view (kViewHolders:
  // the aim, a look at a spot, the calm walker, the pilot walking, the pilot flying or hopping,
  // the rest): the samples, and those with the view over 45 degrees off the way it moves.
  int64_t moving_n[6] = {}, moving_off[6] = {};
  int64_t calm_route_off = 0;  // and of the calm walker's, the pilot's own yaw over 45 off
  int64_t trigger_checks = 0, trigger_far = 0, trigger_off = 0;  // shooterbots/fighter.hpp's
  int64_t finger[15] = {};         // the launcher up, by the finger's reason (bots::FingerWhy)
  int64_t finger_view[15] = {};    // and of the samples with an enemy in plain view, loaded
  int64_t finger_band[3][3] = {};  // shooterbots/fighter.hpp's, by range
  int64_t after_shots = 0;         // (`afterfire`) rockets at one just lost from sight
  int64_t ear_shots = 0;           // (`earfire`) rockets at one heard
  int64_t lob_shots = 0;           // (`earlob`) grenades round a corner
  int64_t aim_cleared = 0;         // (`aimclear`) heights raised off a burst
  // (0q) The ledger's error: samples of a live enemy (all, in its sight), and its belief of his
  // body less the truth, summed whole and signed.
  int64_t ledger_n[2] = {};
  double ledger_abs[2] = {}, ledger_bias[2] = {};
  double ledger_truth = 0;      // and the truth summed over every sample (the prior to forget to)
  double ledger_prior[2] = {};  // the miss of a belief that always says kFoeTypical (the floor)
  // And by what it last learned of him (bots::FoeNews, then the typical body): samples, the
  // ledger's miss and the floor's, summed.
  int64_t ledger_by_n[6] = {};
  double ledger_by_abs[6] = {}, ledger_by_prior[6] = {};
  int64_t burst_by[4] = {};  // shooterbots/fighter.hpp's
  // The launcher: taken (a pack's counted), and sampled with the view's: had, and had loaded.
  int64_t rl_pickups = 0, rl_samples = 0, rl_loaded = 0;
  int64_t dives = 0,
          off_graph = 0;       // dives begun into a pocket; thinks spent off the graph or in a pool
  int64_t dives_given_up = 0;  // dives turned back, late or short of air
  double dive_wet_s = 0;       // time in the water on a dive
  int64_t mode_commands[4] = {}, role_commands[5] = {};  // by bots::Role
  int64_t claim_role_commands[5] = {};  // the same with a claim held (an area its own)
  int64_t weapon_commands[bots::kMostWeaponNumber + 1] = {};  // by the weapon's number
  int64_t pilot_modes[sb::kPilotModes] =
      {};  // live commands in each pilot mode (shooterbots/pilot.hpp)
  int64_t plans = 0, stuck = 0, lost = 0, waits = 0, barred = 0;
  int64_t goal_changes = 0;  // its item goal changed (shooterbots/fighter.hpp's commitment)
  int64_t surfaced = 0, surface_failed = 0;  // up for air, rises given up (shooterbots/water.hpp)
  int64_t on_the_way = 0;  // short goals taken up on the way (shooterbots/fighter.hpp)
  int64_t took[profiles::kItemKinds] = {};  // pickups by the item's kind (shooterbots/fighter.hpp)
  int64_t swim_fights = 0;                  // commands swum with the view on an enemy in sight
  // Every death's pack it came to know of, by how its place was known (shooterbots/packs.hpp
  // `PackFrom`); its guesses of the weapon in them, right, launchers guessed and truly in them;
  // its trips to one, packs reached and seen gone.
  int64_t packs_known[5] = {};
  int64_t pack_guesses = 0, pack_right = 0, pack_guess_rl = 0, pack_truth_rl = 0;
  int64_t pack_trips = 0, pack_reached = 0, pack_seen_gone = 0;
  int64_t wet = 0;           // commands alive waist deep in water
  int64_t wet_why[12] = {};  // and by cause (shooterbots/fighter.hpp kWetWhy)
  double wet_speed[3] = {};  // wet and aiming, swimming, walking (shooterbots/fighter.hpp)
  int64_t wet_n[3] = {}, wet_still[3] = {};
  float travelled = 0;            // units along the path
  std::string last;               // where he stood at the end, and what he was going for
  std::vector<sh::Vec3f> path;    // every path_every frames
  std::vector<uint8_t> roles;     // beside it: its role, 255 dead
  std::vector<int16_t> known;     // beside it: how many items it knows (recalls) of the map's
  int64_t said = 0;               // team messages it said
  int64_t read = 0, missed = 0;   // its mates' team lines it read, and missed
  int64_t sounds = 0, heard = 0;  // sounds that reached it, and those it took in (hearing.hpp)
  int64_t heard_taken = 0, heard_spawns = 0;  // items heard taken, players heard spawning
  int64_t spam_shots = 0;                     // rockets at the ways into its area
  int64_t outmatched = 0;                     // commands turned from a fight it believed it loses
  int64_t sound_chases = 0;                   // commands going at an enemy it only heard
  int64_t dodging = 0, dodge_turns = 0;       // commands side-stepping in a fight, and turns back
  // The press's commands: weighed, on at him, back, held off near him, not clear (footwork.hpp).
  int64_t press_weighed = 0, press_on = 0, press_back = 0, press_near = 0, press_blocked = 0;
  int64_t rocket_jumps = 0, flips = 0;   // rocket jumps fired on the way, and flips of them
  int64_t escapes = 0, escapes_out = 0;  // rockets out of a pit's liquid, and those landed out
  int64_t bores = 0;  // its launcher left in its pack for a mate (shooterbots/packs.hpp)
  int64_t trap_presses = 0,
          trap_fired = 0;         // a floor trap's button gone for, and fired (`floortrap`)
  int64_t trap_opens = 0;         // the floor traps' floors seen going away (by whoever)
  int64_t trap_kept = 0;          // commands its keys were kept off a trap's button
  int64_t trap_flees = 0;         // runs off a trap's floor as it went (`trapflee`)
  int64_t bridges_seen_gone = 0;  // a bridge believed out seen gone (`bridgeseen`)
  int64_t noroute = 0;            // goals the pilot found no route to (`noroute`)
  int64_t item_first = 0;         // thinks a key item of its own came before a fight (`itemfirst`)
  int64_t chase_held = 0;         // thinks one lost from sight was not followed (`chasekill`)
  int64_t goal_across = 0, goal_ahead = 0, goal_behind = 0;  // `goalfeet`'s fight commands
  int64_t door_errands = 0;  // a shut door's button gone to first (`locked`)
  // and how they ended: open, time up, no way; shut doors gone round instead (`errandworth`)
  int64_t errand_open = 0, errand_timeup = 0, errand_noway = 0, errand_round = 0;
  int64_t rl_hunts = 0;        // (`rlhunt`) thinks going for an enemy launcher's holder
  int64_t show_gate[11] = {};  // (`spamshow`) the carrier's commands by gate (bots::kShowGates)
  int64_t gang_gate[13] = {};  // (`rlgang`) thinks by what held the call off (bots::kGangGateNames)
  // (P1(e)) WHO CARRIES THE LAUNCHER, KNOWN? Samples of a live enemy by [he carries a loaded
  // launcher][it believes so (bots::foe_has_key)]; and of the carriers believed, placed lately
  // (seen or heard within 3 s: what `rlgang` asks).
  int64_t rl_known[2][2] = {};
  int64_t rl_placed = 0;
  // (P1(e)) its deaths and frags in a push it believes in (its role pushing or not), by the push's
  // kind (0 a base's, 1 on an enemy launcher's holder, `rlgang`) and phase (0 gathering, 1 gone in)
  int64_t push_deaths[2][3] = {}, push_frags[2][3] = {};
  int64_t passed[5][21] = {};  // key items passed near, by item and reason (bots::kPassReasons)
  int64_t bridge_errands = 0;  // and of those, a bridge's button gone to first
  int64_t gap_jumps = 0, gap_landed = 0;  // gap tricks jumped out of a hop, and landed across
  int64_t gap_refused = 0;                // gap tricks given up (no jump lands across)
  int64_t gap_near = 0;                   // (`gapnear`) routes planned round a gap too near
  int64_t hops = 0, hop_jumps = 0;        // hop stretches entered, and jumps pressed in them
  int64_t circles = 0;                    // hops started by a circle jump
  double circle_speed = 0;                // and their takeoff speeds, summed
  int32_t recipe_asks = 0, recipe_commits = 0, recipe_aborts = 0, recipe_takeoffs = 0;
  int32_t recipe_cuts = 0, recipe_ranouts = 0;  // ended by a hop left, run out on the ground
  std::array<int32_t, 7> recipe_ends{};         // and by the pilot's restart (sh::RecipeEnd)
  double recipe_speed = 0;  // people's hop starts played (`recipes`): their takeoffs' speeds
  // Goals chained on past a pickup (`chains`): asked by the fighter, planned by the pilot, the
  // pickups run through and run past, and the speed through them, summed.
  int64_t chained = 0;
  int32_t retargets = 0;           // new goals run on to from the node ahead (`retarget`)
  int64_t turned_round = 0;        // commands a turn back was pressed across the run (`uturn`)
  int32_t run_ups = 0, jumps = 0;  // the pilot's run-ups begun again and jumps pressed
  int32_t jumps_flown = 0;         // of the jumps, taken as flown from off the line (`jumpfly`)
  int32_t vias = 0, via_touched = 0, via_missed = 0;
  double via_speed = 0;
  int64_t watching = 0;  // commands standing with the view on a way in (shooterbots/watch.hpp)
  double speed_sum = 0;  // its speed across the floor, summed over its commands alive
  double mode_speed[sb::kPilotModes + 1] = {};  // and by the pilot's mode, with each mode's count
  int64_t mode_n[sb::kPilotModes + 1] = {};
  int64_t mirrored = 0, predicted = 0;  // client-fed: commands on its client's world, predicted
  double lag_s = 0;                     // client-fed: the round trips its aim led by, summed
  int64_t lag_n = 0;                    // and their count
  double mirror_err = 0;                // client-fed: summed units between its own place as its
  int64_t mirror_err_n = 0;             // world holds it and the server's, alive, and the count
};

struct TeamTotals {
  float frags = 0;
  int deaths = 0;
  int64_t plans = 0, rushes = 0, quads = 0, held_shots = 0, callouts = 0;
  int64_t quad_pickups = 0;                // the quad taken by a member
  int64_t messages = 0;                    // team messages said
  int64_t fetches = 0, fetched = 0;        // the armour's taker's trips (`fetch`), and those taken
  int64_t rl_fetches = 0, rl_fetched = 0;  // a launcher's taker's trips (`rlfetch`), and had
  int64_t rl_fetch_end[4] = {};            // and the others' ends (shooterbots/team.hpp)
  int64_t hold_left = 0, hold_taken = 0, hold_plans = 0;  // (`holdpoint`, shooterbots/team.hpp)
  int64_t fetch_end[5] = {};  // the rest's ends: role, gone, time, death, retreat
  int64_t lost_seen = 0, retakes = 0, spam_shots = 0;  // areas worked out lost, retaken; spam
  int64_t pushes = 0, joins = 0;                       // pushes on the base called, and joined
  int64_t hot_camps = 0;  // (`hotcamp`) holding plans at the hot file's camping spots
  int64_t hot_shots = 0;  // (`hotspam`) spam rockets at the hot file's spots
  int64_t rushes_strong = 0, rush_strength_flips = 0;  // the quad's rushes (shooterbots/team.hpp)
};

// A button on the map, as the fighters read it (shooterbots/buttons.hpp).
struct TeamButton {
  sh::Vec3f at;
  bool shoot = false;              // opened by a shot, not a touch
  std::vector<sh::Vec3f> doors;    // the middles of the doors it opens
  std::vector<std::string> opens;  // the items behind them
  sh::Vec3f from;                  // where a player presses (or shoots) it from
  // its door errands over the match, every player's: begun, open, time up, no way, gone round
  int64_t errands[5] = {};
};

// The key items whose lying untaken is broken down (TeamMatchReport::lying), and the causes.
constexpr int kLyingItems = 6, kLyingWhy = 6;
inline constexpr const char* kLyingItemNames[kLyingItems] = {"ga", "ya", "ra", "mh", "quad", "rl"};
inline constexpr const char* kLyingWhyNames[kLyingWhy] = {"unknown", "unwanted", "busy",
                                                          "going",   "near",     "on-it"};
// A launcher lying with a fighter alive within kRlNear of it who holds none (TeamMatchReport::
// rl_near): what that fighter made of it: believed gone, fighting, going for it, going for another
// item, no item goal; and the role of those not going for it (fighter.hpp `Role`).
constexpr int kRlNearWhy = 5;
constexpr float kRlNear = 600;
inline constexpr const char* kRlNearWhyNames[kRlNearWhy] = {"gone", "fight", "going", "other",
                                                            "none"};

struct TeamMatchReport {
  bool ok = false;
  std::string error;  // why it did not run, with the next step
  int frames = 0;
  // With `clock_ns`: the server's frame (mean, p99, worst) and every client's tick together a
  // frame, in microseconds (measured). `net_bytes`: every datagram's bytes, both ways.
  double frame_us_mean = 0, frame_us_p99 = 0, frame_us_max = 0, bots_us_mean = 0;
  int64_t net_bytes = 0;
  double seconds = 0;  // the server's time at the end
  std::vector<TeamPlayer> players;
  TeamTotals teams[2];
  // Shots, hits and damage by the target's state, and the frames lived in each (qw_hits.hpp).
  std::array<HitCount, kTargetStates> pellets_at{}, rockets_at{};
  std::array<double, kTargetStates> given_at{};
  std::array<int64_t, kTargetStates> frames_at{};
  // The key items (kLyingItems) sampled every 4 frames: the samples, those it lay on its spot, and
  // of those, by what the fighters made of it (kLyingWhy): nobody alive believed it there; some
  // believed it there and none wanted it; one wanted it while fighting; one on its way to it,
  // within 400 units of it, or standing on it (within 64: an armour no better than his own).
  std::array<int64_t, kLyingItems> lying_n{}, lying{};
  std::array<std::array<int64_t, kLyingWhy>, kLyingItems> lying_why{};
  // of those, the samples when someone alive could take it (an armour: one whose own is worse)
  std::array<int64_t, kLyingItems> lying_takers{};
  std::array<int64_t, kRlNearWhy> rl_near{};  // (kRlNearWhy) samples, by fighter
  std::array<int64_t, 5> rl_near_role{};      // of those not going for it, by role
  // of those going for another item or none: the launcher in sight, its run within 2.5 s
  int64_t rl_near_idle = 0, rl_near_idle_seen = 0, rl_near_idle_close = 0;
  std::vector<std::string> frag_log;
  std::vector<std::string> chat;    // every team message, "t team name: words", in time order
  std::vector<std::string> prints;  // every print the first player's client was sent (obituaries)
  // Every death: "t player x y z liquid mode link x y z mode" (the liquid the body was in: water,
  // slime, lava or -; the pilot's mode and the kind of link it was on; where it was 3 s before
  // and its mode then), in time order.
  std::vector<std::string> deaths;
  // Each key item's showing, once taken: when it showed, the item, how long it lay, the bots going
  // for it, the nearest bot's distance, then each bot (name:goal or GOING:mode:distance).
  std::vector<std::string> shows;
  // A fight's end with the enemy gone from sight alive, read off the server's truth as se-people
  // reads a recording, each bot's gone put down to its mind then (labs/chase_read.hpp).
  shooters_edge::labs::ChaseRead chase;
  std::vector<float> team_frags[2];  // every path_every frames
  std::vector<sh::Vec3f> item_at;    // the items as the fighters know them, for a picture
  std::vector<std::string> item_name;
  std::vector<TeamButton> buttons;      // the map's buttons and what each opens
  std::vector<sh::Vec3f> item_node_at;  // the nav node each item is gone for at
  std::vector<bool> item_routed;        // whether a route leads to it from the map's main part
  sh::Vec3f lo, hi;                     // the nav grid's bounds
  int64_t nav_nodes = 0, nav_links = 0;
  std::vector<sh::Vec3f> nav_points;  // every node's origin (a picture's floor)
  std::vector<uint8_t> nav_reached;   // beside it: reached from the first spawn (1) or not
  int64_t movers = 0, teleport_links = 0;
  int64_t hot_jump_links = 0;  // (`hotjumps`) the hot file's rocket jumps the nav proved
  int64_t closed_links = 0;                // links into water cut (nav_close_entries)
  int64_t swim_wet = 0, swim_leading = 0;  // the swim field's wet cells, and those with a way out
  int64_t dives = 0;        // pockets only the water reaches, each with a field to dive in by
  double nav_build_ms = 0;  // measured
  // The nav's links along a lip over lava or slime, and a side step off into it (map_nav.hpp).
  int64_t nav_brink_links = 0, nav_side_brink_links = 0;
  int hold_item = -1, quad_item = -1;
  std::string locs_from;                     // where the place names came from
  int64_t locs = 0;                          // how many points they name
  std::vector<ge::classic::Loc> places;      // each place once, at its points' middle
  int64_t lines_read = 0, lines_missed = 0;  // team lines the fighters read and missed
  std::string plan;   // the map's team plan as lines (shooterbots/map_plan.hpp)
  std::string goals;  // and its goals, a line each (shooterbots/goals.hpp)
  int32_t plan_areas = 0, plan_base = -1;
  uint64_t digest = 0;
  int64_t faults = 0;
  std::vector<uint8_t> mvd;  // the recording
  // With `pov`: each player's own recording as his client kept it, and as the server wrote it.
  struct PovPair {
    std::string name;
    std::vector<uint8_t> client, server;
  };
  std::vector<PovPair> pov;
};

TeamMatchReport run_team_match(const TeamMatchOptions& opt);

// The fixture halls (kits/brush's sample fixture) furnished for a team game: eight deathmatch
// spawns, the 150 armour in the vault, the quad in the side room, the rocket launcher in the hall,
// a mega health in the corridor, health, shells and rockets about.
extern const char* const kTeamHallsEntities;
// The halls as a version 29 map file: the same bytes a server and its bots load.
bool team_halls_bsp(std::vector<uint8_t>& bsp, std::string& error);
// A game folder holding the halls: `<root>/id1/maps/halls.bsp`, for a server hosted in a test or a
// lab (its `root`) and the sebot clients beside it (their `basedir`). False with `error`.
bool team_halls_folder(const std::string& root, std::string& error);

}  // namespace shooters_edge::net
