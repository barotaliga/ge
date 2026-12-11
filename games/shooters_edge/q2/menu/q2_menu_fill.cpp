// What Quake II's pages show beside their rows, read from the game's files and settings each time
// a page is filled (`MenuTable::fill`): START SERVER's map by its long name from the map list
// (`maps.lst`: a map's name and its title in quotes a line) and the host name whole (the game's
// box shows its last twelve letters); PLAYER SETUP's skin by its icon
// (`players/<model>/<skin>_i.pcx`, its last colour see-through), cached by path.
//
// ge:summary Quake II's start server map titles, host name and player setup skin icon, filled in
// ge:keywords q2-menu quake-ii maps-lst map-title skin-icon start-server player-setup fill
// ge:skill ui
// ge:test tests/shooters_edge_q2_menu_look_test.cpp
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "assets/pcx.hpp"
#include "console/console.hpp"
#include "shooters_edge/q2/menu/q2_menu_look.hpp"
#include "vfs/search.hpp"

namespace shooters_edge::menu {

namespace {

namespace ui = ge::ui;

constexpr uint8_t kSeeThrough = 255;  // the icon's colour drawn as nothing

bool read_file(const ge::vfs::SearchPath& files, std::string_view path, std::vector<uint8_t>* out) {
  const ge::vfs::FileRef* f = ge::vfs::find(files, path);
  std::string error;
  return f != nullptr && ge::vfs::read(files, *f, out, &error);
}

// The map list's titles by map name, lower case, read once for a search path.
const std::map<std::string, std::string>& map_titles(const ge::vfs::SearchPath& files) {
  static const ge::vfs::SearchPath* read_for = nullptr;
  static std::map<std::string, std::string> titles;
  if (read_for == &files) return titles;
  read_for = &files;
  titles.clear();
  std::vector<uint8_t> bytes;
  if (!read_file(files, "maps.lst", &bytes)) return titles;
  const std::string text(bytes.begin(), bytes.end());
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find('\n', at);
    if (end == std::string::npos) end = text.size();
    const std::string_view line = std::string_view(text).substr(at, end - at);
    at = end + 1;
    const size_t name_end = line.find_first_of(" \t\r");
    const size_t open = line.find('"'), shut = line.rfind('"');
    if (name_end == std::string_view::npos || open == std::string_view::npos || shut <= open)
      continue;
    std::string name(line.substr(0, name_end));
    for (char& c : name)
      if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    titles[name] = std::string(line.substr(open + 1, shut - open - 1));
  }
  return titles;
}

// The icon at `path` as a picture, kept for the menu's life; null when the files have none.
const ui::Image* icon(const ge::vfs::SearchPath& files, const std::string& path) {
  static std::map<std::string, ui::Image> kept;
  if (const auto it = kept.find(path); it != kept.end())
    return it->second.width > 0 ? &it->second : nullptr;
  ui::Image& img = kept[path];
  std::vector<uint8_t> bytes;
  ge::assets::IndexedImage pcx;
  std::string error;
  if (!read_file(files, path, &bytes) || !ge::assets::decode_pcx(bytes, path, &pcx, &error))
    return nullptr;
  img.width = pcx.width;
  img.height = pcx.height;
  img.rgba = ge::assets::pcx_rgba(pcx);
  for (size_t i = 0; i < pcx.indices.size(); i++)
    if (pcx.indices[i] == kSeeThrough) img.rgba[i * 4 + 3] = 0;
  return &img;
}

std::string picked(const ui::Item* it) {
  if (it == nullptr || it->choice < 0 || static_cast<size_t>(it->choice) >= it->choices.size())
    return {};
  return it->choices[static_cast<size_t>(it->choice)];
}

}  // namespace

void q2_fill(const Host& host, ui::Page& page) {
  if (page.id == "host") {
    if (ui::Item* map = page.find("map"); map != nullptr && host.files != nullptr) {
      std::string name = picked(map);
      for (char& c : name)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
      const auto& titles = map_titles(*host.files);
      const auto title = titles.find(name);
      map->hint = title != titles.end() ? title->second : std::string();
    }
    if (ui::Item* name = page.find("sv_hostname"); name != nullptr && host.console != nullptr)
      if (const ge::console::Cvar* cv = host.console->cvars().find("sv_hostname"))
        name->text = name->text.substr(0, name->text.find("  ")) + "  " + cv->value;
  }
  if (page.id == "setup") {
    ui::Item* skin = page.find("figskin");
    const std::string model = picked(page.find("model")), name = picked(skin);
    if (skin != nullptr)
      skin->picture = host.files != nullptr && !model.empty() && !name.empty()
                          ? icon(*host.files, "players/" + model + "/" + name + "_i.pcx")
                          : nullptr;
  }
}

}  // namespace shooters_edge::menu
