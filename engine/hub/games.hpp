// THE HUB'S GAMES (docs/hub.md § Several games on one hub): what a hub of `HubSpec::plays` keeps
// of each game while it runs, and the switch between them on its pages.
//
// THE FILES. Each game's own files are opened once (`HubGame::open`), on a thread of their own,
// since a pack's directory may take seconds to read; a page asked for meanwhile says that they are
// being opened (`FilesState::opening`). What the hub has fetched for a game since
// (`<viewer>/fetched-<id>`, map_backends.hpp) lies over them, laid again when a map comes in. A
// game with no files says why in `GameFiles::why`, which its Watch and Demo pages show.
//
// THE SWITCH. A row right under the pages' bar, "All games" and a tab a game, on Servers, Players,
// Demos, Results and Play whenever two games are offered: those whose files opened, and those a
// server of which is on. `?game=<id>` names the one picked; the bar's links carry it on, and its
// answer sets a cookie, so a page asked for with no `?game=` keeps it (`remembered_target`, since
// the pages have no script). `?game=` with nothing after it is "All games" and clears the cookie.
// The page of one match has the row too, its own game marked (`Answer::game`), its tabs leading to
// that game's list.
//
//   games.start(spec, shown, content, viewer_dir)   the opening begun
//   games.files(id)                                 a game's files as they are now
//   switch_on(page, games, p, spec, target, stills) a finished page given the row and its look
//
// ge:summary A hub's several games: each one's own files opened once, and the game switch on pages
// ge:keywords hub games several-games switch tabs cookie remembered_target switch_on game-files
// ge:keywords game-files-state fetched overlay offered
// ge:skill net
// ge:test tests/hub_games_test.cpp
#pragma once

#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "hub/api.hpp"
#include "hub/poller.hpp"
#include "hub/spec.hpp"
#include "vfs/search.hpp"

namespace ge::hub {

class Stills;  // stills.hpp

enum class FilesState : uint8_t { opening, open, none };

struct GameFiles {
  FilesState state = FilesState::none;
  std::string why;                               // none: the reason, in a visitor's words
  std::shared_ptr<const vfs::SearchPath> files;  // open: the game's own, what was fetched over it
  std::shared_ptr<const std::vector<std::string>> maps;  // open: the maps it shows, by name
};

class Games {
 public:
  Games() = default;
  Games(const Games&) = delete;
  Games& operator=(const Games&) = delete;
  ~Games();

  // Every game of `spec.plays` within `shown` (hub_games' list; empty: all) taken and its files
  // opened from the hub's `--content` word. `fetched_in`: the viewer's folder ("" none).
  // `free`: the hub sends only free content, so a game with none is open all the same, empty (a
  // visitor's own copy fills it, files_page.hpp).
  // `worker` false opens them before it returns (tests).
  void start(const HubSpec& spec, const std::vector<std::string>& shown, const std::string& content,
             const std::string& fetched_in, bool worker = true, bool free = false);

  // The games taken, in the spec's order; empty on a hub of one game.
  const std::vector<HubGame>& list() const { return games_; }
  const HubGame* find(std::string_view id) const;
  GameFiles files(std::string_view id) const;
  // The first game, in order, whose files hold `map` ("" none).
  std::string holding(std::string_view map) const;
  // The one game whose files hold `map`; "" when none does, or more than one.
  std::string only_holding(std::string_view map) const;
  // A line a game opened or refused since the last call, for the hub's log.
  std::vector<std::string> take_said();
  // The games a page offers a tab: files that opened, or a server of it heard from.
  std::vector<const HubGame*> offered(const Poller& p, const HubSpec& spec) const;

 private:
  struct Held {
    FilesState state = FilesState::opening;
    std::string why;
    std::shared_ptr<const vfs::SearchPath> own;  // as `open` mounted it
    std::string fetched;                         // the folder laid over it
    std::filesystem::file_time_type fetched_at{};
    GameFiles now;
  };
  void open_all(const std::string& content);

  std::vector<HubGame> games_;
  mutable std::mutex lock_;
  mutable std::vector<Held> held_;  // beside `games_`
  std::vector<std::string> said_;
  std::thread worker_;
  bool stop_ = false, free_ = false;
};

// A loose game folder mounted over `sp`, its maps' own packs (`maps/*.pak`, `*.pk3`) over it.
bool mount_game_folder(vfs::SearchPath& sp, const std::filesystem::path& dir, std::string& error);
// The maps (`maps/<name>.bsp`) `files` holds, by name.
std::vector<std::string> maps_in(const vfs::SearchPath& files);

// The game `?game=` names in `target`; "" none, or one this hub does not play.
std::string picked_game(const HubSpec& spec, std::string_view target);
// Whether `target` is one of the pages the switch stands on.
bool switched_page(std::string_view target);
// `target` with the game the reader's `Cookie` header remembers, when it is a switched page that
// names none itself.
std::string remembered_target(const Games& games, std::string_view target,
                              std::string_view cookies);
// A finished page of `target` given the switch, the bar's links that keep the game, the game's
// look and the cookie. Nothing for another path, or on a hub of one game.
void switch_on(Answer& page, const Games& games, const Poller& p, const HubSpec& spec,
               std::string_view target, const Stills* stills);

}  // namespace ge::hub
