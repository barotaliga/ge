// ASKING FOR A GAME'S INSTALL: when `fs_basegame` names a game whose `fs_basedir_<id>` is empty
// or no longer opens (client/content/game_folder.hpp's `choose_folder` sets `Args::ask_install`).
// The desktop's folder chooser opens at the start, titled with the game's name; the folder picked
// is checked to be that game's install (`check_game_folder` against its content profile, so a
// folder of the other game is refused too), refused with the reason and asked again until it is or
// the player cancels. The folder that checks opens as SELECT GAME's would, which sets its
// `fs_basedir_<id>`. Built into the `se` window alone: it asks the platform for the chooser.
//
// A PICKED FOLDER STAYS READABLE. In a sandboxed store build (the Mac App Store, iOS and iPadOS,
// Android) a folder picked in the chooser may be read only in that run, yet the next launch reads
// it again (`fs_basedir_<id>` is checked against its copy in the data folder). So each folder the
// player picks keeps its right in `folders.access` in the player's settings folder
// (`keep_picked_folder`), and every launch opens those again before it looks for its games
// (`restore_picked_folders`); outside a sandbox both write and read nothing.
//
// ge:summary The window asking for the played game's install folder and checking it is that game's
// ge:keywords fs_basegame install-ask folder-chooser pick_folder check_game_folder ask_install
// ge:keywords answer_install select-game kept-install keep_picked_folder restore_picked_folders
// ge:keywords folders-access sandbox bookmark
// ge:skill platform shooter
#pragma once

#include <string>

#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/window/args.hpp"

namespace ge::platform {
class Window;
}

namespace shooters_edge::client {

struct InstallAsk {
  const ge::classic::content::Profile* game =
      nullptr;  // asked for; null once answered or not asked
};

// The chooser opened for `args.profile`'s install when `args.ask_install` (and not `measured`,
// a timed or recorded run, which asks nothing); what is asked, or nothing.
InstallAsk ask_install(ge::platform::Window& window, const Args& args, bool measured);

// The folder chooser answered `*folder` ("" when cancelled; `*why` the chooser's own failure)
// while `ask` waits: true with `*folder` to open, the install's own folder when it checks (or left
// as it is when nothing was asked, or cancelled); false when it is not that game's install, with
// `*why` the reason in the game's words, `*folder` cleared and the chooser opened again.
bool answer_install(ge::platform::Window& window, InstallAsk& ask, std::string* folder,
                    std::string* why);

// The file a picked folder's right is kept in: `folders.access` in `prefs` (the player's settings
// folder); "" when there is none.
std::string picked_folders_store(const std::string& prefs);

// Every folder kept in `store` opened again for this run, at launch before the game looks for its
// install; a line for the console naming any that could not be (gone, or the right withdrawn),
// else "".
std::string restore_picked_folders(const std::string& store);

// `folder`, just picked in the chooser, kept readable in later runs; a line for the console when
// the platform refused, else "".
std::string keep_picked_folder(const std::string& folder, const std::string& store);

}  // namespace shooters_edge::client
