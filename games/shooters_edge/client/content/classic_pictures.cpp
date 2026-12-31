// The window's classic pictures, the packs' or their enhanced copies (classic_pictures.hpp).
//
// ge:summary Loads the classic menu and status bar pictures through the game's adapter
// ge:keywords classic-pictures load upgrade cached_picture find_cache
// ge:skill enhance ui
// ge:test tests/shooters_edge_menu_test.cpp
#include "shooters_edge/client/content/classic_pictures.hpp"

#include "core/output.hpp"

#include "shooters_edge/classic/thing_picture.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/menu/main_menu.hpp"

namespace shooters_edge::client {

ClassicPictures load_classic_pictures(const SearchPath& files, bool enhance,
                                      const std::filesystem::path& cache_root,
                                      const GameAdapter* game) {
  const GameAdapter& g = game != nullptr ? *game : home_adapter();
  ClassicPictures out = g.pictures(g, files, enhance, cache_root);
  if (g.menu != nullptr)
    if (const menu::OwnLook* look = menu::game_table(g.menu(g)).look; look != nullptr) {
      out.menu.pages = look->classic;  // the game's own board and level screens are drawn with it
      out.pointers = {menu::load_pointers(look->pointers,
                                          [&](std::string_view name) {
                                            return ge::classic::thing_picture(files, name);
                                          }),
                      look->pointer != nullptr};
    }
  return out;
}

void say_hud_pictures(const hud::HudArt& art, const SearchPath& files, const std::string& why) {
  namespace out = ge::core::output;
  if (!art.bar.empty())
    out::status("shooters_edge: the HUD draws the packs' own status bar pictures" +
                std::string(art.density > 1 ? ", enhanced (scr_upscale)" : ""));
  else if (!archive_paths(files).empty())
    out::status("shooters_edge: the HUD has no status bar pictures: " + why);
}

const hud::HudArt& hud_art_of(const SearchPath& files, const hud::HudArt& game,
                              const hud::HudArt& own) {
  return files.folder.empty() ? own : game;
}

}  // namespace shooters_edge::client
