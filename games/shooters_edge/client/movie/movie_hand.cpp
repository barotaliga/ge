// The weapon in a film's hand (movie_hand.hpp).
//
// ge:summary MovieHand: a recording's held weapon, or the one a film's figure holds and fires
// ge:keywords movie_hand recorded staged eyes-of stride film held-weapon
// ge:skill replay held-weapons
// ge:test tests/shooters_edge_movie_set_test.cpp
#include "shooters_edge/client/movie/movie_hand.hpp"

#include <algorithm>
#include <cmath>
#include <string>

#include "bsp/map.hpp"
#include "shooters_edge/client/movie/movie_set.hpp"

namespace shooters_edge::client {
namespace gm = ge::movie;

namespace {
constexpr double kPaceFollow = 12;  // the stride follows the eyes' speed at this rate, 1/s
constexpr double kMostPace = 25;    // m/s: faster than this he was carried off, not walking
}  // namespace

void MovieHand::open(const GameAdapter& game, const SearchPath& files) {
  models_.clear();
  fires_ = false;
  at_eye_ = game.held_weapons != nullptr && load_held_set(game, files, {}, models_);
  if (at_eye_ && game.game != nullptr)
    names_.assign(game.game->held_weapons.begin(), game.game->held_weapons.end());
  std::string why;
  if (!models_.empty()) fires_ = load_held_fire(fire_, &why, names_);
  cut();
}

void MovieHand::cut() {
  held_ = {};
  held_.hand.at_eye = at_eye_;
  held_.recording = true;
  fire_.shots = {};
  fire_.left.clear();
  walk_ = {};
  known_ = false;
  pace_ = 0;
}

double MovieHand::pace(const ge::render::FrameView& view, double dt) {
  if (known_ && dt > 0) {
    const double now = std::hypot(view.eye[0] - was_[0], view.eye[2] - was_[2]) / dt;
    if (now < kMostPace) pace_ += (now - pace_) * (1 - std::exp(-kPaceFollow * dt));
  }
  if (!known_ || dt > 0) std::copy(view.eye, view.eye + 3, was_);
  known_ = true;
  return pace_;
}

const view::HandFrame* MovieHand::shown(const ge::render::FrameView& view, double t, FxState& state,
                                        FxFrame& fx) {
  if (fires_) hand_fx(state, fire_, hand_, true, view.time_s, t, fx);
  return hand_.drawn ? &hand_ : nullptr;
}

const view::HandFrame* MovieHand::recorded(const DemoState& s, const view::ViewSettings& set,
                                           const ge::render::FrameView& view, double t, double dt,
                                           FxState& state, FxFrame& fx) {
  if (models_.empty()) return nullptr;
  walk_.velocity = {static_cast<float>(pace(view, dt) / ge::bsp::kUnitM), 0, 0};
  hand_ = step_demo_held(s, held_, set, models_, view, t, dt, &walk_);
  return shown(view, t, state, fx);
}

const view::HandFrame* MovieHand::staged(const gm::Plan& plan, const gm::Moment& now, int actor,
                                         const FilmCast& cast, bool q2, double since_s,
                                         const view::ViewSettings& set,
                                         const ge::render::FrameView& view, double t, double dt,
                                         FxState& state, FxFrame& fx) {
  const auto who = std::ranges::find(now.actors, actor, &gm::ActorMoment::actor);
  if (models_.empty() || who == now.actors.end() || who->holds == nullptr) return nullptr;
  // The weapons a film knows stand in the order the game's hand has them.
  const gm::ActorTrack& track = plan.actors[static_cast<size_t>(actor)];
  const FilmFigure* const figure = track.who != nullptr ? cast.figure(track.who->figure) : nullptr;
  const FilmShot* const shot = held_by(cast, figure, track, who->holds);
  if (shot == nullptr || !shot->home.empty()) return nullptr;
  const auto place = shot - cast.shots.data();
  if (static_cast<size_t>(place) >= models_.size()) return nullptr;

  view::HandInput in;
  in.weapon = static_cast<view::Weapon>(place);
  in.place.look_yaw = view.heading;
  in.place.look_pitch = view.pitch;
  in.place.ground_speed = pace(view, dt);
  if (in.place.ground_speed > kWalking) held_.stride_s += dt;
  in.place.stride_s = held_.stride_s;
  in.q2 = q2;
  in.quake = !q2;
  double fired_s = -1;  // his last shot
  for (const gm::Happening& h : plan.happenings) {
    if (h.kind != gm::Happening::Kind::fire || h.actor != actor || h.from_s > now.t) continue;
    fired_s = std::max(fired_s, h.from_s);
    if (h.from_s > since_s) in.fired = true;
  }
  if (held_.hand.fresh) held_.hand.held = held_.hand.wanted = in.weapon;  // up already
  ge::camera::Pose pose;
  pose.eye = {view.eye[0], view.eye[1], view.eye[2]};
  pose.yaw = view.heading, pose.pitch = view.pitch;
  pose.fov_y = view.fov_y, pose.near_m = view.near_m;
  hand_ = view::step_hand(held_.hand, in, set, models_, pose, dt);
  const int most = static_cast<int>(models_[static_cast<size_t>(place)].frames.size());
  if (shot->hand_last >= 0 && shot->hand_idle < most) {
    const double run = fired_s < 0 ? -1 : (now.t - fired_s) / kFilmFrameS + shot->hand_first;
    if (run >= 0 && run <= shot->hand_last) {
      play(run, shot->hand_last, shot->hand_last + 1);
    } else {
      const int from = shot->hand_last + 1;
      const double idle = std::fmod(now.t / kFilmFrameS, shot->hand_idle - from + 1);
      play(from + idle, shot->hand_idle, from);
    }
    view::aim_hand(held_.hand, set, models_, pose, hand_);
  }
  return shown(view, t, state, fx);
}

// The frame `at`, on its way to the next one; `after` follows `last`.
void MovieHand::play(double at, int last, int after) {
  hand_.frame_a = static_cast<int>(at);
  hand_.frame_b = hand_.frame_a >= last ? after : hand_.frame_a + 1;
  hand_.frame_t = at - hand_.frame_a;
}

}  // namespace shooters_edge::client
