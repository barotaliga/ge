// The question asked before a data folder is moved (data_switch.hpp).
//
// ge:summary The question of fs_data and fs_data_game: whose data, from where to where, how much
// ge:keywords data-switch move_question
// ge:skill shooter
// ge:test tests/shooters_edge_data_folders_test.cpp
#include "shooters_edge/client/content/data_switch.hpp"

#include <string>

#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::client {

menu::Question move_question(const FolderChange& change, const FolderSize& size, size_t most) {
  const ge::classic::content::Profile* p = ge::classic::content::find_profile(change.game);
  const std::string whose = p != nullptr ? std::string(p->what) + "'s" : "Your";
  return {.title = "Move your data?",
          .lines = {whose + " data is in", short_path(change.from, most), size_words(size), "",
                    "Move it to", short_path(change.to, most)},
          .answers = {{"yes", "Yes, move it"}, {"no", "No, leave it there"}, {"cancel", "Cancel"}},
          .back = "cancel"};
}

}  // namespace shooters_edge::client
