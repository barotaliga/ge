// ge:summary Shooter's Edge's first-person hand: the switch, the kick, the flash, the cvars
// ge:keywords shooters-edge viewmodel step_hand held_row add_view_cvars switch flash
// ge:keywords pick_take axe-swing takes breathe r_viewmodel_idle
// ge:skill render shooter
// ge:test tests/shooters_edge_view_test.cpp
#include "shooters_edge/view/hand.hpp"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>

#include "core/math.hpp"

namespace shooters_edge::view {

namespace con = ge::console;

// A frame stepped on by a shot is held this many of the clip's frame times waiting for the next
// shot before the weapon goes back to rest (the classic weapon falls back a frame after the last).
constexpr double kShotFrameHold = 1.5;

void add_gun_commands(con::Console& con, ViewSettings& out,
                      std::span<const std::string_view> held) {
  con.add_command("gun_next", "gun_next: the held weapon's next frame shown (a developer's look)",
                  [&out](con::Console& c, const con::Args&) {
                    out.gun_frame++;
                    c.print("frame " + std::to_string(out.gun_frame));
                  });
  con.add_command("gun_prev",
                  "gun_prev: the held weapon's frame before shown; at 0 the game's own again",
                  [&out](con::Console& c, const con::Args&) {
                    out.gun_frame = std::max(0, out.gun_frame - 1);
                    c.print("frame " + std::to_string(out.gun_frame));
                  });
  con.add_command("gun_model",
                  "gun_model <name>: the weapon models/<name>/tris.md2 shown in hand; no name: "
                  "the game's own again",
                  [&out, held](con::Console&, const con::Args& a) {
                    out.gun_model = -1;
                    if (a.size() != 2) return;
                    const std::string path = "models/" + a[1] + "/tris.md2";
                    for (size_t i = 0; i < held.size(); i++)
                      if (held[i] == path) out.gun_model = static_cast<int>(i);
                  });
}

void add_view_cvars(con::Cvars& c, ViewSettings& out) {
  con::CvarLayer shell(c, "shell");  // the shell's own (client/cvar_layers.hpp's layers)
  c.bind({.name = "r_viewmodel",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether the held weapon is drawn.",
          .kind = con::CvarKind::boolean,
          .values = "0: not drawn; 1: drawn (the default)"},
         &out.draw);
  c.bind({.name = "r_viewmodel_fov",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "The held weapon's own lens, in degrees vertical; when set it wins over a "
                  "game's own (Quake II's cl_gunfov).",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 150,
          .values = "0: the view's (the default); 1..150: that many degrees"},
         &out.fov_deg);
  const std::string_view names[3] = {"cl_gunx", "cl_guny", "cl_gunz"};
  // A game's own offset in its units (r_viewmodel_offset, cl_gun_x/y/z) adds to these.
  const std::string_view helps[3] = {
      "How far the held weapon is moved right, in metres; a game's own offset adds to it.",
      "How far the held weapon is moved up, in metres; a game's own offset adds to it.",
      "How far the held weapon is moved forward, in metres; a game's own offset adds to it."};
  const std::string_view values[3] = {"-0.5..0.5: that far, negative to the left (0 the default)",
                                      "-0.5..0.5: that far, negative down (0 the default)",
                                      "-0.5..0.5: that far, negative back (0 the default)"};
  for (int k = 0; k < 3; ++k)
    c.bind({.name = names[k],
            .fallback = "0",
            .flags = con::kArchive,
            .help = helps[k],
            .min = -0.5,
            .max = 0.5,
            .values = values[k]},
           &out.gun_m[k]);
  c.bind({.name = "r_viewmodel_sway",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "How much the held weapon sways, swings with your stride and breathes, a share "
                  "of the game's.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 2,
          .values = "0: still; 0..2: that share (1 the default)"},
         &out.sway);
  c.bind({.name = "r_viewmodel_idle",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "How much the held weapon breathes at rest, a share of the game's.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 3,
          .values = "0: still; 0..3: that share (1 the default)"},
         &out.idle);
  c.bind({.name = "r_viewmodel_idle_rate",
          .fallback = "15",
          .flags = con::kArchive,
          .help = "The held weapon's breaths a minute at rest, which a run quickens.",
          .kind = con::CvarKind::number,
          .min = 4,
          .max = 40,
          .values = "4..40: that many (15 the default)"},
         &out.idle_rate);
  c.bind({.name = "r_viewmodel_idle_exertion",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "How much a run quickens and deepens the held weapon's breathing after it, a "
                  "share of the game's.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 3,
          .values = "0: not at all; 0..3: that share (1 the default)"},
         &out.idle_exertion);
  c.bind(
      {.name = "r_viewmodel_center",
       .fallback = "1",
       .flags = con::kArchive,
       .help =
           "Whether the weapon is held in the middle under the crosshair, the classic arena way.",
       .kind = con::CvarKind::boolean,
       .values = "0: to the right; 1: in the middle (the default)"},
      &out.centre);
  c.bind({.name = "r_viewmodel_hands",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether the hands and arms holding the weapon are drawn.",
          .kind = con::CvarKind::boolean,
          .values = "0: the weapon alone; 1: hands and arms (the default)"},
         &out.hands);
  c.bind({.name = "r_viewmodel_switch",
          .fallback = "0.2",
          .flags = con::kArchive,
          .help = "The seconds a weapon change takes, the old one down and the new one up.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 2,
          .values = "0: at once; 0..2: that many seconds (0.2 the default)"},
         &out.switch_s);
  c.bind({.name = "r_viewmodel_switch_fire",
          .fallback = "4",
          .flags = con::kArchive,
          .help = "How many times faster a shot during a weapon change raises the new weapon.",
          .kind = con::CvarKind::number,
          .min = 1,
          .max = 20,
          .values = "1: no faster; 1..20: that many times (4 the default)"},
         &out.switch_fire);
}

namespace {

// The breath's cvars on a row: its depth, tip and wander by the sway's share and the idle's, its
// rate the player's, the run's mark on it by the exertion's share.
void breathe(vm::PlaceRow& r, const vm::PlaceRow& base, const ViewSettings& s) {
  const double k = s.sway * s.idle;
  r.breath_m = base.breath_m * k;
  r.breath_pitch = base.breath_pitch * k;
  r.breath_wander_m = base.breath_wander_m * k;
  r.breath_hz = s.idle_rate / 60.0;
  r.exert_rate = base.exert_rate * s.idle_exertion;
  r.exert_depth = base.exert_depth * s.idle_exertion;
}

}  // namespace

int gun_side(const ViewSettings& s) {
  switch (s.gun) {
    case 1:
      return s.hand == 1 ? -1 : s.hand == 2 ? 0 : 1;
    case 2:
      return 1;
    case 3:
      return -1;
    default:
      return 0;  // 0 and -1: none
  }
}

void game_offset_m(const ViewSettings& s, double out[3]) {
  double text[3] = {0, 0, 0};
  const char* at = s.offset_text.c_str();
  for (double& v : text) {
    char* end = nullptr;
    v = std::strtod(at, &end);
    if (end == at) break;  // no number left: the rest stay 0
    at = end;
  }
  out[0] = (text[0] + s.gun_units[0]) * s.unit_m;
  out[1] = (-text[1] + s.gun_units[2]) * s.unit_m;
  out[2] = (text[2] + s.gun_units[1]) * s.unit_m;
}

namespace {

// The games' own settings over a row: the offset they add, the depth, and Quake II's lens when
// ours is unset.
void game_settings(vm::PlaceRow& r, const ViewSettings& s) {
  double add[3];
  game_offset_m(s, add);
  for (int k = 0; k < 3; ++k) r.offset_m[k] += add[k];
  r.depth = 0.5 + std::clamp(s.size, 0.0, 1.0) / 2;
  if (s.fov_deg <= 0 && s.gun_fov_h > 0)
    r.fov_y = ge::camera::fov_y_of(std::max(s.gun_fov_h, 30.0) * ge::core::kPi / 180, 4.0 / 3.0);
}

}  // namespace

vm::PlaceRow held_row(const WeaponLook& look, const ViewSettings& s, const vm::PlaceRow& base) {
  vm::PlaceRow r = base;
  for (int k = 0; k < 3; ++k) r.offset_m[k] = look.offset_m[k] + s.gun_m[k];
  if (s.centre && !look.upright) {  // a melee weapon swings from the right either way
    r.offset_m[0] = s.gun_m[0];
    r.offset_m[1] += kCentreRiseM;
    r.offset_m[2] -= kCentreNearM;
  }
  r.fov_y = s.fov_deg * ge::core::kPi / 180;
  r.sway_max = base.sway_max * s.sway;
  r.sway_shift = base.sway_shift * s.sway;
  r.bob_side = base.bob_side * s.sway;
  breathe(r, base, s);
  game_settings(r, s);
  return r;
}

vm::PlaceRow eye_row(const ViewSettings& s) {
  vm::PlaceRow r = vm::classic_row();
  const vm::PlaceRow base = r;
  for (int k = 0; k < 3; ++k) r.offset_m[k] = s.gun_m[k];
  r.lower_m = kEyeLowerM;
  r.lower_pitch = kEyeLowerPitch;
  r.fov_y = s.fov_deg * ge::core::kPi / 180;
  r.sway_max = base.sway_max * s.sway;
  r.sway_shift = base.sway_shift * s.sway;
  r.bob_side = base.bob_side * s.sway;
  breathe(r, base, s);
  game_settings(r, s);
  return r;
}

namespace {

// The `fire` take a shot plays: the one whose frames hold `fire_frame` (the game's word), else one
// at random with even odds; 0 for a model with one take.
int pick_take(Hand& hand, const vm::HeldModel& m, int fire_frame) {
  const int n = vm::count_held_clips(m, "fire");
  if (n < 2) return 0;
  for (int k = 0; k < n && fire_frame > 0; ++k) {
    const vm::HeldClip& c = m.clips[static_cast<size_t>(vm::find_held_clip(m, "fire", k))];
    if (fire_frame >= c.first && fire_frame < c.first + c.count) return k;
  }
  const int k = static_cast<int>(ge::core::next(hand.takes) * n);
  return k < n ? k : n - 1;
}

}  // namespace

HandFrame step_hand(Hand& hand, const HandInput& in, const ViewSettings& s,
                    std::span<const vm::HeldModel> models, const ge::camera::Pose& view, double dt,
                    double motion) {
  if (hand.fresh) {
    hand.held = hand.wanted = in.weapon;
    hand.fresh = false;
  }
  hand.wanted = in.weapon;
  const Weapon before = hand.held;
  if (in.fired && !in.dead && (hand.held != hand.wanted || hand.place.lowered > 0)) {
    // The simulation fires the new weapon at once: the old one is gone, and the new one is rushed
    // up from low in the picture (or from where it is, already on its way up), firing as it comes.
    if (hand.held != hand.wanted && s.switch_s > 0)
      hand.place.lowered = ge::core::num::max(hand.place.lowered, kRushFrom);
    hand.held = hand.wanted;
    hand.rushed = true;
  }
  // Down at the bottom of a switch, or a switch at once: the new weapon goes into the hand.
  if (hand.held != hand.wanted && (hand.place.lowered >= 1.0 || s.switch_s <= 0))
    hand.held = hand.wanted;
  if (hand.held != before) {  // a new weapon comes up at rest
    hand.fire_t = -1;
    hand.shot_frame = -1;
    hand.barrel = -1;
    hand.settle_t = -1;
  }

  const WeaponLook& look =
      in.q2 ? q2_weapon_look(static_cast<int>(hand.held)) : weapon_look(hand.held);
  vm::PlaceRow row = hand.at_eye ? eye_row(s) : held_row(look, s);
  if (in.game_sway) row.sway_max = row.sway_shift = row.bob_side = 0;  // the game's sway alone
  const bool down = hand.held != hand.wanted || in.dead;
  if (in.dead)
    row.switch_s = kDeathLowerS;  // the death's slower sink
  else if (down)
    row.switch_s = s.switch_s * kSwitchDownShare;
  else
    row.switch_s = s.switch_s * (1 - kSwitchDownShare) /
                   (hand.rushed ? ge::core::num::max(s.switch_fire, 1.0) : 1.0);
  if (row.switch_s <= 0) hand.place.lowered = down ? 1.0 : 0.0;  // at once: no frame between
  vm::PlaceInput pin = in.place;
  // The stride's bob moves a weapon authored at the eye (the classic push forward); the built
  // set's own row keeps its grip still until its bob is tuned against the stride.
  if (!hand.at_eye) pin.bob_m = 0;
  pin.lowered = down ? 1.0 : 0.0;
  pin.shot = in.fired ? look.kick : 0.0;
  HandFrame f;
  f.weapon = hand.held;
  f.placement = vm::frame_viewmodel(row, pin, hand.place, dt, motion);
  if (hand.place.lowered <= 0 || down) hand.rushed = false;
  f.switching = hand.held != hand.wanted || hand.place.lowered > 0;
  f.rushed = hand.rushed;
  f.lowered = hand.place.lowered;
  const int side = gun_side(s);
  f.placement.mirror = side < 0;
  f.drawn = s.draw && side != 0 && hand.place.lowered < 1.0;
  f.opacity = static_cast<float>(std::clamp(s.alpha, 0.0, 1.0));  // r_viewmodel_alpha
  f.hands = s.hands;
  f.fired = in.fired;

  // The fire clip from its start on a shot, held at its end once played; or, for a clip stepped a
  // frame a shot, the next frame round on each shot, held until the next one, the shot leaving
  // from the barrel that frame fires (`barrel_of_frame`), and back at rest a frame's time after
  // the last shot. The barrel is picked before the flash is placed, so both stand on it.
  if (static_cast<size_t>(hand.held) < models.size()) {
    const vm::HeldModel& m = models[static_cast<size_t>(hand.held)];
    f.frame_a = f.frame_b = m.rest;  // at rest unless a shot's frames say otherwise
    const int clip = vm::find_held_clip(m, "fire");
    const vm::HeldClip* c = clip >= 0 ? &m.clips[static_cast<size_t>(clip)] : nullptr;
    if (c != nullptr && c->frame_a_shot && c->count > 0) {
      if (in.fired) {
        // Drawn from the frame the last shot turned to, or from where it settles back to rest
        // (the rest frame itself once settled).
        hand.shot_from = hand.fire_t >= 0 && hand.shot_frame >= 0 ? c->first + hand.shot_frame
                         : hand.settle_t >= 0                     ? hand.settle_from
                                                                  : m.rest;
        hand.settle_t = -1;
        hand.shot_frame = (hand.shot_frame + 1) % c->count;
        hand.fire_t = 0;
        hand.barrel = vm::barrel_of_frame(m, c->first + hand.shot_frame);
      }
      if (hand.fire_t >= 0 && hand.shot_frame >= 0) {
        // The shot's frame (its barrel fires), turned to from the last over a frame's time, then
        // held; shown at once without the blend.
        f.frame_a = f.frame_b = c->first + hand.shot_frame;
        const double turned = hand.fire_t * c->fps;
        if (s.lerp && turned < 1 && hand.shot_from != f.frame_b) {
          f.frame_a = hand.shot_from;
          f.frame_t = turned;
        }
        hand.fire_t += dt;
        if (hand.fire_t * c->fps > kShotFrameHold) {
          hand.settle_from = c->first + hand.shot_frame;
          hand.settle_t = s.lerp ? 0 : -1;
          hand.fire_t = -1;
          hand.shot_frame = -1;
        }
      }
    } else {
      hand.barrel = -1;
      if (in.fired && c != nullptr) {
        hand.fire_t = 0;
        hand.take = pick_take(hand, m, in.fire_frame);
      }
      const int played = c != nullptr ? vm::find_held_clip(m, "fire", hand.take) : -1;
      const vm::HeldClip* p = played >= 0 ? &m.clips[static_cast<size_t>(played)] : c;
      if (hand.fire_t >= 0 && p != nullptr) {
        vm::held_clip_frames(m, played >= 0 ? played : clip, hand.fire_t, false, f.frame_a,
                             f.frame_b, f.frame_t);
        hand.fire_t += dt;
        if (hand.fire_t * p->fps > p->count - 1) {
          hand.settle_from = p->first + p->count - 1;
          hand.settle_t = s.lerp ? 0 : -1;
          hand.fire_t = -1;
        }
      }
    }
    // Back to rest over a frame's time from the frame the clip ended on.
    if (hand.fire_t < 0 && hand.settle_t >= 0) {
      const double fps = c != nullptr ? c->fps : 10.0;
      if (hand.settle_t * fps < 1 && hand.settle_from != m.rest) {
        f.frame_a = hand.settle_from;
        f.frame_b = m.rest;
        f.frame_t = hand.settle_t * fps;
        hand.settle_t += dt;
      } else {
        hand.settle_t = -1;
      }
    }
  }

  if (in.fired && look.flash_s > 0) hand.flash_left = look.flash_s;
  if (hand.flash_left > 0 && look.flash_s > 0 && static_cast<size_t>(hand.held) < models.size()) {
    const vm::HeldModel& m = models[static_cast<size_t>(hand.held)];
    float tip[3];
    vm::muzzle_at(m, 0, 0, 0, tip, hand.barrel);
    vm::held_to_world(f.placement, row.fov_y, view, tip, f.flash.position);
    if (f.placement.mirror) vm::mirror_world_point(view, f.flash.position);
    for (int k = 0; k < 3; ++k) f.flash.colour[k] = look.flash_rgb[k];
    f.flash.intensity = static_cast<float>(
        look.flash_intensity * ge::core::clamp(hand.flash_left / look.flash_s, 0.0, 1.0));
    f.flash.range_m = look.flash_range_m;
    f.flash.radius_m = 0.2f;
    f.flashing = true;
  }
  hand.flash_left = hand.flash_left > dt ? hand.flash_left - dt : 0;

  if (static_cast<size_t>(hand.held) < models.size()) {
    vm::muzzle_to_world(models[static_cast<size_t>(hand.held)], f.frame_a, f.frame_b, f.frame_t,
                        f.placement, row.fov_y, view, f.muzzle_at, f.muzzle_dir, f.muzzle_up,
                        hand.barrel);
    f.arc = vm::arc_to_world(models[static_cast<size_t>(hand.held)], f.frame_a, f.frame_b,
                             f.frame_t, f.placement, row.fov_y, view, f.arc_from, f.arc_to);
    // A gun drawn on the left fires from where it is seen.
    if (f.placement.mirror) {
      for (double* p : {f.muzzle_at, f.arc_from, f.arc_to}) vm::mirror_world_point(view, p);
      vm::mirror_world_dir(view, f.muzzle_dir);
      vm::mirror_world_dir(view, f.muzzle_up);
    }
  }
  return f;
}

}  // namespace shooters_edge::view
