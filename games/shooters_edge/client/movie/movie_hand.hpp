// THE WEAPON IN A FILM'S HAND: a cut to somebody's eyes shows what he holds as his own player saw
// it. A recording's is the one the match says (client/held/held.hpp's `step_demo_held`); a figure
// of the film's holds what its script gave him, and fires it when the script does. A game that
// draws its own held weapon with its scene (Quake III Arena) has none here.
//
// ge:summary The held weapon of the player or the film's figure whose eyes the camera is
// ge:keywords movie film eyes-of held-weapon first-person movie_hand view-model hand
// ge:skill replay held-weapons
// ge:test tests/shooters_edge_movie_set_test.cpp
#pragma once

#include <span>
#include <vector>

#include "movie/moment.hpp"
#include "movie/plan.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/held/held.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/movie/film_cast.hpp"

namespace shooters_edge::client {

class MovieHand {
 public:
  void open(const GameAdapter& game, const SearchPath& files);
  std::span<const ge::viewmodel::HeldModel> models() const { return models_; }
  void cut();  // another's eyes, or another moment: nothing carries over
  // The hand seen by `view` at `t` s, its shots' fire put into `fx`; null: no weapon is seen.
  const view::HandFrame* recorded(const DemoState& s, const view::ViewSettings& set,
                                  const ge::render::FrameView& view, double t, double dt,
                                  FxState& state, FxFrame& fx);
  // The actor `actor` of `plan`; his shots after `since_s` are new.
  const view::HandFrame* staged(const ge::movie::Plan& plan, const ge::movie::Moment& now,
                                int actor, const FilmCast& cast, bool q2, double since_s,
                                const view::ViewSettings& set, const ge::render::FrameView& view,
                                double t, double dt, FxState& state, FxFrame& fx);

 private:
  void play(double at, int last, int after);
  double pace(const ge::render::FrameView& view, double dt);
  const view::HandFrame* shown(const ge::render::FrameView& view, double t, FxState& state,
                               FxFrame& fx);

  std::vector<ge::viewmodel::HeldModel> models_;
  std::vector<std::string_view> names_;
  bool at_eye_ = false, fires_ = false;
  HeldFire fire_;
  HeldState held_;
  DemoEyes walk_;
  view::HandFrame hand_;
  double was_[3] = {}, pace_ = 0;  // the eyes a frame ago, m; how fast they go, m/s
  bool known_ = false;
};

}  // namespace shooters_edge::client
