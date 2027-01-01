// Quake II's own screen: q2_game_screen.hpp.
//
// ge:summary Quake II's own screen: its bar, its worn bar over the classic status, its 2D settings
// ge:keywords q2 game-screen q2-bar worn-bar
// ge:skill ui shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include "shooters_edge/games/q2/client/q2_game_screen.hpp"

#include <utility>

#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::client {

extern const ClientModule q2_client_module;

Q2GameScreen::Q2GameScreen(const ClientModule& m, const ScreenSetup& setup)
    : GameScreen(m), view_(setup.rules_view) {
  bar.files = setup.files;
  bar.binds = setup.binds;
  bar.screen = &screen;
  bar.shared_2d = setup.shared_2d;
  bar.gamma = setup.gamma;
  if (setup.console != nullptr)
    add_q2_bar_commands(*setup.console, bar);  // dumpstatusbar, dumplayout, aashot, aadump
  worn.bar.screen = &screen;
  worn.bar.shared_2d = setup.shared_2d;
  last_ = &bar;
}

void Q2GameScreen::set_aside() { screen = Q2Screen{}; }

void Q2GameScreen::pictures(const ClassicPictures& pics) { bar_pictures(bar, pics); }

void Q2GameScreen::remix_reset(const RemixFiles& remix) {
  worn_hud_reset(worn, remix);
  bar.muted = worn.bar.muted = muted;
  worn.bar.files = &remix.files;
}

bool Q2GameScreen::draw_over(ge::ui::DrawList& dl, const WornOver& over, int width, int height) {
  if (over.items != module->id || over.status == nullptr) return false;
  run_worn_bar(worn.bar, *over.status, over.match, static_cast<int64_t>(over.status->t * 10), width,
               height);
  draw_q2_bar(dl, worn.bar, q2_bar_scale(worn.bar, width, height));
  return true;
}

bool Q2GameScreen::demo_fov_y(const DemoState& ds, double own, bool recording, int width,
                              int height, double& out) const {
  if (ds.format != DemoFormat::q2) return false;
  out = q2_demo_fov_y(ds, own, recording, screen, view_ != nullptr ? *view_ : RulesView{}, width,
                      height);
  return true;
}

bool Q2GameScreen::draw_recorded(ge::ui::DrawList& dl, const DemoState& ds,
                                 const ge::hud::NetHistory* lag, int unanswered, double t,
                                 int width, int height, std::string_view centre,
                                 const ge::hud::CrosshairSettings* crosshair) {
  q2_bar_net(bar, lag, unanswered, t);  // scr_lag_draw's packets
  if (!draw_recorded_q2_bar(dl, bar, ds, width, height, centre, crosshair)) return false;
  last_ = &bar;
  return true;
}

bool Q2GameScreen::draw_listen(ge::ui::DrawList& dl, const server::RulesRunner* rules,
                               const SearchPath& files, const RemixFiles& remix,
                               const hud::Status& st, bool match,
                               const ge::hud::CrosshairSettings* crosshair, std::string_view centre,
                               double t, int width, int height) {
  worn.bar.files = &remix.files;  // the worn bar's pictures from the remix's files
  // Another game's weapons fired whole: that game's own HUD shows them, and of Quake II's own only
  // the screens its rules put up (the help computer, the inventory, the scores).
  int64_t frame = 0;
  if (const server::RulesWorld* world = q2_bar_world(rules, frame);
      world != nullptr && remix.arms != nullptr && remix.arms->items != module->id) {
    Screen2D screens_only = bar.shared_2d != nullptr ? *bar.shared_2d : Screen2D{};
    if (screens_only.draw2d == 2) screens_only.draw2d = 1;
    const Screen2D* own = std::exchange(bar.shared_2d, &screens_only);
    bar.files = &files;
    bar.now = t;
    run_q2_bar(bar, *world, 0, frame, width, height);
    add_q2_screen(bar, 0, {}, width, height);
    draw_q2_bar(dl, bar, q2_bar_scale(bar, width, height));
    bar.shared_2d = own;
    last_ = &bar;
    return false;
  }
  if (!draw_q2_bars(dl, bar, worn.bar, rules, files, remix, st, match, crosshair, centre, t, width,
                    height))
    return false;
  last_ = rules != nullptr && server::q2_of(*rules) != nullptr ? &bar : &worn.bar;
  return true;
}

const ge::ui::Image* Q2GameScreen::chat_font() { return q2_font_image(*last_); }

int Q2GameScreen::chat_scale(int width, int height) const {
  return q2_bar_scale(*last_, width, height);
}

const hud::HudArt* Q2GameScreen::worn_art(const server::RulesRunner* rules) const {
  return rules != nullptr && server::q2_of(*rules) != nullptr ? &worn.art : nullptr;
}

Q2GameScreen* q2_screen_of(std::span<const std::unique_ptr<GameScreen>> screens) {
  for (const auto& s : screens)
    if (s->module == &q2_client_module) return static_cast<Q2GameScreen*>(s.get());
  return nullptr;
}

std::unique_ptr<GameScreen> make_q2_screen(const ScreenSetup& setup) {
  return std::make_unique<Q2GameScreen>(q2_client_module, setup);
}

}  // namespace shooters_edge::client
