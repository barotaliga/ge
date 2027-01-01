// The modern menu's search (docs/menu-modern.md § 3.9) in every game: the words a player of any of
// them types (ours, a setting's console name, an older game's name) bring the right row first;
// every row is found by every setting it writes and every key by its command; the loaded game's
// synonyms count; a result opens its page on its row, an advanced one in the Simple menu too.
//
// ge:summary Tests the modern menu's search: old names first, every row by its settings, synonyms
// ge:keywords test menu modern-menu search find-setting old-names gamma picmip always-run synonyms
// ge:skill ui testing
#include "shooters_edge/menu/modern/modern_menu.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "shooters_edge/games/q1/menu/q1_menu.hpp"
#include "shooters_edge/games/q2/menu/q2_pages.hpp"
#include "shooters_edge/games/q3/menu/q3_pages.hpp"
#include "shooters_edge/menu/game_menu.hpp"
#include "shooters_edge/menu/main_menu_internal.hpp"
#include "shooters_edge/menu/screen_page.hpp"
#include "shooters_edge_screen_desk.hpp"

namespace {

namespace sm = shooters_edge::menu;
namespace mm = shooters_edge::menu::modern;
using ge::ui::ItemKind;

const sm::MenuTable* const kGames[] = {&sm::q1_menu(), &sm::q2_menu(), &sm::q3_menu()};

std::string found(const ge::ui::Menu& menu, std::string_view text) {
  const std::vector<ge::ui::MenuHit> hits = mm::find_rows(menu, text);
  if (hits.empty()) return "(nothing)";
  return menu.page(hits[0].page)->title + "/" + menu.page(hits[0].page)->find(hits[0].item)->text;
}

}  // namespace

TEST(the_words_of_every_game_bring_the_right_row_first) {
  const std::pair<const char*, const char*> asked[] = {
      {"gamma", "Video/Brightness"},
      {"r_gamma", "Video/Brightness"},
      {"vid_gamma", "Video/Brightness"},
      {"brightness", "Video/Brightness"},
      {"picmip", "Graphics/Textures"},
      {"r_picmip", "Graphics/Textures"},
      {"gl_picmip", "Graphics/Textures"},
      {"always run", "Controls/Always Run"},
      {"cl_run", "Controls/Always Run"},
      {"fov", "Video/Field of View"},
      {"cg_fov", "Video/Field of View"},
      {"com_maxfps", "Video/Max FPS"},
      {"max fps", "Video/Max FPS"},
      {"swapinterval", "Video/V-Sync"},
      {"vsync", "Video/V-Sync"},
      {"resolution", "Video/Resolution"},
      {"fullscreen", "Video/Display Mode"},
      {"r_mode", "Video/Resolution"},
      {"gl_mode", "Video/Resolution"},
      {"r_fullscreen", "Video/Display Mode"},
      {"refresh rate", "Video/Refresh Rate"},
      {"monitor", "Video/Display"},
      {"widescreen", "Video/Aspect Ratio"},
      {"cg_drawfps", "Video/Show FPS"},
      {"antialiasing", "Graphics/Anti-Aliasing"},
      {"anisotropy", "Graphics/Texture Filter"},
      {"texturemode", "Graphics/Texture Filter"},
      {"cg_shadows", "Graphics/Shadows"},
      {"s_volume", "Audio/Volume"},
      {"volume", "Audio/Volume"},
      {"music", "Audio/Music"},
      {"sensitivity", "Controls/Sensitivity"},
      {"m_pitch", "Controls/Sensitivity"},
      {"cg_drawgun", "Game/Show Weapon"},
      {"cl_gun", "Game/Show Weapon"},
      {"bob", "Game/Camera Movement"},
      {"lagometer", "HUD/Connection"},
      {"netgraph", "HUD/Connection"},
      {"crosshairsize", "Crosshair/Size"},
      {"walk", "Keys/Walk"},
      {"scoreboard", "Keys/Scores"},
      {"messagemode2", "Keys/Say Team"},
  };
  for (const sm::MenuTable* game : kGames) {
    mm::ModernMenu modern;
    const sm::MenuTable* t = modern.build(*game, nullptr);
    CHECK(t != nullptr);
    if (t == nullptr) continue;
    ge::ui::Menu menu = sm::build_menu(*t);
    test_screen::FixedDesk desk;
    sm::ScreenPage screen;
    screen.set_desk(&desk);
    screen.build(menu, true);
    for (const ge::ui::MenuHit& hit : mm::find_rows(menu, "crosshair"))
      CHECK_MSG(hit.item != "search" && hit.item != "reset", "the foot of " + hit.page);
    for (const auto& [typed, row] : asked)
      CHECK_MSG(found(menu, typed) == row, std::string(game->game) + ": \"" + typed + "\" finds " +
                                               found(menu, typed) + ", not " + row);
  }
}

TEST(every_row_is_found_by_every_setting_it_writes_and_every_key_by_its_command) {
  for (const sm::MenuTable* game : kGames) {
    mm::ModernMenu modern;
    const sm::MenuTable* t = modern.build(*game, nullptr);
    CHECK(t != nullptr);
    if (t == nullptr) continue;
    const ge::ui::Menu menu = sm::build_menu(*t);
    const auto has = [&menu](std::string_view typed, std::string_view page, std::string_view id) {
      return std::ranges::any_of(mm::find_rows(menu, typed), [&](const auto& hit) {
        return hit.page == page && hit.item == id;
      });
    };
    for (const sm::Entry& e : t->entries) {
      // The foot of every page, and the many rows over the bits of one number.
      if (e.id == "menu_advanced" || e.bit >= 0) continue;
      for (const std::string_view setting : sm::detail::main_menu::settings_of(e))
        CHECK_MSG(has(setting, e.page, e.id), std::string(game->game) + ": " +
                                                  std::string(setting) + " does not find " +
                                                  std::string(e.page) + "/" + std::string(e.id));
    }
    for (const sm::Control& c : t->controls) {
      const auto hits = mm::find_rows(menu, c.command);
      CHECK_MSG(std::ranges::any_of(hits,
                                    [&](const auto& hit) {
                                      return hit.page == "controls" &&
                                             menu.page("controls")->find(hit.item)->text == c.text;
                                    }),
                std::string(game->game) + ": no key by " + std::string(c.command));
    }
  }
}

TEST(a_result_opens_an_advanced_row_and_the_loaded_games_own_spelling_finds_one) {
  ge::console::Console con;
  sm::GameMenu menu;
  menu.add_cvars(con);
  con.cvars().add({.name = "m_filter", .fallback = "0"});
  con.cvars().add_synonym("my_old_mouse", "m_filter");
  sm::Host host{.console = &con, .table = &menu.set_table(sm::q1_menu())};
  menu.show(host, "main");
  menu.show(host, "search");
  menu.update({}, false, host, 0.02);
  menu.main().page("search")->find("find")->entry = "my_old_mouse";
  menu.update({}, false, host, 0.02);
  const ge::ui::Item* hit = menu.main().page("search")->find("hit0");
  CHECK(hit != nullptr);
  if (hit == nullptr) return;
  CHECK_MSG(hit->text == "Smoothing", hit->text);
  CHECK(hit->choices == std::vector<std::string>{"Controls"});
  CHECK(menu.main().focus("hit0"));
  menu.update({.accept = true}, false, host, 0.02);
  menu.update({}, false, host, 0.02);
  CHECK(con.cvars().find("menu_advanced")->value == "0");
  CHECK(menu.main().top().id == "mouse");
  CHECK(menu.main().focused() != nullptr && menu.main().focused()->id == "m_filter");
}
