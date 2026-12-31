// THE CAMPAIGN HOST: a single-player program (Quake's own, or a campaign mod) played
// as a chain of maps, the players' state carried from map to map (porting/shooters-edge/
// campaign.md is the specification; docs/shooters-edge.md § Profiles says where it sits).
//
// A campaign owns one runner of the program's rules (rules_runner.hpp; the QC server today) at a
// time, made afresh for every map, and what outlives a map: the settings, `serverflags` and every
// player's spawn parms.
//
// A MAP'S START (`start_level`): the settings carried from the last map; `skill` rounded to the
// nearest whole number, clamped to 0..3 and written back; `registered` from the content (the
// host's `CampaignOptions::registered`: the packs carry the full game); `coop` on forces
// `deathmatch` 0; the episodes in order (campaign_episodes.hpp: `sv_episodes_done` gains the
// runes carried in, the start map's `serverflags` every done episode's, its bars shut in front of
// episodes not yet open); the program's `serverflags`, `deathmatch`, `coop` and `teamplay` written
// before the world spawns (qc_server.hpp's `load_map`); the loop on the single-player clock
// (shooter/frame.hpp), the server's time 1.0, and two physics frames of 0.1 s run before anyone
// joins; then every player enters: with SetNewParms on a new game, with the parms SetChangeParms
// left on a level change, with the parms the map was entered with on a restart.
//
// THE CHANGES (console lines, the program's `changelevel` builtin, or the host's calls):
// `map <name>` a new game (`serverflags` 0, every player's parms new); `changelevel <name>`
// SetChangeParms for every player, their parms and the program's `serverflags` kept, the next map
// started; `restart` the same map, the parms it was entered with, `serverflags` as it was then.
// `campaign_frame` acts on a change at the end of the frame that asked for it.
//
// THE STATISTICS (`campaign_stats`): the four the program counts in its globals (secrets and
// monsters, totals and found), what a joining client is sent as statistics 11..14.
//
// ge:summary The campaign host: a single-player program's maps in a chain, parms and runes kept
// ge:keywords campaign single-player host changelevel restart new-game spawn-parms serverflags
// ge:keywords runes skill coop deathmatch registered episodes settle single-player-clock
// ge:keywords statistics secrets monsters map-loader campaign_set_coop companion-coop
// ge:skill quakec shooter
// ge:test tests/shooters_edge_campaign_test.cpp
#pragma once

#include <memory>
#include <string>
#include <vector>

#include "shooters_edge/games/q1/server/campaign_episodes.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"

namespace shooters_edge::server {

constexpr int kSettleFrames = 2;            // physics frames before anyone joins
constexpr double kSettleSeconds = 0.1;      // each one's length, s
constexpr double kCampaignStep = 1.0 / 72;  // the single-player host's frame, s

struct CampaignOptions {
  QcServerOptions server;  // the loop's settings (the clock and the step are the campaign's)
  MapLoader load = nullptr;
  void* load_ctx = nullptr;
  // Reads a map asked for while a level plays, kept for `load` to hand over (`load_ctx` too).
  // False with `error` refuses it: the level goes on. Null: a map that does not load ends the game.
  bool (*read_ahead)(void* ctx, const std::string& name, std::string& error) = nullptr;
  // Called as a level is left for the next, its server still there (`load_ctx` too), or null.
  void (*leaving)(void* ctx) = nullptr;
  bool registered = false;            // the content is the full game (the packs carry gfx/pop.lmp)
  std::vector<std::string> settings;  // console lines run before the first map (skill 2, coop 1)
  // Console lines run on every map's server after the settings it carried: the window's own that
  // may change during a game (the weapon and armour rows classic remix's `cr_items` wears), so a
  // change reaches the next map rather than the carried value standing.
  std::vector<std::string> every_map;
  EpisodeOrder episodes;  // the episodes in order (campaign_episodes.hpp); empty: none kept
  // Every brush model's bounds a unit wider on each side, as a pack's program sizes its movers by
  // (a door's travel, a plat's drop, a train's place, a trigger's reach). The window sets it for
  // a game's own content; the fixture campaigns keep the bounds as built.
  bool wide_models = false;
};

// A player the campaign carries across maps (slot k is entity k + 1).
struct CampaignPlayer {
  bool active = false;
  std::string name;
  bool carried = false;    // `parms` came from SetChangeParms (or a restart): no SetNewParms
  float parms[16] = {};    // what the next map's ClientConnect reads
  float entered[16] = {};  // what this map was entered with (a restart's)
};

struct CampaignStats {
  float total_secrets = 0, total_monsters = 0, found_secrets = 0, killed_monsters = 0;
};

struct Campaign {
  CampaignOptions opt;
  const pg::Progs* progs = nullptr;
  RulesRunner server;  // this map's rules (rules_runner.hpp)
  MapSpec map;
  float serverflags = 0;          // carried into the next map
  float entered_serverflags = 0;  // what this map started with (a restart's)
  CampaignPlayer players[sh::kMaxClients];
  std::vector<std::pair<std::string, std::string>> settings;  // carried: every changed cvar
  std::vector<std::string> history;  // every map started, in order: "new e1m1", "change e1m2"
  EpisodeBars bars;                  // what this map's start did to the start map's bars
};

// A new game on `map` for the program (which must outlive the campaign): every player slot empty.
// False with `error` when the map does not load.
bool campaign_new_game(Campaign& c, const pg::Progs& progs, const CampaignOptions& opt,
                       const std::string& map, std::string& error);
// The game made cooperative (or single player again) now, mid-map: `coop` set (on forces
// `deathmatch` 0), the program's globals written; the
// setting is carried to the next maps like any other. What seating a companion in a single-player
// game does. No-op without a map's server or with a program that keeps no globals of its own.
void campaign_set_coop(Campaign& c, bool on);
// A player joins this map now (SetNewParms, ClientConnect, PutClientInServer) and is carried on.
void campaign_join(Campaign& c, int slot, const std::string& name);
// The map `map` started for a saved game (campaign_save.hpp): the program and options taken, the
// campaign's carried state (`settings`, `serverflags`, the players) as the caller set it, the
// spawn functions run and the map settled, and nobody entered: the save's state is read over it.
// The history gains "load <map>". False with `error` when the map does not load.
bool campaign_reopen(Campaign& c, const pg::Progs& progs, const CampaignOptions& opt,
                     const std::string& map, std::string& error);
// Whether the map the running level asked for (`pending_map`) can be played: read ahead, or refused
// to everyone with the level going on.
bool campaign_next_read(Campaign& c);
// One frame of the single-player host; then the change a console line or the program asked for.
// False with `error` when the next map does not load (the campaign has no server then).
bool campaign_frame(Campaign& c, const sh::Packet* packets, int count, std::string& error);
// A change by hand: what `map`, `changelevel` and `restart` do.
bool campaign_change(Campaign& c, MapChange change, const std::string& map, std::string& error);
// The four statistics the program keeps (zeros when its form has none).
CampaignStats campaign_stats(const QcServer& s);

}  // namespace shooters_edge::server
