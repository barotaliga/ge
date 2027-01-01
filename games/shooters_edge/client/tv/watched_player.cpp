// The weapon and status bar of the player a hub's page shows (watched_player.hpp).
//
// ge:summary The watched player's held weapon and status bar on a hub's pages, defined
// ge:keywords web watch viewer held-weapon status-bar draw_status_2d step_demo_held
// ge:skill net shooter ui
#include "shooters_edge/client/tv/watched_player.hpp"

#include <cstdio>
#include <string>

#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/hud/page_letters.hpp"
#include "shooters_edge/client/hud/scores.hpp"

namespace shooters_edge::client {

void WatchedPlayer::open(const SearchPath& files, const GameAdapter& game) {
  const std::string id(game.game->id);
  if (game_ == id) return;
  game_ = id;
  weapons_.clear();
  std::string why;
  at_eye_ = game.held_weapons != nullptr && game.held_weapons(game, files, weapons_, why);
  if (!at_eye_) {
    weapons_.clear();
    if (!why.empty())
      std::fprintf(stderr, "shooters_edge_viewer: no weapon is drawn: %s\n", why.c_str());
  }
  const ClassicPictures pictures =
      load_classic_pictures(files, !hud_.classic_picture && page_letters(files, game), {}, &game);
  art_ = pictures.hud;
  menu_art_ = pictures.menu;
  if (art_.bar.empty()) art_ = hud::free_art();
  art_.finish();
  screens_ = make_game_screens({.files = &files});
  for (const auto& screen : screens_) screen->pictures(pictures);
  level();
}

void WatchedPlayer::level(bool recording) {
  held_ = {};
  held_.hand.at_eye = at_eye_;
  held_.recording = recording;
}

const view::HandFrame* WatchedPlayer::hand(const DemoState& s, const ge::render::FrameView& view,
                                           double t, double dt) {
  if (weapons_.empty()) return nullptr;
  hand_ = step_demo_held(s, held_, settings_, weapons_, view, t, dt);
  return &hand_;
}

float WatchedPlayer::bar(ge::ui::DrawList& overlay, const DemoState& read, const DemoState& s,
                         double t, int width, int height) {
  // The crosshair stands in the middle of the view as it will be shown, and the view stands over
  // the bar: what is laid out now is moved up by the rise of the frame before.
  rise_ = 0;
  board_.as_made = hud_.classic_picture;
  if (s.eye_unset || s.intermission) hud_.layout.view_rise = 0;
  if (s.eye_unset) return 0;
  for (const auto& screen : screens_) screen->scores_key(scores);
  // A game that draws its own: its bar and its boards, the match's end with them.
  if (draw_recorded_bar(screens_, overlay, read, nullptr, 0, t, width, height, {},
                        shown_crosshair(hud_)) != nullptr) {
    hud_.layout.view_rise = 0;
    return 0;
  }
  const float bottom =
      s.intermission ? 0
                     : draw_status_2d(overlay, hud_, demo_status(s, t), art_, hud::hud_style(art_),
                                      screen_2d_, graph_, t, width, height);
  if (!s.intermission) rise_ = hud::view_over_bars(hud_, height);
  if (!draw_joined_level_end(overlay, s, menu_art_, width, height))
    draw_watched_scores(overlay, s, menu_art_, width, height, scores, false, board_,
                        hud::status_bar_unit(hud_));
  return bottom;
}

}  // namespace shooters_edge::client
