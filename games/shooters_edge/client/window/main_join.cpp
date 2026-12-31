// JOINING A SERVER OPENS ITS GAME: the game a server plays becomes the window's game, whatever was
// loaded when it was joined. A join asks the server which game it plays (net/join_game.hpp); when
// that is another game, the window opens it as SELECT GAME would (so `fs_basegame` is set to it)
// and then says the join's own console line again. A game that is not added here is said so, and
// SELECT GAME opens to add it: once it is added, the join goes on. Discord's joins come in here
// too, their game known before the server is asked (client/window/main_discord.cpp).
//
// The join waits (`MainEarly::join_then`) only while its game is on the way: being copied in or
// opened, or SELECT GAME still up. Any other game loaded, the page left or a load that failed (said
// where it was) forgets it.
//
// ge:summary The window opening the game a joined server plays, then joining it
// ge:keywords join-game game-switch active-game connect observe join_frame join_then select-game
// ge:keywords add-game fs_basegame main-stages
// ge:skill net shooter
// ge:test tests/shooters_edge_join_game_test.cpp
#include <chrono>
#include <string>
#include <utility>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/window/main_internal.hpp"
#include "shooters_edge/net/join_game.hpp"

namespace shooters_edge::client::detail::main_window {
namespace {

namespace sn = shooters_edge::net;

bool game_coming(const MainRun& r) { return !r.folder_ask.empty() || r.copy_in.running(); }

// The game `game` opened, or SELECT GAME to add it; `line` is said once it is loaded.
void open_to_join(MainRun& r, const std::string& game, std::string line) {
  const ge::classic::content::Profile* profile = ge::classic::content::find_profile(game);
  if (profile == nullptr) return;
  const std::string what(profile->what);
  ge::console::Console& con = r.early.console;
  r.early.join_then = {.game = game, .line = std::move(line)};
  if (const std::string dir = r.base.dir(game); !dir.empty()) {
    con.print("That server plays " + what + ". Opening " + what + " to join it.");
    r.folder_ask = dir;
    r.pack_ask.clear();
    return;
  }
  con.print("That server plays " + what +
            ", which isn't added yet. Add it in SELECT GAME to join.");
  r.early.join_then.adding = true;
  r.early.game_menu.show_setup(r.menu_host, what + " isn't added yet. Add it here to join.");
}

// The join left waiting, said once its game is loaded.
void go_on(MainRun& r) {
  JoinThen& then = r.early.join_then;
  if (then.line.empty()) return;
  if (r.menu_host.game_open && r.args.profile == then.game) {
    r.early.game_menu.hide();
    r.early.console.execute(std::exchange(then, {}).line);
  } else if (!then.adding || !r.early.game_menu.open()) {
    then = {};
  }
}

}  // namespace

void join_in_game(MainRun& r, const std::string& game, std::string line) {
  if (r.menu_host.game_open && r.args.profile == game)
    r.early.console.execute(line);
  else
    open_to_join(r, game, std::move(line));
}

void join_frame(MainRun& r) {
  // A game on its way in (the one asked for at the start) is opened first: the join is said again
  // in it (`remote_leave_game`), and that server asked then.
  if (r.measured || game_coming(r)) return;
  sn::Remote& remote = r.early.remote;
  const double now_s = std::chrono::duration<double>(  // the clock `connect` started the ask on
                           std::chrono::steady_clock::now().time_since_epoch())
                           .count();
  const sn::NetModule* loaded = r.menu_host.game_open ? sn::window_module(remote) : nullptr;
  const sn::NetModule* plays = sn::join_game_step(remote.join_game, loaded, now_s);
  // With no game loaded the window speaks the home game's protocol: its server is joined as it is
  // when that game is not here to open.
  const bool as_it_is = plays != nullptr && loaded == nullptr &&
                        plays == sn::window_module(remote) && r.base.dir(plays->id).empty();
  if (plays != nullptr && !as_it_is && !remote.asked.empty()) {
    std::string line = std::exchange(remote.asked, {});
    sn::remote_disconnect(remote);
    remote.left = false;  // the next game opens, not the title of the one left
    open_to_join(r, plays->id, std::move(line));
    return;
  }
  go_on(r);
}

}  // namespace shooters_edge::client::detail::main_window
