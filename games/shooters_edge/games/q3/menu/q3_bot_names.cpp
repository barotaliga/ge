// Quake III Arena's bot names for the menus (q3_bot_names.hpp).
//
// ge:summary Reads Quake III Arena's bot names from the packs' bot lists, sorted for ADD BOTS
// ge:keywords q3-menu add-bots bots-txt bot-files bot-names sorted
// ge:skill ui classic
// ge:test tests/shooters_edge_q3_menu_test.cpp
#include "shooters_edge/games/q3/menu/q3_bot_names.hpp"

#include <algorithm>
#include <cstdint>

#include "gen3/info_lists.hpp"

namespace shooters_edge::menu {

namespace {

// Each block's `name` of one list's text, added to `names` unless met already.
void take_names(std::string_view text, std::vector<std::string>& names) {
  for (const ge::gen3::InfoBlock& block : ge::gen3::read_info_lists(text)) {
    const std::string_view name = ge::gen3::info_value(block, "name");
    if (name.empty()) continue;
    const std::string key = ge::gen3::small_text(name);
    const bool met = std::ranges::any_of(
        names, [&](const std::string& n) { return ge::gen3::small_text(n) == key; });
    if (!met) names.emplace_back(name);
  }
}

// Each list `q3_bot_names` reads, in its order: `bots_file`'s (or `scripts/bots.txt`), then each
// `scripts/*.bot`, its text handed to `take`.
template <class Take>
void each_list(const ge::vfs::SearchPath& files, std::string_view bots_file, Take&& take) {
  const auto read = [&](const ge::vfs::FileRef& file) {
    std::vector<uint8_t> bytes;
    std::string why;
    if (ge::vfs::read(files, file, &bytes, &why))
      take(std::string_view{reinterpret_cast<const char*>(bytes.data()), bytes.size()});
  };
  const std::string list =
      bots_file.empty() ? std::string("scripts/bots.txt") : std::string(bots_file);
  if (const ge::vfs::FileRef* main = ge::vfs::find(files, list)) read(*main);
  for (const ge::vfs::Listed& file : ge::vfs::list(files))
    if (file.name.starts_with("scripts/") && file.name.ends_with(".bot")) read(file.ref);
}

}  // namespace

std::vector<std::string> q3_bot_names(const ge::vfs::SearchPath& files,
                                      std::string_view bots_file) {
  std::vector<std::string> names;
  each_list(files, bots_file, [&names](std::string_view text) { take_names(text, names); });
  std::ranges::sort(names, [](const std::string& a, const std::string& b) {
    return ge::gen3::small_text(a) < ge::gen3::small_text(b);
  });
  return names;
}

std::string q3_bot_model(const ge::vfs::SearchPath& files, std::string_view name,
                         std::string_view bots_file) {
  const std::string key = ge::gen3::small_text(name);
  std::string model;
  bool found = false;
  each_list(files, bots_file, [&](std::string_view text) {
    if (found) return;
    for (const ge::gen3::InfoBlock& block : ge::gen3::read_info_lists(text))
      if (ge::gen3::small_text(ge::gen3::info_value(block, "name")) == key) {
        model = std::string(ge::gen3::info_value(block, "model"));
        found = true;
        return;
      }
  });
  return model;
}

}  // namespace shooters_edge::menu
