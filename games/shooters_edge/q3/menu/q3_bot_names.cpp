// Quake III Arena's bot names for the menus (q3_bot_names.hpp).
//
// ge:summary Reads Quake III Arena's bot names from the packs' bot lists, sorted for ADD BOTS
// ge:keywords q3-menu add-bots bots-txt bot-files bot-names sorted
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/q3/menu/q3_bot_names.hpp"

#include <algorithm>
#include <cstdint>

#include "shooters_edge/q3/defs/q3_info_lists.hpp"

namespace shooters_edge::menu {

namespace {

// Each block's `name` of one list's text, added to `names` unless met already.
void take_names(std::string_view text, std::vector<std::string>& names) {
  for (const ge::classic::Q3InfoBlock& block : ge::classic::q3_info_lists(text)) {
    const std::string_view name = ge::classic::q3_info_value(block, "name");
    if (name.empty()) continue;
    const std::string key = ge::classic::q3_small(name);
    const bool met = std::ranges::any_of(
        names, [&](const std::string& n) { return ge::classic::q3_small(n) == key; });
    if (!met) names.emplace_back(name);
  }
}

}  // namespace

std::vector<std::string> q3_bot_names(const ge::vfs::SearchPath& files,
                                      std::string_view bots_file) {
  std::vector<std::string> names;
  const auto take = [&](const ge::vfs::FileRef& file) {
    std::vector<uint8_t> bytes;
    std::string why;
    if (ge::vfs::read(files, file, &bytes, &why))
      take_names({reinterpret_cast<const char*>(bytes.data()), bytes.size()}, names);
  };
  const std::string list =
      bots_file.empty() ? std::string("scripts/bots.txt") : std::string(bots_file);
  if (const ge::vfs::FileRef* main = ge::vfs::find(files, list)) take(*main);
  for (const ge::vfs::Listed& file : ge::vfs::list(files))
    if (file.name.starts_with("scripts/") && file.name.ends_with(".bot")) take(file.ref);
  std::ranges::sort(names, [](const std::string& a, const std::string& b) {
    return ge::classic::q3_small(a) < ge::classic::q3_small(b);
  });
  return names;
}

}  // namespace shooters_edge::menu
