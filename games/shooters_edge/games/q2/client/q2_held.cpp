// Quake II's hand on the shared held weapon: q2_held.hpp.
//
// ge:summary Quake II's hand: its rules' or a game library's weapon and frame, a recording's gun
// ge:keywords q2 held-weapon hand q2_frame step_native_held
// ge:skill shooter render
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/games/q2/client/q2_held.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string_view>

#include "bsp/map.hpp"
#include "shooters_edge/client/remix/remix.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/games/q2/server/q2_lent_arms.hpp"
#include "shooters_edge/games/q2/server/q2_native.hpp"
#include "shooters_edge/games/q2/server/q2_quake_arms.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::client {

namespace {

// The frame of a held model of `count` frames Quake II's hand on `frame` of weapon `w` shows.
// Quake II's own model has every frame its hand runs through. Another game's (classic remix's
// `sv_wear`) has a rest frame and its firing frames after it: the hand's firing frames are spread
// over those, and every other frame (raising, idling, lowering) is the rest. A lent weapon's
// (`lent`) are its own fire run's. Quake's comes as the frame of its own model.
int q2_frame(int w, int frame, int count, const server::SqLent* lent) {
  if (server::sq_quake_weapon(w)) return frame >= 0 && frame < count ? frame : 0;
  const server::SqWeaponRow& row = server::kSqWeapons[size_t(w)];
  if (count > row.last_deactivate) return frame >= 0 && frame < count ? frame : 0;
  const server::SqLentArm* own = server::sq_lent_arm(lent, w);
  const int firing = own != nullptr ? own->run : row.last_fire - row.last_activate;
  const int step = frame - row.last_activate;
  if (count < 2 || firing <= 0 || step <= 0 || step > firing) return 0;
  return 1 + (frame - row.last_activate - 1) * (count - 1) / firing;
}

// The plasma beam drawn with its coils lit: the held set's last row, where the files have it.
void lit_beam(bool lit, std::span<const ge::viewmodel::HeldModel> models, view::HandFrame& f) {
  constexpr auto kLitRow = static_cast<size_t>(server::kSqWeaponCount);
  if (lit && static_cast<int>(f.weapon) == static_cast<int>(server::SqWeapon::plasma_beam) &&
      models.size() > kLitRow)
    f.lit = static_cast<int>(kLitRow);
}

// Quake II's hand: the weapon its rules hold and the frame its hand is on (activate, fire, idle,
// deactivate, all the model's own), drawn from the last over the time its frames last; the hand's
// place (look, stride, sinking at death) as any game's; a shot (its kick, light and fire) each
// time it steps onto a frame that fires.
view::HandFrame step_q2_held(const server::Q2Server& sq, const PlayerState& p, const ViewState& v,
                             HeldState& s, const view::ViewSettings& settings,
                             std::span<const ge::viewmodel::HeldModel> models, double t,
                             double dt) {
  const server::SqHand& hand = sq.players[0].hand;
  view::HandInput in;
  const int w = hand.weapon;
  in.weapon = static_cast<view::Weapon>(w);
  in.q2 = true;
  in.quake = server::sq_quake_weapon(w);  // held where Quake holds it
  in.dead = p.dead;
  in.air = v.breathing.air;  // the breath held under water, as the head's
  // A shot each time the hand passes a frame that fires since the last step. The server fires a
  // frame and steps past it at once, so a gun that fires on its first frame (the shotguns, the
  // blaster) is never seen on it: the step that starts firing counts from the first fire frame,
  // and a held-fire gun's loop back to the start of its range is a shot too.
  const bool firing = hand.state == server::SqHandState::firing;
  if (w >= 0 && w < server::kSqWeaponCount && firing && !p.dead) {
    const server::SqWeaponRow& row = server::kSqWeapons[static_cast<size_t>(w)];
    const bool began = !s.q2_firing || w != s.q2_weapon;
    int from = hand.frame;  // the frames passed since the last step: from..hand.frame
    if (began)
      from = row.last_activate + 1;
    else if (hand.frame > s.q2_frame)
      from = s.q2_frame + 1;
    else if (hand.frame == s.q2_frame)
      from = hand.frame + 1;  // none
    in.fired = std::max(from, row.fire_from) <= std::min(hand.frame, row.fire_to);
    if (server::sq_lent_arm(sq.lent, w) != nullptr)
      in.fired = server::sq_lent_shots_seen(*sq.lent, w, began ? -1 : s.q2_frame, hand.frame) > 0;
  }
  s.q2_frame = hand.frame;
  s.q2_firing = firing;
  s.q2_weapon = w;
  if (in.fired) ++s.shots;
  hold_hook(s, in.fired, t, in);
  ge::shooter::Vec3f sway_angles = sq.players[0].seen.gun_angles;
  ge::shooter::Vec3f sway_offset = sq.players[0].seen.gun_offset;
  sway_between(s.sway, sway_angles, sway_offset, t, settings.lerp);
  // v_stride_gun: the rules left their stride's sway out (PlayerState::own_walk), the stride's
  // added in its place.
  if ((p.own_walk & 2) != 0) {
    const std::array<float, 3> a =
        stride_gun_angles(v.stride, v.stride_clock, p.velocity, p.dead, t, v.motion);
    sway_angles = sway_angles + ge::shooter::Vec3f{a[0], a[1], a[2]};
  }
  q2_gun_sway(sway_angles, sway_offset, p.v_angle, in);
  in.place.look_yaw = v.pose.yaw;
  in.place.look_pitch = v.pose.pitch;
  const double vx = p.velocity.x, vy = p.velocity.y;
  in.place.ground_speed = std::sqrt(vx * vx + vy * vy) * ge::bsp::kUnitM;
  in.place.grounded = p.on_ground;
  if (p.on_ground && in.place.ground_speed > kWalking) s.stride_s += dt;
  in.place.stride_s = s.stride_s;
  view::HandFrame f = view::step_hand(s.hand, in, settings, models, v.pose, dt);
  const auto held = static_cast<size_t>(f.weapon);
  // One of ours in the place plays its own fire (own_held.hpp).
  if (held < models.size() && static_cast<int>(held) == w && !s.hand.is_ours(f.weapon)) {
    const int shown = server::sq_quake_weapon(w) ? server::quake_view_frame(sq, sq.players[0])
                                                 : static_cast<int>(hand.frame);
    int wf = q2_frame(w, shown, static_cast<int>(models[held].frames.size()), sq.lent);
    if (s.recorded_weapon != w) s.recorded = FrameTrack{};
    s.recorded_weapon = w;
    int from = -1;
    float g = 1;
    track_frame(s.recorded, wf, t, from, g, kFrameSpan);
    f.frame_b = wf;
    f.frame_a = settings.lerp && from >= 0 ? from : wf;
    f.frame_t = settings.lerp && from >= 0 ? g : 0;
    view::aim_hand(s.hand, settings, models, v.pose, f);  // the muzzle on these frames
  }
  lit_beam(firing, models, f);
  return f;
}

// A hosted game library's hand: the weapon whose view model it names (Quake II's set, by the
// Quake II's names, read from the mod's folder first) on the frame it names. The library's frames
// carry its own firing; the hand adds no kick or flash of its own.
view::HandFrame step_native_held(const server::NativeQ2& ns, const PlayerState& p,
                                 const ViewState& v, HeldState& s,
                                 const view::ViewSettings& settings,
                                 std::span<const ge::viewmodel::HeldModel> models, double t,
                                 double dt) {
  const auto& nb = ns.world.clients[0].numbers;
  const auto row = static_cast<size_t>(nb.weapon_model);
  const std::string_view name =
      row < ns.world.models.size() ? std::string_view(ns.world.models[row]) : std::string_view();
  const int w = server::sq_weapon_of_model(name);
  const int frame = static_cast<int>(nb.weapon_frame);
  view::HandInput in;
  in.weapon = static_cast<view::Weapon>(settings.gun_model >= 0 ? settings.gun_model
                                        : w < 0                 ? 0
                                                                : w);
  in.q2 = true;
  in.dead = p.dead || w < 0;
  hold_hook(s, false, t, in);  // the library's own shots are its frames' alone
  in.air = v.breathing.air;    // the breath held under water, as the head's
  in.place.look_yaw = v.pose.yaw;
  in.place.look_pitch = v.pose.pitch;
  const double vx = p.velocity.x, vy = p.velocity.y;
  in.place.ground_speed = std::sqrt(vx * vx + vy * vy) * ge::bsp::kUnitM;
  in.place.grounded = p.on_ground;
  if (p.on_ground && in.place.ground_speed > kWalking) s.stride_s += dt;
  in.place.stride_s = s.stride_s;
  view::HandFrame f = view::step_hand(s.hand, in, settings, models, v.pose, dt);
  const auto held = static_cast<size_t>(f.weapon);
  if (w >= 0 && held < models.size() && static_cast<int>(held) == w) {
    const int count = static_cast<int>(models[held].frames.size());
    const int drawn = whole_drawn(models[held], s.whole, frame, t);
    const int wf = drawn >= 0 && drawn < count ? drawn : 0;
    if (s.recorded_weapon != w) s.recorded = FrameTrack{};
    int from = -1;
    float g = 1;
    track_frame(s.recorded, wf, t, from, g, kFrameSpan);
    f.frame_b = wf;
    f.frame_a = settings.lerp && from >= 0 ? from : wf;
    f.frame_t = settings.lerp && from >= 0 ? g : 0;
    view::aim_hand(s.hand, settings, models, v.pose, f);  // the muzzle on these frames
  }
  s.recorded_weapon = w;
  gun_look(settings, models, f);
  lit_beam(name == server::kSqBeamLit, models, f);
  return f;
}

}  // namespace

bool q2_held(const Listen& l, const PlayerState& p, const ViewState& v, HeldState& s,
             const view::ViewSettings& settings, std::span<const ge::viewmodel::HeldModel> models,
             double t, double dt, view::HandFrame& out) {
  if (l.rules == nullptr) return false;
  if (const server::Q2Server* sq = server::q2_of(*l.rules)) {
    out = step_q2_held(*sq, p, v, s, settings, models, t, dt);
    return true;
  }
  if (const server::NativeQ2* ns = server::native_q2_of(*l.rules)) {
    out = step_native_held(*ns, p, v, s, settings, models, t, dt);
    return true;
  }
  return false;
}

int q2_demo_weapon(const DemoState& s) {
  const int gun = s.stats[kStatWeapon];  // the view model's index among the level's models
  if (gun <= 0 || static_cast<size_t>(gun) >= s.models.size()) return 0;
  return std::max(0, server::sq_weapon_of_model(s.models[static_cast<size_t>(gun)]));
}

void q2_demo_lit(const DemoState& s, std::span<const ge::viewmodel::HeldModel> models,
                 view::HandFrame& f) {
  const int gun = s.stats[kStatWeapon];
  const bool known = gun > 0 && static_cast<size_t>(gun) < s.models.size();
  lit_beam(known && s.models[static_cast<size_t>(gun)] == server::kSqBeamLit, models, f);
}

int q2_demo_frame(const DemoState& s, int w, int frame, int count) {
  const RemixSettings told = remix_told(s.serverinfo);
  if (told.items.empty() || w < 0 || w >= server::kSqWeaponCount) return frame;
  return q2_frame(w, frame, count, server::sq_lent(told.items));
}

bool q2_demo_fires(int w, int before, int now) {
  if (w < 0 || w >= server::kSqWeaponCount || now == before) return false;
  const server::SqWeaponRow& row = server::kSqWeapons[static_cast<size_t>(w)];
  if (now <= row.last_activate || now > row.last_fire) return false;
  // Onto the fire frames from outside them, or back to an earlier one: the shot begins at the
  // first of them.
  const bool inside = before > row.last_activate && before < now;
  const int from = inside ? before + 1 : row.last_activate + 1;
  return std::max(from, row.fire_from) <= std::min(now, row.fire_to);
}

}  // namespace shooters_edge::client
