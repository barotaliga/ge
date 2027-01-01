// A TEAM OF BOTS ON ANY SERVER: N fighters (shooterbots/fighter.hpp), each at the controls of its
// own network client on its own UDP socket, joining one team on a server this process cannot read
// (an existing server running a match mod, or ours) and playing it. The game is the team's
// `SquadGame` (bot/squad/squad_client.hpp: QuakeWorld's, bot/q1/squad_q1.hpp; Quake II's,
// bot/q2/squad_q2.hpp), so nothing here names one. One process is one team; two processes can
// play the two teams of a bots-only match, neither knowing the other.
//
// WHAT A BOT KNOWS: what its own client is sent (its game's mirror) and what it hears. Teamsays
// are the bound keys a player presses, sent with no gap between them (`say_gap_s`, 0 here), and
// read by every bot's mind, a person's too. With `voice` on, the bots of this process also talk
// over their own channel (bot/brain/voice.hpp), held to the pace of speech, one speaker at a
// time, and brings a teamsay's news again with the exact point meant. With `shared_brain`, what any
// bot sees, all of them know (a sighting goes into every mind's ears). Bots of different processes
// share nothing but teamsays. Only the team's report (`bot_team_report`) and the picture of the
// team (bots/team_view.hpp) read every bot, never writing back.
//
// THE MAP: loaded from the player's own packs (`basedir`, the game folder the server names over
// the base game's) by the name the server sent (bot/squad/squad_map.hpp), its nav built off
// the map file and the baselines the server sent at signon, with no rules run
// (`SquadMirror::at_rest`, `NavSettings::client_view`), so it is the map's own shape whatever mod
// the server runs and its movers carry the server's entity numbers. A map change (the server's
// reconnect) loads the new map and sets every bot up again.
//
// THE MATCH MOD'S WAYS: the team and colours are the user info's from the start; what a mod
// stuffs is obeyed as the game's client obeys it. With `ready` set, each bot says
// `ready` once it is set up on the map and again after every map change or match end
// (a `break` from the console takes it back).
//
// THE CONSOLE (`bot_team_command`): a line goes to every bot; `bot<N> <line>` (`bot1 skill
// expert`) to one. A bot takes its own settings (`skill <name>`, `temper <name>`, `traits
// <name=v/...>`, `<trait> <1..10>`, `features <-name,+name,...>` (shooterbots/features.hpp); a
// setting sets the bot up again on its next tick, its map knowledge started over), `status`, and
// sends anything else to the server as a console line
// (`ready`, `break`, `say hi`, `team red`). The team's STRATEGY (bots/talk.hpp `Plan`):
// `plan <words>` (`plan lets take quad`, `plan camp ra and rl`, `plan free play`) is said by the
// team's leader as typed and taken up by every bot that reads it (a person's plan line too);
// `leader <N>` makes bot N the one who says it.
//
// THE RECORDING: with `out` set, each bot's client recording (its game's) is written to
// `<out>/<name>.demo` at the end, and the team's lines to
// `<out>/team.txt`.
//
// THE DEATHS: each bot's death is a line in the log: where (the place name), its mode and role,
// its goal, how deep it stood in water and how long its head had been under, whether it was on a
// dive or swimming out, so a match's deaths can be read back by cause.
//
// THE CLOCK: the caller's (`bot_team_tick` with microseconds since start; the bots' moves are 13
// ms each, the server's frame), so a window or a headless loop drives it alike.
//
// ge:summary A team of bots on any server: N fighters on N UDP clients of its game, a console
// ge:keywords bot-team live-server existing-server mvdsv ktx 4on4 ready udp bots-join
// ge:keywords bot_team_start bot_team_tick bot_team_command bot_team_report per-bot-settings
// ge:keywords match-folder recording reconnect map-change mover-remap
// ge:skill bots net shooter
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "bot/brain/arena.hpp"
#include "bot/brain/features.hpp"
#include "bot/brain/fighter.hpp"
#include "bot/brain/party.hpp"
#include "bot/brain/team.hpp"
#include "bot/brain/voice.hpp"
#include "bot/brain/warmup.hpp"
#include "bot/squad/squad_client.hpp"
#include "bot/squad/squad_map.hpp"
#include "bot/squad/team_nav.hpp"
#include "net/transport.hpp"
#include "shooterbots/aim.hpp"
#include "shooterbots/net.hpp"
#include "shooterbots/traits.hpp"
#include "shooters_edge/bots/bot_table.hpp"

namespace shooters_edge::net {

namespace sb = ge::shooterbots;

struct NavJob;

struct BotTeamConfig {
  const SquadGame* game = nullptr;  // the game played (bot/<id>/squad_<id>.hpp); must be set
  std::string server = "127.0.0.1:27500";
  int bots = 4;
  std::string team = "bots";
  std::string password;  // the one a locked server asks of its players ("": none)
  int colour = 4;        // top and bottom
  // A free for all's bots in one process: each on a team of its own name in a colour of its own,
  // so none takes another for a mate, and the map is learnt once for them all.
  bool strangers = false;
  std::string name_prefix = "gebot";  // the bots' names: the prefix and a number (1..)
  std::vector<std::string>
      names;  // or each bot's own name (bot k's the k-th; past them, the prefix's)
  // Each bot's skill and traits (cycled when fewer than `bots`): "expert", "average", "novice",
  // "perfect"; traits over the skill's preset as shooterbots/traits.hpp reads them ("aim_rl=9").
  std::vector<std::string> skills = {"expert", "expert", "average", "average"};
  std::vector<std::string> traits;
  // Each bot's features over its skill's preset (cycled; shooterbots/features.hpp: "-dodge,+rj",
  // "plain"; empty: the preset).
  std::vector<std::string> features;
  std::string basedir;  // the folder holding the game folders (the player's own packs)
  bool ready = true;    // say `ready` once set up on the map
  // CO-OP (docs/sebot.md § Co-op): "" plays the match; "escort" makes each bot a companion of the
  // first player who is not one of its squad (shooterbots/companion.hpp): at his shoulder, the
  // monsters that come for him its foes, every player a friend, the exit left to him. "helper"
  // makes each one of a party that works the level's way through near the people
  // (shooterbots/party.hpp): ahead of them, the heals left to them, out of their way, never into
  // an exit.
  std::string coop;
  // THE BRAIN (docs/sebot.md § Brains and talk): `own` (each bot knows what its client sees and
  // what it hears) or `shared` (what any bot sees, every bot knows, as heard of it).
  bool shared_brain = false;
  // The squad's voice between its bots (bot/brain/voice.hpp): their news carried at the pace of
  // speech with the point it is about; a mate's teamsay is then taken by voice, not read.
  bool voice = true;
  // A bot's least gap between two teamsays, s: 0, since they are bound keys pressed, not typed.
  double say_gap_s = 0;
  // THE TRAINED NETS (bot/brain/nets.hpp; null: none): every bot moves with `net`'s hands and
  // claims its key area with the `where` head.
  std::shared_ptr<const sb::Net> net;
  std::shared_ptr<const sb::Net> where;
  // A map's nav built on a thread of its own, the clients answering the server meanwhile
  // (squad/nav_job.hpp): for a live server. Off, a tick waits for it, so a run repeats.
  bool nav_beside = false;
  bool paths = true;  // the team's pictures draw each bot's path (the console's `paths 0|1`)
  std::string out;    // the match folder ("": nothing written)
  uint32_t seed = 1;  // bot k's hands seed + 31 k
  uint16_t first_qport = 2100;
  // When set, gives a place name file's text for a map ("" none): `locs/<map>.loc` in the packs is
  // read when this is unset.
  std::function<std::string(const std::string& map)> locs;
  // The folder of the server's hot files, `<map>.hot` (shooterbots/hotspots.hpp: the fights of
  // the games it recorded, where the `hotspam` feature's blind rockets go); "" or no file: none.
  std::string hotspots;
  // A test's or a lab's hooks: how bot k's transport opens (unset: a UDP socket on any port), and
  // how a game file is read (unset: from `basedir`'s game folders).
  std::function<bool(gn::Transport& t, int k, std::string& error)> open;
  std::optional<gn::Address> address;  // the server's, in place of `server` (a simulated one)
  std::function<std::vector<uint8_t>(const std::string& gamedir, const std::string& path)>
      read_file;
};

struct BotSeat {
  int index = 0;  // 0..bots-1; its console name is bot<index+1>
  std::string name;
  sb::AimSkill skill = sb::AimSkill::average;
  sb::Traits traits;
  sb::Features features;  // its behaviours (shooterbots/features.hpp)
  gn::Transport transport;
  std::unique_ptr<SquadClient> c;  // its game's client
  std::unique_ptr<SquadMirror> mirror;
  std::unique_ptr<bt::Fighter> fighter;  // made anew each time it is set up
  std::unique_ptr<sb::PartyWork> work;   // a helper's way through (cfg.coop "helper"), with it
  bool set_up = false;                   // the fighter is on the map
  bool reset = false;                    // set up again on the next tick (a setting changed)
  bool said_ready = false;
  int level = -1;                              // the map the fighter was set up on
  size_t heard = 0;                            // its client's prints read so far
  double answered_at[3] = {-1e9, -1e9, -1e9};  // each chat query last answered (chat_queries.hpp)
  size_t printed = 0;                          // its client's prints already in the team's log
  size_t arena_centred = 0;                    // its client's centre lines read for the arena
  sebot::brain::ArenaWatch arena;              // a rocket arena's rounds (brain/arena.hpp)
  sebot::brain::WarmupShow warmup;             // before a lobby's match (brain/warmup.hpp)
  sebot::brain::ArenaPhase arena_said = sebot::brain::ArenaPhase::none;  // the phase last logged
  int64_t commands = 0;
  int last_health = 0;  // its health at the last tick (a fall to 0 is a death, logged)
  int64_t deaths = 0;
  sh::Vec3f pinned_at{};     // (`pinned`) where it stood when its keys last moved it
  double pinned_since = -1;  // since when, s on the server's clock
  int impulse = 0;   // `impulse N` from the console: sent on its next command (a mod's own menu)
  std::string side;  // the side its roster was made for (the server's seat, read live)
};

struct BotTeam {
  BotTeamConfig cfg;
  const SquadGame* game = nullptr;
  gn::Address server;
  std::vector<std::unique_ptr<BotSeat>> seats;
  // The bots' roster on the side they asked for. A server that seats players on sides itself (a
  // capture the flag mod balancing the teams) may split one squad: the bots it puts on another
  // side get a roster of their own there (`sides`), and nothing is shared across.
  bt::Team team;
  std::vector<std::unique_ptr<bt::Team>> sides;

  // The map the team is on.
  std::string map;  // its file ("maps/e1m2.bsp"); "" before the first is loaded
  std::string map_error;
  std::unique_ptr<SquadMap> loaded;  // its map file, read (in place: the spec points into it)
  std::unique_ptr<TeamNav> nav;
  std::shared_ptr<NavJob> learning;  // the map's nav while it is built (squad/nav_job.hpp)
  bool plan_said = false;            // the map plan's lines in the log
  int maps = 0;                      // maps loaded

  sebot::brain::Voice voice;  // the squad's voice (cfg.voice)
  sb::PartyRound round;       // the helpers' split of the map round the people, this tick's
  int64_t round_at = -1;      // the tick (now_us) `round` was worked out on
  int leader = 0;  // the seat whose words set the team's plan: its most experienced at the start
  int64_t now_us = 0, ticks = 0;
  std::vector<std::string> log;  // what the process prints: the server's lines once, the console's
  size_t log_read = 0;           // the caller's place in `log`
};

// Opens a socket a bot and starts every client toward `cfg.server`. False (and `error`, with the
// next step) when the address does not read or a socket does not open.
bool bot_team_start(BotTeam& t, const BotTeamConfig& cfg, std::string& error);
// One more bot, cycled through the config as those before it, joining the server now. False (and
// `error`) past `kMostSeats` or when its socket does not open.
inline constexpr int kMostSeats = 16;
bool bot_team_add(BotTeam& t, std::string& error);
// The seat of the team's most experienced bot (the best skill, then the most in its traits): the
// team's leader from the start (`leader <N>` names another).
int bot_team_most_experienced(const BotTeam& t);
// One tick of every bot at the caller's clock (microseconds since the start).
void bot_team_tick(BotTeam& t, int64_t now_us);
// A console line (see the header). Answers go into `log`.
void bot_team_command(BotTeam& t, const std::string& line);
// Every bot disconnected and, with `out`, its recording written. False (and `error`) when a file
// does not write.
bool bot_team_stop(BotTeam& t, std::string& error);
// The team as the bots believe it, a few lines: the score, each bot's place, health, armour,
// weapon, mode, role, goal and last words.
std::string bot_team_report(const BotTeam& t);

// The frags of the team `c` joined and of everyone else, off what its client was sent.
void team_score(const SquadClient& c, int& ours, int& theirs);

// The maps' place names read from `locs/<map>.loc` in the player's game folder `folder` under
// `cfg.basedir` (a client's own, its packs or loose: `ezquake`), into `cfg.locs`. False (nothing
// set) when the folder does not open.
bool bot_team_locs_from(BotTeamConfig& cfg, const std::string& folder);

// "expert", "average", "novice", "perfect" (or e, a, n, p) as a skill; false for anything else.
bool aim_skill_named(std::string_view name, sb::AimSkill& out);

}  // namespace shooters_edge::net
