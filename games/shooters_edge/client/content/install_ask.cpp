// The window asking for the install of the game fs_basegame names (install_ask.hpp).
//
// ge:summary The window asking for the played game's install folder and checking it is that game's
// ge:keywords fs_basegame install-ask folder-chooser check_game_folder folders-access
// ge:skill platform shooter
#include "shooters_edge/client/content/install_ask.hpp"

#include <filesystem>

#include "platform/folder_access.hpp"
#include "platform/window.hpp"
#include "shooters_edge/client/content/game_folder.hpp"

namespace shooters_edge::client {

namespace {

void open_chooser(ge::platform::Window& window, const InstallAsk& ask, bool again,
                  const std::string& start) {
  const std::string what(ask.game->what);
  ge::platform::pick_folder(window,
                            again ? "That folder is not " + what + ". Pick the folder it is in"
                                  : "The folder " + what + " is installed in",
                            start);
}

}  // namespace

InstallAsk ask_install(ge::platform::Window& window, const Args& args, bool measured) {
  InstallAsk ask;
  if (!args.ask_install || measured) return ask;
  ask.game = ge::classic::content::find_profile(args.profile);
  if (ask.game == nullptr) return ask;
  open_chooser(window, ask, false, args.basedir);
  return ask;
}

bool answer_install(ge::platform::Window& window, InstallAsk& ask, std::string* folder,
                    std::string* why) {
  if (ask.game == nullptr) return true;
  if (folder->empty() || !why->empty()) {  // cancelled, or the chooser could not open
    ask.game = nullptr;
    return true;
  }
  std::string basedir;
  if (!check_game_folder(*folder, &basedir, why, *ask.game)) {
    open_chooser(window, ask, true, *folder);
    folder->clear();
    return false;
  }
  *folder = basedir;
  ask.game = nullptr;
  return true;
}

std::string picked_folders_store(const std::string& prefs) {
  if (prefs.empty()) return {};
  return (std::filesystem::path(prefs) / "folders.access").string();
}

std::string restore_picked_folders(const std::string& store) {
  if (store.empty()) return {};
  std::string why;
  ge::platform::restore_folder_access(store, &why);
  return why.empty() ? std::string() : "Game folders no longer open: " + why;
}

std::string keep_picked_folder(const std::string& folder, const std::string& store) {
  if (folder.empty() || store.empty()) return {};
  std::string why;
  if (ge::platform::keep_folder_access(folder, store, &why)) return {};
  return "The folder " + folder + " will have to be picked again next time: " + why;
}

}  // namespace shooters_edge::client
