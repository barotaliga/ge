// The guns' spent cases each frame (world_fx.hpp's step_cases and held_cases, shells.hpp).
//
// ge:summary The frame's spent cases: the shooters' shots found, thrown, flown once and heard
// ge:keywords shells spent-case step_cases held_cases fly_cases case-sound landing r_shells
// ge:skill shooter enhance
// ge:test tests/shooters_edge_shells_test.cpp
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/survey.hpp"
#include "detail/mesh.hpp"
#include "detail/receivers.hpp"
#include "detail/surfaces.hpp"
#include "render/casing.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/classic/content/struck.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/effects/shells.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

namespace {

namespace gd = ge::detail;

void put(const ge::camera::Vec3& v, double out[3]) {
  out[0] = v.x;
  out[1] = v.y;
  out[2] = v.z;
}

// The texture classes of the map's textures, once a map.
void class_textures(Cases& c, const ge::bsp::Map* map) {
  if (map == c.map) return;
  c.map = map;
  c.thrown.clear();
  c.clinks.clear();
  c.about.clear();
  c.texture_class.clear();
  if (map == nullptr) return;
  for (const ge::bsp::Texture& t : map->textures)
    c.texture_class.push_back(static_cast<uint8_t>(ge::classic::content::struck_surface(*map, t)));
}

// A gun's point from a shooter's origin and yaw (map units: ahead, up) and its way, engine.
void gun_of(const sh::Vec3f& origin, float yaw_deg, float ahead_u, float up_u, double at[3],
            double fwd[3]) {
  const double yaw = yaw_deg * ge::core::kPi / 180;
  const sh::Vec3f gun = {origin.x + float(std::cos(yaw) * ahead_u),
                         origin.y + float(std::sin(yaw) * ahead_u), origin.z + up_u};
  put(engine_point(gun), at);
  const ge::camera::Vec3 f = engine_point({float(std::cos(yaw)), float(std::sin(yaw)), 0});
  const ge::camera::Vec3 o = engine_point({0, 0, 0});
  fwd[0] = f.x - o.x;
  fwd[1] = f.y - o.y;
  fwd[2] = f.z - o.z;
  const double n = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
  for (int k = 0; k < 3; ++k) fwd[k] /= n;
}

// The marks' receivers met by a case: the first face on its way, told with its texture.
struct CaseWorld {
  const MarkFaces* faces = nullptr;
  gd::ReceiverScratch* scratch = nullptr;
};
bool case_meets(void* world, const double from[3], const double to[3],
                ge::render::CasingTouch& touch) {
  const auto& w = *static_cast<const CaseWorld*>(world);
  if (w.faces == nullptr) return false;
  const double way[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
  const double far = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
  if (far < 1e-9) return false;
  const gd::Hit hit = gd::raycast(w.faces->receivers, {from[0], from[1], from[2]},
                                  {way[0] / far, way[1] / far, way[2] / far}, far, *w.scratch);
  if (!hit.hit) return false;
  const gd::Vec3 n = gd::normal_of(w.faces->mesh, hit.tri);
  touch.at[0] = hit.at.x, touch.at[1] = hit.at.y, touch.at[2] = hit.at.z;
  touch.normal[0] = n.x, touch.normal[1] = n.y, touch.normal[2] = n.z;
  touch.face = w.faces->mesh.tag[hit.tri];
  return true;
}

// The surface a case landed on, by its texture; what is not known lands as stone.
gd::SurfaceClass landed_on(const Cases& c, uint32_t texture) {
  if (texture >= c.texture_class.size()) return gd::SurfaceClass::stone;
  const auto on = static_cast<gd::SurfaceClass>(c.texture_class[texture]);
  return on == gd::SurfaceClass::unknown || on == gd::SurfaceClass::sky ? gd::SurfaceClass::stone
                                                                        : on;
}

// The cases thrown since the last call flown, each once, to where they come to lie: their records
// for the drawer, their landings owed their sounds.
void fly_cases(FxState& s, double t, FxFrame& out) {
  Cases& c = s.cases;
  std::erase_if(c.about, [t](const FlownCase& f) {
    return t < f.born_s || t > f.born_s + double(f.flight.record.over);
  });
  CaseWorld world{s.receivers.get(), &s.receiver_scratch};
  for (ThrownCase& thrown : c.thrown) {
    ge::render::CasingThrow& go = thrown.flight;
    go.look = ge::render::casing_look(ge::classic::casing_size(thrown.casing).look);
    if (go.look != nullptr) go.scale /= go.look->length_m;
    if (c.map != nullptr) {
      const float u = float(1 / ge::bsp::kUnitM);
      const float p[3] = {float(go.at[0]) * u, float(go.at[2]) * u, float(go.at[1]) * u};
      const ge::bsp::Cell in = ge::bsp::cell_at(*c.map, p);
      go.wet = in == ge::bsp::Cell::water || in == ge::bsp::Cell::slime;
    }
    FlownCase flown;
    flown.flight = ge::render::fly_casing(go, case_meets, &world);
    flown.born_s = go.born_s;
    for (uint32_t i = 0; i < flown.flight.landing_count; ++i) {
      const ge::render::CasingLanding& land = flown.flight.landings[i];
      DueClink d;
      d.due = land.at_s;
      for (int k = 0; k < 3; ++k) d.at[k] = land.at[k];
      d.volume = float(std::clamp(land.speed / 3.0, 0.08, 1.0) * (go.wet ? 0.25 : 1));
      d.name = case_sound_name(thrown.casing, landed_on(c, land.face), int(go.seed % 977u + i));
      c.clinks.push_back(d);
    }
    c.about.push_back(flown);
    out.cases.push_back(flown);
  }
  c.thrown.clear();
}

// The landings whose moment has come, heard.
void hear_cases(Cases& c, double t, FxFrame& out) {
  int heard = 0;
  std::erase_if(c.clinks, [&](const DueClink& d) {
    if (d.due > t + 60) return true;  // a clock run back: another moment's
    if (d.due > t) return false;
    if (heard++ >= kCaseSoundsAFrame) return true;
    DemoSound sound;
    sound.entity = 0;
    sound.channel = 0;
    sound.name = d.name;
    sound.volume = d.volume;
    sound.attenuation = 3;
    sound.origin = {float(d.at[0] / ge::bsp::kUnitM), float(d.at[2] / ge::bsp::kUnitM),
                    float(d.at[1] / ge::bsp::kUnitM)};
    out.sounds.push_back(sound);
    return true;
  });
}

constexpr double kRefireS = 0.2;  // a shooter's flash seen again within this is the same shot
constexpr float kPlayerGunU = 18, kPlayerGunUpU = 16;    // another player's gun from his origin
constexpr float kMonsterGunU = 22, kMonsterGunUpU = 10;  // a Quake monster's
constexpr int kFlashBit = 2;                             // an entity's muzzle-flash effect bit

}  // namespace

// THE FRAME'S CASES (world_fx.hpp): the shooters' new shots, the owed cases thrown and flown, and
// each landing heard at its moment.
void step_cases(const FxScene& l, FxState& s, double t, FxFrame& out) {
  Cases& c = s.cases;
  {
    const PlayerState& me = l.me;
    const ge::camera::Vec3 v = engine_point(me.velocity), o = engine_point({0, 0, 0});
    c.carry[0] = v.x - o.x;
    c.carry[1] = v.y - o.y;
    c.carry[2] = v.z - o.z;
  }
  if (!s.on.shells) {
    c.due.clear();
    c.fired.clear();
    c.effects_seen = l.effects.size();
    c.thrown.clear();
    c.clinks.clear();
    c.about.clear();
    return;
  }
  class_textures(c, l.map ? &l.map->bsp.map : nullptr);
  const double up[3] = {0, 1, 0};
  const double still[3] = {0, 0, 0};
  // A shooter's flash, once a shot.
  const auto fresh = [&](int entity) {
    auto [it, first] = c.fired.try_emplace(entity, t);
    if (first) return true;
    if (t - it->second < kRefireS) return false;
    it->second = t;
    return true;
  };
  if (s.models != nullptr && !l.game_fx->own_cases) {
    for (const Placed& m : out.models) {
      if (m.entity <= 0 || (m.effects & kFlashBit) == 0 || m.modelindex <= 0 ||
          m.modelindex >= static_cast<int>(s.models->kinds.size()))
        continue;
      const ModelKind& k = s.models->kinds[size_t(m.modelindex)];
      const bool player = m.entity <= static_cast<int>(sh::kMaxClients);
      if (player && (m.entity == l.own || !l.flash_bit)) continue;  // the own is the hand's
      const Ejection* e = nullptr;
      if (player && k.player && m.frame >= 0 && m.frame < static_cast<int>(k.frame_names.size()))
        e = q1_player_ejection(k.frame_names[size_t(m.frame)]);
      else if (!player)
        e = q1_monster_ejection(k.path);
      if (e == nullptr || !fresh(m.entity)) continue;
      double at[3], fwd[3], port[3];
      gun_of(m.origin, m.angles.y, player ? kPlayerGunU : kMonsterGunU,
             player ? kPlayerGunUpU : kMonsterGunUpU, at, fwd);
      case_port(*e, at, fwd, up, port);
      owe_cases(c, *e, port, fwd, up, false, t);
    }
  }
  // Quake II's flashes (another player's, a monster's): at the gun's point the flash names.
  if (l.effects.size() < c.effects_seen) c.effects_seen = 0;  // a new map
  for (; c.effects_seen < l.effects.size(); c.effects_seen++) {
    const Effect& e = l.effects[c.effects_seen];
    if (e.flash < 0) continue;
    const Ejection* ej = l.game_fx->flash_case != nullptr
                             ? l.game_fx->flash_case(e.flash, e.flash_monster)
                             : flash_ejection(e.flash, e.flash_monster);
    if (ej == nullptr) continue;
    double at[3], fwd[3], port[3];
    put(engine_point(e.at), at);
    const ge::camera::Vec3 to = engine_point(e.end);
    fwd[0] = to.x - at[0];
    fwd[1] = to.y - at[1];
    fwd[2] = to.z - at[2];
    const double n = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1] + fwd[2] * fwd[2]);
    if (n < 1e-9) continue;
    for (double& v : fwd) v /= n;
    case_port(*ej, at, fwd, up, port);
    owe_cases(c, *ej, port, fwd, up, false, t);
  }
  // The owed cases due (the held gun's are thrown by held_cases, from the hand as it is then).
  for (const DueCase& d : c.due)
    if (!d.held && d.due <= t) throw_case(c, *d.e, d.port, d.fwd, d.up, still, t);
  std::erase_if(c.due, [&](const DueCase& d) { return !d.held && d.due <= t; });
  fly_cases(s, t, out);
  hear_cases(c, t, out);
}

void held_cases(FxState& s, const HeldFire& f, const view::HandFrame& hand, double t,
                FxFrame& out) {
  Cases& c = s.cases;
  if (!s.on.shells) {
    std::erase_if(c.due, [](const DueCase& d) { return d.held; });
    return;
  }
  const auto w = static_cast<size_t>(hand.weapon);
  if (hand.fired && hand.drawn && w < f.ejects.size() && f.ejects[w] != nullptr)
    owe_cases(c, *f.ejects[w], hand.muzzle_at, hand.muzzle_dir, hand.muzzle_up, true, t);
  for (const DueCase& d : c.due) {
    if (!d.held || d.due > t) continue;
    double port[3];
    case_port(*d.e, hand.muzzle_at, hand.muzzle_dir, hand.muzzle_up, port);
    throw_case(c, *d.e, port, hand.muzzle_dir, hand.muzzle_up, c.carry, t);
  }
  std::erase_if(c.due, [&](const DueCase& d) { return d.held && d.due <= t; });
  if (!c.thrown.empty()) fly_cases(s, t, out);
}

void hear_fx(FxFrame& fx, std::vector<DemoSound>& into, std::size_t most) {
  for (const DemoSound& d : fx.sounds)
    if (into.size() < most) into.push_back(d);
  fx.sounds.clear();
}

void hand_fx(FxState& s, HeldFire& f, const view::HandFrame& hand, bool lit, double now_s, double t,
             FxFrame& fx, std::vector<DemoSound>* heard, std::size_t most, std::string_view model) {
  if (hand.flashing && lit) {
    shooters_edge::effects::Light flash = shooters_edge::effects::muzzle_light(hand.flash.position);
    if (float rgb[3]; shot_colour(model, rgb))
      for (int k = 0; k < 3; ++k) flash.colour[k] *= rgb[k];
    fx.lights.push_back(flash);
  }
  fire_held(f, hand, s.on.muzzles, now_s, fx);
  // The muzzle as drawn, for his next frame's own shots (own_shots.hpp).
  own_shots_muzzle(s.own_shots, hand.drawn && hand.lowered < 1, hand.muzzle_at);
  own_shots_barrels(s.own_shots, hand.pair ? hand.barrels_at : nullptr);
  fx.hand_tip_drawn = s.own_shots.has_muzzle;
  fx.hand_tip = s.own_shots.muzzle;
  s.gun_end = {s.own_shots.has_muzzle, s.own_shots.muzzle, s.own_shots.has_muzzle};
  lay_own_cable_again(s, fx.models);  // from this frame's gun, however far it swung since the last
  barrel_wisp(s, hand.drawn && hand.lowered < 1, hand.flashing, hand.muzzle_at, t, fx);
  held_cases(s, f, hand, t, fx);
  if (heard != nullptr) hear_fx(fx, *heard, most);
}

ge::render::MuzzlePose carry_muzzle(OwnHandFire& h, const ThingsMuzzle& muzzle,
                                    const ge::camera::Pose& eye) {
  if (muzzle.held) {  // drawn for the eye of a frame ago: held in that eye's frame
    double at[3];
    ge::bsp::to_engine(muzzle.at, at);
    const float dir[3] = {muzzle.dir[0], muzzle.dir[2], muzzle.dir[1]};  // a direction: no scale
    const float up[3] = {muzzle.up[0], muzzle.up[2], muzzle.up[1]};
    const ge::camera::Pose& then = h.drawn ? h.drew_with : eye;
    ge::viewmodel::world_to_view(then, at, h.at);
    ge::viewmodel::world_to_view_dir(then, dir, h.dir);
    ge::viewmodel::world_to_view_dir(then, up, h.up);
  }
  h.drew_with = eye;
  h.drawn = true;
  ge::render::MuzzlePose pose;
  ge::viewmodel::view_to_world(eye, h.at, pose.at);
  const float* along[2] = {h.dir, h.up};
  double* to[2] = {pose.dir, pose.up};
  for (int n = 0; n < 2; ++n) {
    const float tip[3] = {h.at[0] + along[n][0], h.at[1] + along[n][1], h.at[2] + along[n][2]};
    double end[3];
    ge::viewmodel::view_to_world(eye, tip, end);
    for (int k = 0; k < 3; ++k) to[n][k] = end[k] - pose.at[k];
  }
  return pose;
}

void own_muzzle_fx(OwnHandFire& h, const FxModule& game, const ThingsMuzzle& muzzle,
                   const ge::render::FrameView& view, FxState& s, FxFrame& out) {
  // The window's own hand told its end for this frame's eye (hand_fx). A weapon the game draws is
  // told of a frame late: brought up to this eye, or a man flown at his hook leaves the cable
  // behind.
  if (muzzle.end_drawn && !std::exchange(s.gun_end.by_hand, false))
    s.gun_end = {true, moved_with_eye({muzzle.end[0], muzzle.end[1], muzzle.end[2]},
                                      s.muzzle_eye_was, s.muzzle_eye)};
  if (h.game != &game) {  // another game loaded: its own guns' looks
    h = {};
    h.game = &game;
    if (std::string why;
        !game.own_hand_fires.empty() && !load_held_fire(h.fire, &why, game.own_hand_fires)) {
      h.fire.looks.clear();  // a row that does not read: no fire, the game's own flash stays off
    }
  }
  if (h.fire.looks.empty()) return;
  ge::camera::Pose eye;
  eye.eye = {view.eye[0], view.eye[1], view.eye[2]};
  eye.yaw = view.heading;
  eye.pitch = view.pitch;
  eye.roll = view.roll;
  eye.fov_y = view.fov_y;
  // A shot seen young (a gun fires at most every tenth of a second): one seen older than that is
  // a shot already gone when the muzzle came into view, so it throws nothing.
  constexpr int32_t kNewShotMs = 100;
  const bool fresh = muzzle.held && muzzle.shot != 0 && muzzle.shot != h.last_shot &&
                     muzzle.fired_ms >= 0 && muzzle.fired_ms < kNewShotMs;
  if (muzzle.held && muzzle.shot != 0) h.last_shot = muzzle.shot;
  const ge::render::MuzzlePose pose = carry_muzzle(h, muzzle, eye);
  own_shots_muzzle(s.own_shots, muzzle.held, pose.at);  // his next lines' (own_shots.hpp)
  barrel_wisp(s, muzzle.held, fresh, pose.at, view.time_s, out);
  const auto w = static_cast<size_t>(muzzle.weapon);
  const ge::render::MuzzleLook* look =
      s.on.muzzles && muzzle.held && w < h.fire.looks.size() ? &h.fire.looks[w] : nullptr;
  effects::step_muzzle(h.fire.shots, look, fresh, pose, view.time_s, &out.births, &out.puffs,
                       &out.flames);
}

}  // namespace shooters_edge::client
