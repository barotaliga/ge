// WHAT YOU PLAY, SHOWN ON DISCORD: the Discord app on the player's own computer is told which game
// he is in, the map, the kind of match, the score and for how long, and his friends see it on his
// profile. A friend may ask to join from there, and he may join a friend's game from Discord. The
// talking is the engine's (engine/services/discord.hpp); what is said of a game is here.
//
// - **The game's number.** Discord shows a line only for a program it knows, by the public number
//   its developer portal gives it: `cl_discord_app`, ours (`kDiscordApp`) by default. "" keeps all
//   of this off, and nothing is looked for on the computer.
// - **What is shown** (`activity_of`): the game and the map ("Quake III Arena: q3dm17"), then the
//   mode with the player's score and place, or the teams' ("Free for all, 12 frags, 2nd of 8"), how
//   many play of how many may, and the time since he came onto the map. In a campaign the level's
//   name; at a demo or a broadcast that he watches one.
// - **Asks to join** (`cl_discord 2`) only where a friend could get in: a server with an address
//   the internet reaches and no password. The window's own match has one while the home router
//   forwards its port (`sv_open_port`). An ask is told in the console and at the top of the screen
//   and waits a minute for `discord accept` or `discord refuse`; nobody is let in unasked.
// - **The join's words** (`join_words`, handed by Discord to a friend who was let in): the game and
//   the server's address, nothing else. What comes back is another program's text, so
//   `read_join_words` takes that one form alone: a game's id and a numeric public address. It is
//   never run as a console line.
//
// The class has no clock and no window: the frame's times come in and the lines to print and the
// game to join come out, so the tests drive it against the simulated Discord app.
//
// ge:summary Discord shows what you play: map, mode, score, party; asks to join; friends joined
// ge:keywords discord rich-presence presence activity ask-to-join join-secret cl_discord
// ge:keywords cl_discord_app discord-accept discord-refuse party playing_now friends status
// ge:skill services shooter
// ge:test tests/shooters_edge_discord_presence_test.cpp
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "net/address.hpp"
#include "net/status.hpp"
#include "services/discord.hpp"

namespace shooters_edge::client {

struct DemoState;

struct PlayingTeam {
  std::string name;
  int score = 0;
};

// What the player is doing, as the window sees it.
struct Playing {
  enum class Doing : uint8_t { menu, single, coop, match, demo, broadcast };
  Doing doing = Doing::menu;
  bool watching = false;   // a match he does not play in
  bool scored = false;     // `score`, `place` and `players` are known
  bool locked = false;     // its server asks a password
  std::string game = {};   // the game's name ("Quake III Arena"); "" none opened
  std::string id = {};     // and its id ("q3")
  std::string map = {};    // "q3dm17"
  std::string title = {};  // the level's own name ("" none)
  std::string mode = {};   // "1on1", "ffa", "ctf"... as the boards and servers name them
  int score = 0, place = 0;
  int players = 0;                      // playing now
  int most = 0;                         // who may (0: not told)
  std::vector<PlayingTeam> teams = {};  // the best first, in a match of teams
  ge::net::Address server = {};         // where others join it (none: nowhere, or not told)
};

// A match told by its server's own status (the window's own), `me` the player's name there.
void playing_told(Playing& p, const ge::net::Status& st, std::string_view me);
// A server joined, or a recording or a broadcast watched, as its stream tells it.
void playing_told(Playing& p, const DemoState& s);

// The mode in a player's words ("Duel"); one with no word of its own as it is named.
std::string mode_words(std::string_view mode);

// Shooter's Edge's own application number on Discord. Public, never a secret.
inline constexpr std::string_view kDiscordApp = "1586653265943199934";

struct GameJoin {
  std::string game = {};  // the game's id
  ge::net::Address server = {};
};
// "" when nobody could join there: no server, a private network's, or one behind a password.
std::string join_words(const Playing& p);
std::optional<GameJoin> read_join_words(std::string_view words);

// What Discord is told. `since_ms` when the player came to it, unix ms (0: not said); `party` names
// this match among others; `joinable`: friends may ask to join, where they can.
ge::services::Activity activity_of(const Playing& p, int64_t since_ms, std::string_view party,
                                   bool joinable);

class DiscordPresence {
 public:
  using MakeLink = std::function<std::unique_ptr<ge::services::DiscordLink>()>;
  // `make` the way to the Discord app (empty: this computer's).
  explicit DiscordPresence(MakeLink make = {});
  ~DiscordPresence();
  DiscordPresence(const DiscordPresence&) = delete;
  DiscordPresence& operator=(const DiscordPresence&) = delete;

  // `cl_discord`, `cl_discord_app` and the `discord` command. The console outlives this.
  void add_settings(ge::console::Console& con);
  // Whether the frame wants `Playing` told anew (once a second while on).
  bool due(int64_t now_us) const;
  void set_playing(const Playing& p, int64_t now_us, int64_t unix_ms);

  struct Told {
    std::vector<std::string> said;  // for the player
    std::optional<GameJoin> join;   // a friend's game he chose in Discord
  };
  Told frame(int64_t now_us);

  // `discord accept|refuse [name]`: the friend named, else the one who has waited longest; what to
  // say of it.
  std::string answer(bool let_in, std::string_view name);
  std::string status() const;  // `discord` alone

 private:
  struct Ask {
    ge::services::UserId user = 0;
    std::string name;
    int64_t until_us = 0;
  };
  void restart();
  void take(const ge::services::Event& e, int64_t now_us, Told& told);

  MakeLink make_;
  std::unique_ptr<ge::services::Discord> discord_;
  std::string running_app_;  // the id `discord_` was made with
  int show_ = 2;             // cl_discord
  std::string app_;          // cl_discord_app
  std::string complained_;   // the id already said to be none
  Playing playing_;
  std::string here_;  // what `since_ms_` is counted for
  int64_t since_ms_ = 0;
  int64_t told_us_ = -1;
  std::vector<Ask> asks_;
};

}  // namespace shooters_edge::client
