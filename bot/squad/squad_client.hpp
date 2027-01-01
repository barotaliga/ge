// THE SQUAD'S SEAM TO A GAME: what a team of bots (bot/squad/team.hpp) asks of the game it plays,
// so the squad names no game. A game's bot module (`bot/<id>/`) fills one `SquadGame` row and a
// `SquadClient` a bot: its network client, driven by the squad, and its `SquadMirror`, the bot's
// world rebuilt from what that client was sent (a `ClientWorld`: the shooter kit's state a
// fighter reads, shooterbots/bot_view.hpp).
//
// - `SquadGame`: the game's id and port, the arsenal and the map book its bots read, the start
//   spots its nav is built from, the move its nav is walked with (`nav_move`, off what the server
//   sent), the content row the player's packs are opened by, and the call that joins a bot.
// - `SquadClient`: one bot's client: ticked, sent console lines, read for its stage, its slot, the
//   map and the level it is on, the server's prints, the players' names, teams and frags, its own
//   numbers, its latency; it makes its mirror; it keeps its recording when asked.
// - `SquadMirror`: the world as the client holds it: started on the map file (`start`), brought up
//   to now each tick (`update`); with `baselines` the entities the frame left out stand where the
//   signon put them, with `at_rest` the frame is not read at all (the nav's world).
//
// ge:summary The squad's seam to a game: its row, a bot's client and the world it rebuilds
// ge:keywords squad-client squad-game squad-mirror client-world seam per-game bot-module
// ge:keywords join nav_move arsenal map-book start-class sebot-game
// ge:skill bots net shooter
// ge:test tests/shooters_edge_bot_team_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "bot/brain/ctf.hpp"
#include "bot/squad/squad_map.hpp"
#include "net/transport.hpp"
#include "shooter/pmove.hpp"
#include "shooter/rules_world.hpp"
#include "shooter/server.hpp"

namespace ge::shooterbots {
struct Fighter;
struct NavSettings;
}  // namespace ge::shooterbots
#include "shooterbots/bot_arsenal.hpp"
#include "shooterbots/map_book.hpp"
#include "shooters_edge/net/client_stage.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::net {

namespace sh = ge::shooter;
namespace gn = ge::net;

// What a fighter reads of a match (shooterbots/bot_view.hpp makes its view of these five), held by
// the bot itself rather than by a server: the entities and the clock, the rules' world, the lists.
struct ClientWorld {
  sh::Server sv;
  sh::RulesWorld world;
  std::vector<std::string> models;  // the model list; [0] ""
  std::vector<std::string> sounds;  // the sound list; [0] ""
  std::string map_name;
};

struct SquadMirror {
  ClientWorld s;           // the fighter's world: only what the client was sent
  bool baselines = false;  // entities the frame left out stand at their baselines
  bool at_rest = false;    // the frame read not at all: every entity at its baseline (the nav's)
  std::vector<sh::Vec3f> hurt_from;  // where this tick's hits on the player came from
  ge::shooterbots::CtfView ctf;      // the flags, in a capture-the-flag match the game reads
  virtual ~SquadMirror() = default;
  // Ready on `map` (the file the server named, read from the player's packs). False (and `error`,
  // with the next step) when the client's lists do not fit the map: the file is not the server's.
  virtual bool start(const SquadMap& map, std::string& error) = 0;
  // The world as the client holds it now.
  virtual void update() = 0;
};

class SquadClient {
 public:
  virtual ~SquadClient() = default;
  // Every datagram read, then a packet sent (the move the squad's brain call answers).
  virtual void tick(int64_t now_us) = 0;
  // A console line to the server (`say_team "..."`, `ready`, `drop`).
  virtual void command(const std::string& line) = 0;
  virtual ClientStage stage() const = 0;
  virtual const std::string& refused() const = 0;  // the server's reason when dropped
  // In the game: active, its own player sent, the map named.
  virtual bool in_game() const = 0;
  virtual std::string map_file() const = 0;  // "maps/dm2.bsp"
  virtual std::string gamedir() const = 0;   // the server's game folder ("" the base game's)
  virtual int level() const = 0;             // changes with every map (and its restart)
  virtual int slot() const = 0;              // its player slot, -1 before the server says
  virtual double now() const = 0;            // the network's clock, s
  // The server's prints, every line in order.
  virtual const std::vector<std::string>& prints() const = 0;
  // The lines the server put in the middle of its screen, in order (none where a game's client
  // keeps none).
  virtual const std::vector<std::string>& centres() const {
    static const std::vector<std::string> none;
    return none;
  }
  // A slot's player: whether one is there, his name and team, whether he watches; his frags.
  virtual bool present(int slot) const = 0;
  virtual std::string name_of(int slot) const = 0;
  virtual std::string team_of(int slot) const = 0;
  virtual bool spectator(int slot) const = 0;
  virtual int frags(int slot) const = 0;
  virtual std::string team() const = 0;  // its own, as it joined
  // Its own numbers as the server sent them, and its weapon's name ("-" none).
  virtual int health() const = 0;
  virtual int armour() const = 0;
  virtual std::string weapon() const = 0;
  virtual double latency() const = 0;  // the round trip, s, smoothed
  // Whether the server rewinds hitscan shots to what the shooter saw (no lead needed for them).
  virtual bool rewound() const = 0;
  // Whether the server's rules leave a taken weapon lying for the next player.
  virtual bool weapons_stay() const { return false; }
  // Whether the server's lobby waits for `ready` (its warmup).
  virtual bool lobby_waits() const = 0;
  virtual float yaw() const = 0;  // the view the server last set, degrees
  virtual std::unique_ptr<SquadMirror> mirror() const = 0;
  // The recording kept since the start (when `SeatJoin::record`), ended.
  virtual std::vector<uint8_t> recording() = 0;
};

// How a bot joins: its socket, the server, its player info and its brain.
struct SeatJoin {
  gn::Transport* transport = nullptr;
  gn::Address server;
  std::string name, team;
  std::string password;  // the one a locked server asks of its players ("": none)
  int colour = 4;
  uint16_t qport = 1;
  int seed = 1;
  bool record = false;
  // A game file by the server's game folder and its path ("" folder: the base game's).
  std::function<std::vector<uint8_t>(const std::string& gamedir, const std::string& path)>
      read_file;
  // The player's packs mounted for a server's game folder, for a server that asks a client to
  // prove it plays out of the same packs (null, or a null answer: none to show).
  std::function<const ge::vfs::SearchPath*(const std::string& gamedir)> packs;
  std::function<sh::MoveCmd()> brain;  // the move a tick
};

struct SquadGame {
  const char* id = "";    // the game module's id ("q1")
  const char* name = "";  // its name for people ("QuakeWorld")
  uint16_t port = 0;      // a server's port when the address names none
  const ge::shooterbots::BotArsenal& (*arsenal)() = nullptr;
  const ge::shooterbots::MapBook& (*book)() = nullptr;
  const char* start_class = "info_player_deathmatch";
  // A companion's game (`BotTeamConfig::coop`): the class its people start at, and the grid its
  // levels' nav is built on (null: the deathmatch one).
  const char* coop_start_class = "info_player_start";
  void (*coop_nav)(ge::shooterbots::NavSettings& set) = nullptr;
  const char* leave = "disconnect";  // the command a client leaves the server with
  // The move the map's nav is walked with on the server `c` joined (null: the kit's).
  bool (*nav_move)(const SquadClient& c, sh::MoveSettings& out) = nullptr;
  // The player's packs are opened by the game's content row (classic/content/profile.hpp: its base
  // folder, and its multiplayer folder where the player lacks the server's own game folder).
  const char* content = "";
  std::unique_ptr<SquadClient> (*join)(const SeatJoin& j) = nullptr;
  // The game's own settings of a bot's fighter, once it is set up for a level (null: the kit's).
  void (*fighter_setup)(ge::shooterbots::Fighter& f) = nullptr;
  // The game's own features over a skill's, under bot.cfg's ("+noroute"; "" none): a behaviour
  // judged in that game alone.
  const char* features = "";
};

}  // namespace shooters_edge::net
