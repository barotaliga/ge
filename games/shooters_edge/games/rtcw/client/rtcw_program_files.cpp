// The packs of the program a window does not play (rtcw_program_files.hpp).
//
// ge:summary Opens the match's or the campaign's packs beside those that are played
// ge:keywords rtcw program packs open_rtcw_program open_game_dir
// ge:skill classic vfs
// ge:test tests/rtcw_game_screen_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_program_files.hpp"

#include <filesystem>
#include <string>

#include "shooters_edge/classic/content/profile.hpp"

namespace shooters_edge::client {

bool open_rtcw_program(const ge::classic::content::SearchPath& played, bool match,
                       ge::classic::content::SearchPath& out) {
  namespace content = ge::classic::content;
  const content::Profile* row = content::find_profile("rtcw");
  if (row == nullptr || played.folder.empty()) return false;
  const std::filesystem::path folder(played.folder);
  const std::string name = folder.filename().string();
  std::string why;
  return content::open_game_dir(folder.parent_path().string(), name == row->base_dir ? "" : name,
                                out, why, *row, match);
}

}  // namespace shooters_edge::client
