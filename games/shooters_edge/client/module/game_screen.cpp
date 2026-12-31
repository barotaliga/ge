// A game's own screen: game_screen.hpp.
//
// ge:summary A game's own screen: the screens of the game modules built
// ge:keywords game-screen make_game_screens
// ge:skill ui shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/client/module/game_screen.hpp"

#include <algorithm>

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/window/controls.hpp"

namespace shooters_edge::client {

GameScreens make_game_screens(const ScreenSetup& setup) {
  GameScreens out;
  for (const ClientModule* m : client_modules())
    if (m->make_screen != nullptr) out.push_back(m->make_screen(setup));
  return out;
}

void screens_frame(const GameScreens& screens, int f1, bool& layout_up, int& view_size,
                   bool keys_free, const ControlSettings* keys) {
  layout_up = false;
  view_size = 100;
  for (const auto& s : screens) {
    s->help_key(f1);
    s->scores_key(keys_free && keys != nullptr && scores_held(*keys));
    layout_up = layout_up || s->layout_up();
    view_size = std::min(view_size, s->view_size());
  }
}

ViewRect screens_view_box(const GameScreens& screens, int width, int height) {
  for (const auto& s : screens)
    if (const ViewRect box = s->view_box(width, height); box.w > 0 && box.h > 0) return box;
  return {};
}

GameScreen* page_screen(const GameScreens& screens) {
  for (const auto& s : screens)
    if (s->page().up) return s.get();
  return nullptr;
}

bool page_stands(const GameScreens& screens) {
  const GameScreen* const s = page_screen(screens);
  return s != nullptr && s->page().stands;
}

void draw_screens_page(const GameScreens& screens, ge::ui::DrawList& dl, double t, int width,
                       int height) {
  if (GameScreen* s = page_screen(screens)) s->draw_page(dl, t, width, height);
}

void page_takes_keys(std::vector<uint16_t>& taken) {
  constexpr uint16_t kF1 = 58, kF12 = 69;  // HID usages
  for (uint16_t key = kF1; key <= kF12; ++key) taken.push_back(key);
}

double screens_demo_fov_y(const GameScreens& screens, const DemoState& ds, double own,
                          bool recording, int width, int height, double fallback) {
  double out = fallback;
  for (const auto& s : screens)
    if (s->demo_fov_y(ds, own, recording, width, height, out)) return out;
  return fallback;
}

bool draw_screens_loading(const GameScreens& screens, ge::ui::DrawList& dl, std::string_view game,
                          std::string_view map, int width, int height) {
  for (const auto& s : screens)
    if (s->draw_loading(dl, game, map, width, height)) return true;
  return false;
}

bool draw_screens_joining(const GameScreens& screens, ge::ui::DrawList& dl,
                          const std::optional<JoinShown>& shown, double t, int width, int height) {
  if (!shown) return false;
  for (const auto& s : screens)
    if (s->draw_joining(dl, *shown, t, width, height)) return true;
  return false;
}

GameScreen* draw_recorded_bar(const GameScreens& screens, ge::ui::DrawList& dl, const DemoState& ds,
                              const ge::hud::NetHistory* lag, int unanswered, double t, int width,
                              int height, std::string_view centre,
                              const ge::hud::CrosshairSettings* crosshair) {
  for (const auto& s : screens)
    if (s->draw_recorded(dl, ds, lag, unanswered, t, width, height, centre, crosshair)) {
      if (const WornOver* over = s->worn_over(); over != nullptr)
        for (const auto& other : screens)
          if (other->draw_over(dl, *over, width, height)) break;
      return s.get();
    }
  return nullptr;
}

GameScreen* draw_listen_bar(const GameScreens& screens, ge::ui::DrawList& dl,
                            const server::RulesRunner* rules, const SearchPath& files,
                            const RemixFiles& remix, const hud::Status& st, bool match,
                            const ge::hud::CrosshairSettings* crosshair, std::string_view centre,
                            double t, int width, int height, const hud::HudArt*& worn_art) {
  worn_art = nullptr;
  for (const auto& s : screens)
    if (worn_art == nullptr) worn_art = s->worn_art(rules);
  for (const auto& s : screens)
    if (s->draw_listen(dl, rules, files, remix, st, match, crosshair, centre, t, width, height))
      return s.get();
  return nullptr;
}

}  // namespace shooters_edge::client
