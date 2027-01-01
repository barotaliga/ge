// What the demo commands share between their files: one game's recordings opened without a window,
// a recording picked, and the other views of its match.
//
// ge:summary what secli's demo commands share: a game's recordings open, one picked, its views
// ge:keywords game-demos kept picked match-views whole-match find_views secli demos-play
// ge:skill replay agent-interface
// ge:test tests/shooters_edge_cli_demos_find_test.cpp
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "cli/game/player_config.hpp"
#include "replay/library.hpp"
#include "replay/net_recordings.hpp"
#include "shooters_edge/cli/spec_internal.hpp"
#include "shooters_edge/client/demos/demo_library.hpp"

namespace shooters_edge::cli::demos {

namespace gr = ge::replay;
using namespace detail::spec;

// One game's recordings here and at its sites.
struct GameDemos {
  explicit GameDemos(const gc::Ctx& c) : ctx(c) {}
  gc::Ctx ctx;              // the caller's, with this game named
  std::string word, title;  // what `--game=` calls it; for people
  std::string unplayable;   // why nothing of it plays here ("": it does)
  const profiles::GameProfile* game = nullptr;
  cl::Args at;
  gc::Player player;
  ge::console::Cvars cvars;  // `demo_sources`, this run's
  gr::RecordingMarks marks;
  gr::MyMatches mine;
  gr::LibrarySettings settings;
  gr::RecordingLibrary library;
  gr::NetRecordings net;  // it tells the library: let go first

  std::string setting(std::string_view name) const {
    const ge::console::Cvar* v = player.console->cvars().find(name);
    return v == nullptr ? std::string() : v->value;
  }
};
// What `demos play 3` needs to find the third again.
struct Kept {
  std::string game, path, name, site, line;
  int how = 0;
  std::string from{};  // the site it was fetched from, `site` being "" since
};

// A recording to play: the game it is of and its file.
struct Picked {
  std::unique_ptr<GameDemos> in;
  std::string file;
  std::vector<std::string> others{};  // of the archive it came in
  bool fetched = false;
  int number = 0, how = 0;  // in the last search; 0 it was named otherwise
  std::string from{};       // the site it is from, when that is known
};

double now_s();
std::string plain(std::string_view text);  // a name without its colours
// `w` null: the game `--game` names, else the CLI's own.
std::unique_ptr<GameDemos> open_game(const gc::Ctx& from, const gc::GameWord* w);
// Its recordings and sites, `sites` in place of the player's.
void open_library(GameDemos& g, const std::optional<std::string>& sites);
// The player's sites and the public archives known of.
std::string with_known_sites(GameDemos& g);

// One player's eyes on a match.
struct MatchView {
  std::string player, file;
};
// A match by everybody who recorded it, the one picked first. That one alone: no other is known.
struct MatchViews {
  std::vector<MatchView> all;
  // Beside it at its source and not looked into: there may be more of them there.
  size_t left = 0;
  uint64_t left_bytes = 0;
  size_t brought = 0, failed = 0;  // now
  bool too_many = false;           // more lies there than is fetched unasked
};

enum class Beside : uint8_t { leave, bring, bring_all };  // all: however much it is

// The other views of `p`'s match; `f` says what it is. Those the player has, and with
// `Beside::bring` what lies beside it at its source fetched first, one at a time: an old archive
// says no more of a recording than its name, so each is read to tell which match it is. Says how
// far it is on stderr. What would not come is not asked for again for a week.
MatchViews find_views(gc::Ctx& ctx, const Picked& p, const gr::RecordingFacts& f, Beside beside,
                      double wait_s);

// What a command's one word names: the number of one found (fetched if need be), a recording's name
// or a file. False with the refusal's code in `exit`.
bool pick(gc::Ctx& ctx, const char* command, Picked& out, int& exit);
// Why the window could not show it; "" it can.
std::string missing_for(const GameDemos& g, const gr::RecordingFacts& f);

void add_demo_video(gc::Spec& s);  // demo_to_video.cpp

}  // namespace shooters_edge::cli::demos
