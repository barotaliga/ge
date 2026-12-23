// Quake III Arena's things in the classic picture (q3_things.hpp): the rail's glow, a body gone
// limp, the frame drawn, and the item clock, barrel spin and shot axes the pictures share.
//
// ge:summary Quake III's scene as the classic picture's meshes and lights: the frame, the limp
// ge:summary bodies
// ge:keywords q3 q3-things make_q3_things ragdoll begin-limp item-clock barrel-spin
// ge:keywords r_gore begin-gore
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/q3/client/q3_things.hpp"

#include "shooters_edge/client/death_view.hpp"
#include "shooters_edge/q3/client/q3_things_internal.hpp"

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

namespace detail::q3_things {

constexpr double kUnitM = 0.025;       // a map unit, m
constexpr int32_t kLimpStartMs = 200;  // a death seen this soon after it began falls limp

// The map's units and axes (z up) to the world's metres (y up), and back.
ge::core::Vec3 world_of(float x, float y, float z) {
  return {double(x) * kUnitM, double(z) * kUnitM, double(y) * kUnitM};
}

}  // namespace detail::q3_things

namespace detail::q3_things {

void Q3Things::begin_limp(const ThingsFrame& f, const Q3Scene& scene) {
  limp_on_ = f.picture != nullptr && f.picture->ce.ragdolls;
  if (!limp_on_) {
    if (!ragdolls_.bodies.empty()) clear_ragdolls(ragdolls_);
    return;
  }
  const double t = double(scene.time_ms) / 1000;
  if (t < ragdolls_.t) clear_ragdolls(ragdolls_);  // the clock went back: a demo sought
  begin_ragdolls(ragdolls_, t);
  if (tracer_map_ != f.map || tracer_ == nullptr) {
    clear_ragdolls(ragdolls_);
    tracer_ = std::make_unique<ge::brush::BrushTracer>(*f.map);
    tracer_map_ = f.map;
  }
  // An explosion pushes the bodies near it, a corpse already lying too.
  std::erase_if(blows_, [t](const LimpBlow& b) { return b.t > t || t - b.t > kBlowKeepS; });
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.kind != Q3EffectKind::burst || !e.ball || !e.fresh) continue;
    const ge::core::Vec3 at = world_of(e.at.x, e.at.y, e.at.z);
    const double p[3] = {at.x, at.y, at.z};
    blows_.push_back(blast_blow(p, t));
  }
  limp_world_.hull = nullptr;
  limp_world_.brushes = tracer_.get();
  limp_world_.brush_mask = uint32_t(gc::kQ3MaskDeadSolid);
  limp_world_.blows = blows_;
  limp_world_.gravity_m = kGravityUnits * kUnitM;
}

// A burst this near where a player last stood (units) is his (v_deathcam's head).
constexpr float kHeadBurstReach = 64;

bool Q3Things::head_of(int entity, ThingsHead& out) const {
  const int32_t e = entity > 0 ? entity : own_entity_;
  if (e <= 0) return false;
  RagdollHead bone;
  if (ragdoll_head(ragdolls_, e, bone)) {
    out.body = true;
    out.eye[0] = bone.eye.x, out.eye[1] = bone.eye.y, out.eye[2] = bone.eye.z;
    out.centre[0] = bone.centre.x, out.centre[1] = bone.centre.y, out.centre[2] = bone.centre.z;
    out.turn[0] = bone.turn.x, out.turn[1] = bone.turn.y, out.turn[2] = bone.turn.z;
    out.turn[3] = bone.turn.w;
    return true;
  }
  // Burst: the skull of the burst where he last stood.
  const auto seen = memory_.find(e);
  if (seen == memory_.end()) return false;
  ge::shooter::Vec3f at{}, angles{};
  bool spun = false;
  if (!effects_.skull_near(seen->second.at, kHeadBurstReach, at, angles, spun)) return false;
  out.piece = true;
  out.spun = spun;
  for (int k = 0; k < 3; ++k) out.at[k] = at[k], out.angles[k] = angles[k];
  return true;
}

// A figure that has started to die: its three parts' vertices as the animation stands them, fallen
// limp (`limp_positions_`, `limp_directions_` in the map's units). False: drawn as animated.
bool Q3Things::limp_pose(const Q3Scene& scene, const Q3SceneFigure& fig, const Figure& look,
                         const gc::Q3FigurePose& pose, const Remembered& memory) {
  const int32_t anim = fig.pose.legs_anim & ~gc::kQ3AnimToggle;
  const bool dying = anim >= gc::kQ3AnimDeath1 && anim <= gc::kQ3AnimDead3;
  const bool falling =
      anim == gc::kQ3AnimDeath1 || anim == gc::kQ3AnimDeath2 || anim == gc::kQ3AnimDeath3;
  LimpPoints in;
  in.entity = fig.entity;
  in.key = uint32_t(&look - figures_.data());
  in.step = !dying                                                                   ? 0
            : falling && scene.time_ms - memory.figure.legs.clip_from < kLimpStartMs ? 1
                                                                                     : 3;
  if (in.step == 0 && !ragdoll_falling(ragdolls_, fig.entity)) return false;
  const std::array<float, 3> origin{fig.origin.x, fig.origin.y, fig.origin.z};
  ca::q3_figure_points(look.files, pose, origin, limp_points_, limp_tris_, limp_scratch_);
  const size_t n = limp_points_.size() / 3;
  limp_in_.resize(n);
  for (size_t v = 0; v < n; ++v) {
    limp_in_[v] = world_of(limp_points_[v * 3], limp_points_[v * 3 + 1], limp_points_[v * 3 + 2]);
  }
  in.shape = &ge::ragdoll::biped();
  in.verts = limp_in_;
  in.tris = limp_tris_;
  in.origin = world_of(origin[0], origin[1], origin[2]);
  in.up = {0, 1, 0};
  const std::array<float, 3>& ahead = pose.legs[0];
  in.forward = ge::detail::normalized(world_of(ahead[0], ahead[1], 0));
  in.has_velocity = true;  // the game's own speed of it, the killing blow's push in it
  in.velocity = world_of(fig.pose.velocity[0], fig.pose.velocity[1], fig.pose.velocity[2]);
  if (!ragdoll_points(ragdolls_, limp_world_, in, double(scene.time_ms) / 1000, limp_out_,
                      limp_normals_)) {
    return false;
  }
  limp_positions_.resize(n * 3);
  limp_directions_.resize(n * 3);
  for (size_t v = 0; v < n; ++v) {
    const ge::core::Vec3& p = limp_out_[v];
    const ge::core::Vec3& d = limp_normals_[v];
    limp_positions_[v * 3] = float(p.x / kUnitM);
    limp_positions_[v * 3 + 1] = float(p.z / kUnitM);
    limp_positions_[v * 3 + 2] = float(p.y / kUnitM);
    limp_directions_[v * 3] = float(d.x);
    limp_directions_[v * 3 + 1] = float(d.z);
    limp_directions_[v * 3 + 2] = float(d.y);
  }
  return true;
}

void Q3Things::note_alive(const Q3SceneFigure& fig, const Figure& look,
                          const gc::Q3FigurePose& pose) {
  if (!gore_on_) return;
  Alive& a = alive_[fig.entity];
  a.key = uint32_t(&look - figures_.data());
  a.pose = pose;
  a.origin = fig.origin;
  a.velocity = {fig.pose.velocity[0], fig.pose.velocity[1], fig.pose.velocity[2]};
  a.seen_ms = now_ms_;
}

// r_gore: each body the game bursts this frame (its gibs) torn from its own figure where the
// blow struck: a limp body lying there, else the figure last drawn standing there (a gib kill
// tears it from that pose). Its burst then throws its blood and none of the game's pieces.
void Q3Things::begin_gore(const ThingsFrame& f, const Q3Scene& scene) {
  gore_on_ = limp_on_ &&
             ge::classic::look::look_of(*f.picture) == ge::classic::look::Look::modern &&
             f.picture->ragdoll_gibs && f.picture->gore;
  if (!gore_on_) {
    if (f.picture && f.picture->gore) alive_.clear();
    return;
  }
  constexpr double kLyingM = 3;      // a burst this near a limp body's middle is that body's
  constexpr float kStoodUnits = 48;  // a burst this near where a figure stood is that figure's
  const double t = double(scene.time_ms) / 1000;
  std::erase_if(alive_, [&](const auto& a) {
    return a.second.seen_ms > now_ms_ || now_ms_ - a.second.seen_ms > 1000;
  });
  for (const Q3SceneEffect& e : scene.effects) {
    if (e.kind != Q3EffectKind::gibs || !e.fresh) continue;
    const ge::core::Vec3 at = world_of(e.at.x, e.at.y, e.at.z);
    // A limp body of a figure lying there.
    size_t body = ragdolls_.bodies.size();
    double best = kLyingM;
    for (size_t i = 0; i < ragdolls_.bodies.size(); ++i) {
      const Ragdoll& b = ragdolls_.bodies[i];
      if (b.gore || b.mesh != nullptr || b.body.points == 0) continue;
      ge::core::Vec3 mid{0, 0, 0};
      for (int32_t k = 0; k < b.body.points; ++k) {
        mid.x += b.body.at[size_t(k)].x, mid.y += b.body.at[size_t(k)].y;
        mid.z += b.body.at[size_t(k)].z;
      }
      const double n = double(b.body.points);
      const double d =
          ge::core::hypot(ge::core::hypot(mid.x / n - at.x, mid.y / n - at.y), mid.z / n - at.z);
      if (d < best) best = d, body = i;
    }
    gc::Q3FigurePose pose;
    uint32_t key = body < ragdolls_.bodies.size() ? ragdolls_.bodies[body].model : ~0u;
    if (body == ragdolls_.bodies.size()) {
      // Else the figure last drawn standing there, laid limp in that pose this moment.
      auto near = alive_.end();
      for (auto a = alive_.begin(); a != alive_.end(); ++a)
        if (a->second.seen_ms >= before_ms_ &&
            ge::shooter::length(a->second.origin - e.at) < kStoodUnits)
          near = a;
      if (near == alive_.end() || near->second.key >= figures_.size()) continue;
      const Alive& was = near->second;
      const Figure& look = figures_[was.key];
      const std::array<float, 3> origin{was.origin.x, was.origin.y, was.origin.z};
      ca::q3_figure_points(look.files, was.pose, origin, limp_points_, limp_tris_, limp_scratch_);
      const size_t n = limp_points_.size() / 3;
      limp_in_.resize(n);
      for (size_t v = 0; v < n; ++v)
        limp_in_[v] =
            world_of(limp_points_[v * 3], limp_points_[v * 3 + 1], limp_points_[v * 3 + 2]);
      LimpPoints in;
      in.entity = near->first;
      in.key = was.key;
      in.step = 1;
      in.shape = &ge::ragdoll::biped();
      in.verts = limp_in_;
      in.tris = limp_tris_;
      in.origin = world_of(origin[0], origin[1], origin[2]);
      const std::array<float, 3>& ahead = was.pose.legs[0];
      in.forward = ge::detail::normalized(world_of(ahead[0], ahead[1], 0));
      in.has_velocity = true;
      in.velocity = world_of(was.velocity[0], was.velocity[1], was.velocity[2]);
      if (!ragdoll_points(ragdolls_, limp_world_, in, t, limp_out_, limp_normals_)) continue;
      const auto made = std::find_if(ragdolls_.bodies.begin(), ragdolls_.bodies.end(),
                                     [&](const Ragdoll& b) { return b.entity == near->first; });
      if (made == ragdolls_.bodies.end()) continue;
      body = size_t(made - ragdolls_.bodies.begin());
      key = was.key;
      pose = was.pose;
      alive_.erase(near);
    }
    if (key >= figures_.size()) continue;
    // The look's triangles, the same in every pose.
    std::vector<uint32_t>& tris = gore_tris_[key];
    if (tris.empty()) {
      ca::q3_figure_points(figures_[key].files, pose, {0, 0, 0}, limp_points_, tris, limp_scratch_);
    }
    const LimpBlow blow = q3_burst_blow(scene, e.at, t);
    if (tear_points(ragdolls_, body, tris, blow, blow.damage, t)) effects_.torn(e.at);
  }
}

ThingsDrawn Q3Things::frame(const ThingsFrame& f) {
  list_.clear();
  lights_.clear();
  casters_.clear();
  thing_casters_.clear();
  touches_.clear();
  strikes_.clear();
  cast_.clear();
  stood_in_ = false;
  own_muzzle_ = {};
  tip_ = tip_now_;
  tip_drawn_ = tip_drawn_now_;
  tip_drawn_now_ = false;
  const Q3Scene* scene = f.fx != nullptr ? f.fx->q3 : nullptr;
  if (scene == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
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
  collect_lights(*scene, order_);
  list_.lights = lights_;
  // Under r_fog_areas the fog brushes are the frame's area fog: no figure lays its own.
  if (f.picture != nullptr && f.picture->ce.fog_areas && !f.classic)
    list_.fogs = {};
  else
    list_.fogs = f.map->fogs;
  // cg_shadows 2: every figure, item and piece casts, but for what the parts below leave out.
  list_.casts = f.picture != nullptr && f.picture->q3fx.shadows == 2;
  eyes_.eye = ba::eye_of(*f.eye);
  eyes_.fov_y = f.eye->fov_y;
  eyes_.through = f.through;
  effects_.begin(*scene);
  begin_limp(f, *scene);
  begin_gore(f, *scene);
  for (const size_t at : order_) {
    if (at < figures) {
      add_figure(f, *scene, scene->figures[at]);
    } else if (at < figures + items) {
      add_item(f, *scene, scene->items[at - figures]);
    } else {
      add_shot(f, *scene, scene->shots[at - figures - items]);
    }
  }
  warp_arrivals(f);
  char_burning(f);
  add_returning(f, *scene);
  for (const Q3SceneProp& prop : scene->props) add_prop(f, prop);
  bases_.add(f, *scene, eyes_, list_, room_);
  looks_.add_blasts(f, *scene, eyes_, list_, room_);
  add_wounds(*scene);
  add_gore(f);
  // What the frame's events left, after everything that stands in it.
  effects_.add(f, *scene, eyes_, list_, room_);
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
  return {list_.placed(), lights_, casters_, touches_, strikes_, list_.casts};
}

const Q3Scene* Q3Things::with_own_shots(const ThingsFrame& f, const Q3Scene& scene) {
  const ge::shooter::ViewAxes view =
      ge::shooter::angle_vectors({f.eye->pitch, f.eye->yaw, f.eye->roll});
  double u[3] = {0, 0, 0};
  if (f.fx->held != nullptr) view::gun_shift_units(*f.fx->held, 1.0, u);
  gun_shift_ = view.right * float(u[0]) + view.up * float(u[1]) + view.forward * float(u[2]);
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
  if (!own_shots_.on) return &scene;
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
  return &moved_;
}

}  // namespace detail::q3_things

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
