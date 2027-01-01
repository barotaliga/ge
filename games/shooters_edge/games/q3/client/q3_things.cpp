// Quake III Arena's things in the classic picture (q3_things.hpp): the rail's glow, the frame
// drawn, and the item clock, barrel spin and shot axes the pictures share.
//
// ge:summary Quake III's scene as the classic picture's meshes and lights: the frame
// ge:keywords q3 q3-things make_q3_things item-clock barrel-spin
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_things.hpp"

#include <utility>

#include "shooters_edge/client/view/death_view.hpp"
#include "shooters_edge/games/q3/client/q3_things_internal.hpp"

namespace shooters_edge::client {

using namespace detail::q3_things;

void q3_rail_glow(const Q3SceneFigure& fig, uint8_t colour[4]) {
  if (fig.weapon != gc::kQ3Railgun) return;
  // Dark as it fires, back to the holder's colour over a second and a half.
  constexpr int32_t kRechargeMs = 1500;
  const float share =
      fig.fired_ms >= 0 && fig.fired_ms < kRechargeMs ? float(fig.fired_ms) / kRechargeMs : 1.0f;
  for (size_t k = 0; k < 3; ++k) colour[k] = uint8_t(float(fig.glow[k]) * share);
  colour[3] = 255;
}

namespace detail::q3_things {}  // namespace detail::q3_things

namespace detail::q3_things {

// A burst this near where a player last stood (units) is his (v_deathcam's head).
constexpr float kHeadBurstReach = 64;

bool Q3Things::head_of(int entity, ThingsHead& out) const {
  const int32_t e = entity > 0 ? entity : own_entity_;
  if (e <= 0) return false;
  DeadHead head;
  if (dead_head(fallen_.bodies(), e + 1, head)) {
    out.body = true;
    out.eye[0] = head.eye.x, out.eye[1] = head.eye.y, out.eye[2] = head.eye.z;
    out.centre[0] = head.centre.x, out.centre[1] = head.centre.y, out.centre[2] = head.centre.z;
    out.turn[0] = head.turn.x, out.turn[1] = head.turn.y, out.turn[2] = head.turn.z;
    out.turn[3] = head.turn.w;
    return true;
  }
  // Burst: the skull of the burst where he last stood.
  const auto seen = memory_.find(e);
  if (seen == memory_.end()) return false;
  ge::shooter::Vec3f at{}, angles{};
  if (!effects_.skull_near(seen->second.at, kHeadBurstReach, at, angles)) return false;
  out.piece = true;
  for (int k = 0; k < 3; ++k) out.at[k] = at[k], out.angles[k] = angles[k];
  return true;
}

ThingsDrawn Q3Things::frame(const ThingsFrame& f) {
  list_.clear();
  lights_.clear();
  casters_.clear();
  thing_casters_.clear();
  held_count_ = held_powers_ = held_solid_ = 0;
  touches_.clear();
  strikes_.clear();
  cast_.clear();
  stood_in_ = false;
  own_muzzle_ = {};
  glass_gun_ = {};
  tip_ = tip_now_;
  tip_drawn_ = tip_drawn_now_;
  tip_drawn_now_ = false;
  if (lent_) return lent_frame(f);
  const Q3Scene* scene = f.fx != nullptr ? f.fx->q3 : nullptr;
  if (scene == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
  // A jump in time (a recording sought): every clip begun, every body and every piece in the air
  // belongs to the moment left. Kept, a clip's start would lie ahead of the clock after a jump
  // back, and its figure stand in its first frame until the clock came there again.
  if (std::exchange(jumps_, f.fx->jumps) != f.fx->jumps) {
    memory_.clear();
    wounds_.clear();
    was_dead_.clear();
    fallen_.forget();
    effects_.forget();
  }
  scene = with_own_shots(f, *scene);
  wear_ = scene->wear;
  // The scene's clock a frame ago; the same clock drawn twice is one frame.
  if (scene->time_ms != now_ms_) {
    before_ms_ = now_ms_;
    now_ms_ = scene->time_ms;
  }

  // The order the game goes through a frame's entities in: the viewer's own figure, then by
  // entity number. Rows of `order_`: figures, then items, then shots.
  const size_t figures = scene->figures.size(), items = scene->items.size();
  const size_t all = figures + items + scene->shots.size();
  order_.resize(all);
  for (size_t i = 0; i < all; ++i) order_[i] = i;
  const auto key = [&](size_t at) {
    if (at < figures) {
      const Q3SceneFigure& fig = scene->figures[at];
      return std::pair<int, int32_t>(fig.own ? 0 : 1, fig.entity);
    }
    if (at < figures + items) return std::pair<int, int32_t>(1, scene->items[at - figures].entity);
    return std::pair<int, int32_t>(1, scene->shots[at - figures - items].entity);
  };
  std::stable_sort(order_.begin(), order_.end(),
                   [&](size_t a, size_t b) { return key(a) < key(b); });

  // Every light before any mesh: a model is lit by all of the frame's.
  shared_ = q3_shared_fx(f.picture, f.classic);
  holograms_ = f.picture != nullptr && f.picture->ce.respawns && !f.classic;
  powers_drawn_ = f.picture != nullptr && f.picture->ce.powerups && !f.classic;
  collect_lights(*scene, order_);
  if (f.classic && q3_worn_fx(wear_)) collect_worn_lights(*f.fx);
  list_.lights = lights_;
  // In the modern look the fog brushes are the frame's area fog: no figure lays its own.
  list_.fogs = {};
  if (f.classic) list_.fogs = f.map->fogs;
  // cg_shadows 2: every figure, item and piece casts, but for what the parts below leave out.
  list_.casts = f.picture != nullptr && f.picture->q3fx.shadows == 2;
  eyes_.eye = ba::eye_of(*f.eye);
  eyes_.fov_y = f.eye->fov_y;
  eyes_.through = f.through;
  effects_.begin(*scene);
  fallen_.begin(f, *scene);
  for (const Q3SceneFigure& fig : scene->figures)  // a film's own: its body tears, or these fly
    if (fig.death.told() && fig.death.gibbed) effects_.told(fig);
  for (const Vec3f& at : fallen_.torn()) effects_.torn(at);
  for (const Vec3f& at : fallen_.drips()) effects_.bleeds(at);
  for (const size_t at : order_) {
    if (at < figures) {
      add_figure(f, *scene, scene->figures[at]);
    } else if (at < figures + items) {
      add_item(f, *scene, scene->items[at - figures]);
    } else {
      add_shot(f, *scene, scene->shots[at - figures - items]);
    }
  }
  add_fallen(f, *scene);
  warp_arrivals(f);
  char_burning(f);
  add_returning(f, *scene);
  for (const Q3SceneProp& prop : scene->props) add_prop(f, prop);
  bases_.add(f, *scene, eyes_, list_, room_);
  looks_.add_blasts(f, *scene, eyes_, list_, room_);
  add_wounds(*scene);
  // What the frame's events left, after everything that stands in it.
  effects_.add(f, *scene, eyes_, list_, room_);
  worn_effects_.add(f, wear_, eyes_, list_);
  // A figure gone from the match is forgotten after a while.
  if (memory_.size() > size_t{4} * kFigureRoom) {
    std::erase_if(memory_, [&](const auto& kept) {
      return scene->time_ms - kept.second.seen_ms > 10000 || kept.second.seen_ms > scene->time_ms;
    });
  }
  casters_.insert(casters_.end(), thing_casters_.begin(), thing_casters_.end());
  // v_deathcam: the viewer's head as this frame drew it, for the next view.
  if (f.fx->own_head != nullptr) {
    *f.fx->own_head = {};
    head_of(f.fx->has_own ? f.fx->own.entity : 0, *f.fx->own_head);
  }
  effects_.touches(touches_);
  q3_strikes(*scene, strikes_);
  ThingsDrawn drawn{list_.placed(), lights_, casters_, touches_, strikes_, list_.casts};
  drawn.held_first = held_first_, drawn.held_count = held_count_;
  drawn.held_powers = held_powers_, drawn.held_solid = held_solid_;
  return drawn;
}

Vec3f Q3Things::gun_shift_of(const ThingsFrame& f) const {
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  double u[3] = {0, 0, 0};
  if (f.fx->held != nullptr) view::gun_shift_units(*f.fx->held, 1.0, u);
  return view.right * float(u[0]) + view.up * float(u[1]) + view.forward * float(u[2]);
}

const Q3Scene* Q3Things::with_own_shots(const ThingsFrame& f, const Q3Scene& scene) {
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  gun_shift_ = gun_shift_of(f);
  const Vec3f eye = {f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]};
  if (f.fx->held != nullptr && !f.fx->held->classic && f.fx->held->shots) {
    // The modern look with r_viewmodel_shots: from the end of the weapon as drawn; another game's
    // weapon in the slot (no flash tag read) from the place under the eye the bolts leave.
    const Vec3f under = eye + view.forward * kOwnMuzzle[0] + view.right * kOwnMuzzle[1] +
                        view.up * kOwnMuzzle[2] + gun_shift_;
    own_shots_muzzle(own_shots_, f.fx->held->draw, tip_drawn_ ? tip_ : under);
    own_shots_toward(own_shots_, eye, view.forward);
  } else {
    // r_viewmodel_shots 0 in the modern look: drawn where the game has them.
    const bool moved = f.fx->held != nullptr && (f.fx->held->classic || f.fx->held->shots);
    own_shots_begin(own_shots_, moved ? gun_shift_ : Vec3f{0, 0, 0}, eye, view.forward);
  }
  if (!own_shots_.on && f.fx->launches.empty()) return &scene;
  int32_t own = -1;  // the viewer's client
  for (const Q3SceneFigure& fig : scene.figures)
    if (fig.own) own = fig.client;
  moved_ = scene;  // its lists' room kept from frame to frame
  for (Q3SceneShot& shot : moved_.shots)
    if (!shot.hook) shot.origin = own_shot_at(own_shots_, shot.entity, shot.origin);
  for (Q3SceneEffect& e : moved_.effects)
    if (e.kind == Q3EffectKind::rail && own >= 0 && e.owner == own)
      e.at = e.at + own_line_shift(own_shots_, e.born_ms, e.at);
  own_shots_end(own_shots_);
  // A rocket leaving the tube is drawn where its flame is.
  for (const FxFrame::Launch& l : f.fx->launches)
    for (Q3SceneShot& shot : moved_.shots)
      if (shot.entity == l.entity && !shot.hook) shot.origin = shot.origin + l.by;
  return &moved_;
}

}  // namespace detail::q3_things

std::unique_ptr<WorldThings> make_q3_lent_things(const ThingsRead& read) {
  ThingsRead lent = read;
  lent.lent = true;
  return make_q3_things(lent);
}

std::unique_ptr<WorldThings> make_q3_things(const ThingsRead& read) {
  if (read.files == nullptr || read.scene == nullptr || read.book == nullptr ||
      read.pictures == nullptr || read.map == nullptr) {
    return nullptr;
  }
  auto things = std::make_unique<Q3Things>();
  if (!things->read(read)) return nullptr;
  return things;
}

Q3ItemClock q3_item_clock(int32_t time_ms, int32_t entity) {
  Q3ItemClock c;
  // Each entity bobs at a rate a little its own, so a row of items does not rise as one.
  const double rate = 0.005 + double(entity) * 0.00001;
  c.lift = float(4.0 + ge::core::libm::cos(double(time_ms + 1000) * rate) * 4.0);
  c.turn = float(double(time_ms & 2047) * 360.0 / 2048.0);
  c.turn_fast = float(time_ms & 1023) * 360.0f / 1024.0f;
  c.ring = -c.turn_fast;
  return c;
}

float q3_barrel_angle(Q3BarrelSpin& spin, int32_t now_ms, bool held) {
  constexpr float kTurn = 0.9f;     // degrees a millisecond while the trigger is held
  constexpr float kCoastMs = 1000;  // and how long it runs down after
  const auto since = float(now_ms - spin.since_ms);
  float angle = spin.from;
  if (spin.turning) {
    angle += since * kTurn;
  } else {
    // Running down: the mean of the full rate and what is left of the coast.
    const float run = std::min(since, kCoastMs);
    angle += run * 0.5f * (kTurn + (kCoastMs - run) / kCoastMs);
  }
  if (spin.turning != held) {
    spin.since_ms = now_ms;
    spin.from = one_turn(angle);
    spin.turning = held;
  }
  return angle;
}

void q3_shot_axes(const float flight[3], float degrees, float axis[3][3]) {
  const double length = std::sqrt(double(flight[0]) * flight[0] + double(flight[1]) * flight[1] +
                                  double(flight[2]) * flight[2]);
  float along[3] = {0, 0, 1};
  if (length > 0) {
    for (int k = 0; k < 3; ++k) along[k] = float(double(flight[k]) / length);
  }
  // A side to start from: the map's axis the flight leans on least, with the flight's share of
  // it taken out.
  int least = 0;
  float lean = 1;
  for (int k = 0; k < 3; ++k) {
    if (std::fabs(along[k]) < lean) {
      lean = std::fabs(along[k]);
      least = k;
    }
  }
  float side[3];
  for (int k = 0; k < 3; ++k) side[k] = (k == least ? 1.0f : 0.0f) - along[least] * along[k];
  const double side_length =
      std::sqrt(double(side[0]) * side[0] + double(side[1]) * side[1] + double(side[2]) * side[2]);
  if (side_length > 0) {
    for (float& s : side) s = float(double(s) / side_length);
  }
  const float across[3] = {along[1] * side[2] - along[2] * side[1],
                           along[2] * side[0] - along[0] * side[2],
                           along[0] * side[1] - along[1] * side[0]};
  const auto c = float(ge::core::libm::cos(double(degrees) * kRadians));
  const auto s = float(ge::core::libm::sin(double(degrees) * kRadians));
  for (int k = 0; k < 3; ++k) {
    axis[0][k] = along[k];
    axis[1][k] = side[k] * c + across[k] * s;
  }
  axis[2][0] = along[1] * axis[1][2] - along[2] * axis[1][1];
  axis[2][1] = along[2] * axis[1][0] - along[0] * axis[1][2];
  axis[2][2] = along[0] * axis[1][1] - along[1] * axis[1][0];
}

}  // namespace shooters_edge::client
