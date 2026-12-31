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
#include <vector>

#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/quat.hpp"
#include "shooters_edge/view/held_run.hpp"

namespace shooters_edge::view {

namespace con = ge::console;

// A frame stepped on by a shot is held this many of the clip's frame times waiting for the next
// shot before the weapon goes back to rest (the classic weapon falls back a frame after the last).
constexpr double kShotFrameHold = 1.5;
// A man running (320 units a second), m/s.
constexpr double kRunMps = 8;

void add_gun_commands(con::Console& con, ViewSettings& out,
                      std::span<const std::string_view> held) {
  con.add_command("gun_next",
                  "gun_next: Shows the held weapon's next frame, to look at its animation.",
                  [&out](con::Console& c, const con::Args&) {
                    out.gun_frame++;
                    c.print("frame " + std::to_string(out.gun_frame));
                  });
  con.set_command_related("gun_next", "gun_prev gun_model");
  con.add_command("gun_prev",
                  "gun_prev: Shows the held weapon's frame before; at 0, the game's own again.",
                  [&out](con::Console& c, const con::Args&) {
                    out.gun_frame = std::max(0, out.gun_frame - 1);
                    c.print("frame " + std::to_string(out.gun_frame));
                  });
  con.set_command_related("gun_prev", "gun_next gun_model");
  con.add_command(
      "gun_model",
      "gun_model <name>: Shows that weapon model in your hand; with no name, the game's own again.",
      [&out, held](con::Console&, const con::Args& a) {
        out.gun_model = -1;
        if (a.size() != 2) return;
        const std::string path = "models/" + a[1] + "/tris.md2";
        for (size_t i = 0; i < held.size(); i++)
          if (held[i] == path) out.gun_model = static_cast<int>(i);
      });
  con.set_command_related("gun_model", "gun_next gun_prev");
}

void add_view_cvars(con::Cvars& c, ViewSettings& out) {
  con::CvarLayer shell(c, "shell");  // the shell's own (client/window/cvar_layers.hpp's layers)
  c.bind({.name = "r_viewmodel",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether you see the weapon in your hands.",
          .kind = con::CvarKind::boolean,
          .values = "0: hidden, for a clear view of the room; 1: drawn (the default)",
          .related = "r_viewmodel_fov r_viewmodel_x r_viewmodel_y r_viewmodel_z"},
         &out.draw);
  c.bind({.name = "r_viewmodel_fov",
          .fallback = "95",
          .flags = con::kArchive,
          .help = "How wide a lens the weapon in your hands is drawn through, in degrees across "
                  "a 4:3 screen as fov is. A narrower lens draws the weapon bigger, a wider one "
                  "smaller and further off; the room around you does not change.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 170,
          .values = "0: the same lens as your view, fov; 1..170: that many degrees across (95 the "
                    "default)",
          .related = "fov r_viewmodel r_viewmodel_x r_viewmodel_y r_viewmodel_z"},
         &out.fov_deg);
  // The weapon's place in game units, every game's: Quake II's cl_gun_x/y/z and QuakeWorld's
  // r_viewmodel_offset are their spellings of these (client/window/cvar_layers.cpp).
  const std::string_view names[3] = {"r_viewmodel_x", "r_viewmodel_y", "r_viewmodel_z"};
  const std::string_view helps[3] = {"How far the held weapon is moved right, in game units.",
                                     "How far the held weapon is moved up, in game units.",
                                     "How far the held weapon is moved forward, in game units."};
  const std::string_view values[3] = {
      "-20..20: that many units, negative to the left (0 the default)",
      "-20..20: that many units, negative down (0 the default)",
      "-20..20: that many units, negative back (0 the default)"};
  for (int k = 0; k < 3; ++k)
    c.bind({.name = names[k],
            .fallback = "0",
            .flags = con::kArchive,
            .help = helps[k],
            .min = -20,
            .max = 20,
            .values = values[k]},
           &out.gun_units[k]);
  c.bind({.name = "r_viewmodel_sway",
          .fallback = "0",
          .flags = con::kArchive,
          .help = "How much the held weapon sways and swings with your stride, a share of the "
                  "game's, in either look: Quake's push with the stride, Quake II's lag behind a "
                  "turn, Quake III Arena's swing and drift. The modern look's breath too.",
          .kind = con::CvarKind::number,
          .min = 0,
          .max = 2,
          .values = "0: still (the default); 0..2: that share, 1 as the game moves it"},
         &out.sway);
  c.bind(
      {.name = "r_viewmodel_idle",
       .fallback = "1",
       .flags = con::kArchive,
       .help = "How much the held weapon moves at rest, a share of the game's: the modern "
               "look's breath, and in either look Quake III Arena's drift (both only as "
               "r_viewmodel_sway lets them); at 0 Quake II's weapons stop fidgeting at rest too.",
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
  c.bind({.name = "r_viewmodel_center",
          .fallback = "1",
          .flags = con::kArchive,
          .help =
              "Where the weapon is held: in the middle under the crosshair, the classic arena way, "
              "or to one side.",
          .kind = con::CvarKind::integer,
          .min = -1,
          .max = 1,
          .values = "-1: to the left; 0: to the right; 1: in the middle (the default)"},
         &out.centre);
  c.bind({.name = "r_viewmodel_hands",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether the hands and arms holding the weapon are drawn.",
          .kind = con::CvarKind::boolean,
          .values = "0: the weapon alone; 1: hands and arms (the default)"},
         &out.hands);
  c.bind({.name = "r_viewmodel_shots",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether your own rockets, grenades, nails and bolts are drawn leaving the "
                  "barrel of the weapon in your hands, easing onto their true path a few steps "
                  "out. Only the look: where they fly and what they hit do not change.",
          .kind = con::CvarKind::boolean,
          .values = "0: drawn where the game fires them, near your eye; 1: from the barrel (the "
                    "default)",
          .related = "r_viewmodel r_viewmodel_x r_viewmodel_y r_viewmodel_z vid_classic"},
         &out.shots);
  c.bind({.name = "r_viewmodel_cloak",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Whether the weapon in your hands turns to clear glass while nobody can see "
                  "you: Quake's ring, Quake III's invisibility. It flickers before the power "
                  "runs out.",
          .kind = con::CvarKind::boolean,
          .values = "0: solid all the time; 1: glass while you are unseen (the default)",
          .related = "r_viewmodel r_viewmodel_alpha vid_classic"},
         &out.cloak);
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
  c.bind({.name = "r_viewmodel_reload",
          .fallback = "1",
          .flags = con::kArchive,
          .help = "Loads a weapon again to the eye when it has been fired and then held still; a "
                  "shot ends it at once. For weapons made with a reload.",
          .values = "0: never; 1: a moment after the last shot (the default)"},
         &out.reload);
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

double classic_gun_lift(int viewsize) {
  switch (viewsize) {
    case 100:
      return 2;
    case 110:
    case 90:
      return 1;
    case 80:
      return 0.5;
    default:
      return 0;
  }
}

int gun_side(const ViewSettings& s) {
  switch (s.gun) {
    case 1:
      return s.hand == 2 ? 0 : s.hand == 1 || s.centre < 0 ? -1 : 1;
    case 2:
      return 1;
    case 3:
      return -1;
    default:
      return 0;  // 0 and -1: none
  }
}

void gun_offset_m(const ViewSettings& s, double out[3]) {
  for (int k = 0; k < 3; ++k) out[k] = s.gun_units[k] * s.unit_m;
}

namespace {

// The gun's own lens, rad up and down (its angle across at 4:3; 0: the view's).
double gun_fov_y(const ViewSettings& s) {
  return s.fov_deg > 0 ? ge::camera::fov_y_of(s.fov_deg * ge::core::kPi / 180, 4.0 / 3.0) : 0.0;
}

}  // namespace

double gun_lens_k(const ViewSettings& s, double view_fov_y) {
  const double gun = gun_fov_y(s);
  if (!(gun > 0) || !(view_fov_y > 0)) return 1.0;
  return ge::core::libm::tan(view_fov_y * 0.5) / ge::core::libm::tan(gun * 0.5);
}

void gun_shift_units(const ViewSettings& s, double lens_k, double out[3]) {
  const int side = gun_side(s);
  const bool shown = s.draw && side != 0;
  out[0] = shown ? s.gun_units[0] * lens_k * side : 0.0;
  out[1] = shown ? s.gun_units[1] * lens_k : 0.0;
  out[2] = shown ? s.gun_units[2] : 0.0;
}

double eye_drop(const vm::HeldModel& m, const vm::PlaceRow& row, double fov_y) {
  if (m.frames.empty() || !(fov_y > 0)) return row.lower_m;
  const size_t rest = static_cast<size_t>(std::clamp(m.rest, 0, int(m.frames.size()) - 1));
  const std::vector<float>& pos = m.frames[rest].positions;
  const double below = ge::core::libm::tan(fov_y * 0.5);
  const ge::core::Quat tip = ge::core::from_euler(0, -row.lower_pitch, 0);
  double need = row.lower_m;
  for (size_t i = 0; i + 2 < pos.size(); i += 3) {
    const ge::core::Vec3 v =
        ge::core::rotate(tip, ge::core::Vec3{pos[i], pos[i + 1], pos[i + 2] * row.depth});
    const double y = v.y + row.offset_m[1], z = v.z + row.offset_m[2];
    if (z <= 0) continue;  // behind the eye: never in the picture
    need = std::max(need, y + z * below + kEyeDropMarginM);
  }
  return need;
}

void hold_idle(const vm::HeldModel& m, const ViewSettings& s, HandFrame& f) {
  if (s.idle > 0) return;
  const int clip = vm::find_held_clip(m, "idle", 0);
  if (clip < 0) return;
  const vm::HeldClip& c = m.clips[static_cast<size_t>(clip)];
  for (int* frame : {&f.frame_a, &f.frame_b})
    if (*frame > c.first && *frame < c.first + c.count) *frame = c.first;
}

namespace {

// The lens and Quake's depth over a row.
void lens_and_depth(vm::PlaceRow& r, const ViewSettings& s) {
  r.depth = 0.5 + std::clamp(s.size, 0.0, 1.0) / 2;
  r.fov_y = gun_fov_y(s);
}

}  // namespace

void gun_moved_m(const WeaponLook& look, const ViewSettings& s, double out[3]) {
  gun_offset_m(s, out);
  if (s.centre > 0 && !look.upright && out[1] > 0)
    out[1] = out[1] * kCentreMostRaiseM / (out[1] + kCentreMostRaiseM);
}

vm::PlaceRow held_row(const WeaponLook& look, const ViewSettings& s, const vm::PlaceRow& base) {
  vm::PlaceRow r = base;
  double gun[3];
  gun_moved_m(look, s, gun);
  for (int k = 0; k < 3; ++k) r.offset_m[k] = look.offset_m[k] + gun[k];
  if (s.centre > 0 && !look.upright) {  // a melee weapon swings from the right either way
    r.offset_m[0] = gun[0];
    r.offset_m[1] += kCentreRiseM;
    r.offset_m[2] -= kCentreNearM;
  }
  r.sway_max = base.sway_max * s.sway;
  r.sway_shift = base.sway_shift * s.sway;
  r.bob_side = base.bob_side * s.sway;
  breathe(r, base, s);
  lens_and_depth(r, s);
  return r;
}

vm::PlaceRow eye_row(const ViewSettings& s) {
  vm::PlaceRow r = vm::classic_row();
  const vm::PlaceRow base = r;
  gun_offset_m(s, r.offset_m);
  r.lower_m = kEyeLowerM;
  r.lower_pitch = kEyeLowerPitch;
  r.sway_max = base.sway_max * s.sway;
  r.sway_shift = base.sway_shift * s.sway;
  r.bob_side = base.bob_side * s.sway;
  breathe(r, base, s);
  lens_and_depth(r, s);
  return r;
}

namespace {

// A clip's end goes back to rest over a frame's time, this short at the least.
constexpr double kSettleFps = 20;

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
  const bool throws = in.hook_out && hand.held != hand.wanted;  // the grapple, thrown from any hand
  if (!in.dead && (throws || (in.fired && (hand.held != hand.wanted || hand.place.lowered > 0)))) {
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
    hand.spent = false;
    hand.reload_t = -1;
    hand.hook_out = in.hook_out;
    hand.hook_t = in.hook_out ? kHookThrownS : -1;
  }

  const bool at_eye = !hand.is_ours(hand.held);
  const WeaponLook& look = at_eye && in.q2 ? q2_weapon_look(static_cast<int>(hand.held))
                           : !at_eye && static_cast<size_t>(hand.held) < hand.looks.size()
                               ? *hand.looks[static_cast<size_t>(hand.held)]
                               : weapon_look(hand.held);
  vm::PlaceRow row = at_eye ? eye_row(s) : held_row(look, s);
  // Put away, a weapon at the eye goes all the way out of the picture, the tip of a tall one (the
  // axe) too, so a switch never shows it blink out at the edge.
  if (at_eye && static_cast<size_t>(hand.held) < models.size() &&
      (hand.place.lowered > 0 || hand.held != hand.wanted || in.dead))
    row.lower_m = eye_drop(models[static_cast<size_t>(hand.held)], row,
                           row.fov_y > 0 ? row.fov_y : view.fov_y);
  if (in.game_sway) row.sway_max = row.sway_shift = row.bob_side = 0;  // the game's sway alone
  const double air = std::clamp(in.air, 0.0, 1.0);  // the breath held under water
  row.breath_m *= air;
  row.breath_pitch *= air;
  row.breath_wander_m *= air;
  const bool classic = s.classic && at_eye;
  if (classic) {  // the classic look's motion: the look followed at once, the bob alone on top
    row.sway_max = row.sway_shift = row.bob_side = 0;
    row.breath_m = row.breath_pitch = row.breath_wander_m = 0;
    row.kick_back = row.kick_pitch = 0;
    row.dip_per_mps = 0;
  }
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
  // Wound in along a floor he is dragged, not striding: the swing of a run is the most it gets, or
  // at the reel's pace the gun would swing clear across the picture, off its own chain.
  if (look.name == kGrapple) pin.ground_speed = ge::core::num::min(pin.ground_speed, kRunMps);
  // The game's own sway (Quake II's, v_stride_gun's) and the stride's push on a weapon at the eye
  // are r_viewmodel_sway's share in either look: 1 as the game moves it, 0 (the default) still.
  for (int k = 0; k < 3; ++k) {
    pin.game_turn[k] *= s.sway;
    pin.game_shift_m[k] *= s.sway;
  }
  pin.bob_m *= s.sway;
  // The stride's bob moves a weapon authored at the eye (the classic push forward); the built
  // set's own row keeps its grip still until its bob is tuned against the stride.
  if (!at_eye) pin.bob_m = 0;
  pin.lowered = down ? 1.0 : 0.0;
  pin.shot = in.fired ? look.kick : 0.0;
  if (classic && in.quake) {
    // Quake's lift along the world's up, in the view's up and forward; and the world's roll kept.
    const double lift = s.classic_lift * s.unit_m;
    pin.game_shift_m[1] += lift * ge::core::libm::cos(view.pitch);
    pin.game_shift_m[2] += lift * ge::core::libm::sin(view.pitch);
    pin.game_turn[2] -= view.roll;
  }
  HandFrame f;
  f.weapon = hand.held;
  f.placement = vm::frame_viewmodel(row, pin, hand.place, dt, motion);
  // The player's own place for the gun moves the gun and the hand on it, never the shoulder.
  if (!at_eye) gun_moved_m(look, s, f.placement.moved_m);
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
    if (vm::find_held_clip(m, kCatchClip) >= 0) {
      step_hook(hand, m, in, dt, f);
    } else if (c != nullptr && c->frame_a_shot && c->count > 0) {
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
      if (hand.fire_t >= 0 && c != nullptr) {
        const int run = played >= 0 ? played : clip;
        run_frames(m, run, hand.fire_t, f.frame_a, f.frame_b, f.frame_t);
        hand.fire_t += dt;
        if (hand.fire_t > run_s(m, run)) {
          hand.settle_from = run_end(m, run);
          hand.settle_t = s.lerp ? 0 : -1;
          hand.fire_t = -1;
        }
      }
    }
    // Back to rest over a frame's time from the frame the clip ended on.
    if (hand.fire_t < 0 && hand.settle_t >= 0) {
      const double fps = c != nullptr ? std::min(c->fps, kSettleFps) : 10.0;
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

  if (in.fired) hand.spent = true;
  if (static_cast<size_t>(hand.held) < models.size()) {
    const vm::HeldModel& m = models[static_cast<size_t>(hand.held)];
    const bool may = s.reload && !in.fired && !in.dead && !f.switching;
    if (!in.rules_reload)
      step_reload(hand, m, may, dt, f);
    else if (may && in.reload >= 0)
      show_reload(m, in.reload, f);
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

  aim_hand(hand, s, models, view, f);
  return f;
}

void step_hook(Hand& hand, const vm::HeldModel& m, const HandInput& in, double dt, HandFrame& f) {
  const int thrown = vm::find_held_clip(m, "fire"), caught = vm::find_held_clip(m, kCatchClip);
  if (thrown < 0 || caught < 0) return;
  if (in.hook_out != hand.hook_out) {
    hand.hook_out = in.hook_out;
    hand.hook_t = 0;
  }
  if (hand.hook_t < 0) return;
  run_frames(m, hand.hook_out ? thrown : caught, hand.hook_t, f.frame_a, f.frame_b, f.frame_t);
  if (!hand.hook_out) {
    hand.hook_t += dt;
    if (hand.hook_t > run_s(m, caught)) hand.hook_t = -1;
  } else if (hand.hook_t < kHookThrownS) {
    hand.hook_t += dt;
  } else if (const double step = run_s(m, thrown) - kHookThrownS; step > 0) {
    const double at = hand.hook_t - kHookThrownS + dt * in.hook_runs;
    hand.hook_t = kHookThrownS + at - step * std::floor(at / step);
  }
}

void step_reload(Hand& hand, const vm::HeldModel& m, bool may, double dt, HandFrame& f) {
  const int clip = vm::find_held_clip(m, "reload");
  if (!may || clip < 0 || hand.fire_t >= 0 || hand.settle_t >= 0) {
    hand.reload_t = -1;
    hand.still_t = 0;
    return;
  }
  if (hand.reload_t < 0) {
    hand.still_t += dt;
    if (!hand.spent || hand.still_t < kReloadAfterS) return;
    hand.reload_t = 0;
  }
  run_frames(m, clip, hand.reload_t, f.frame_a, f.frame_b, f.frame_t);
  hand.reload_t += dt;
  if (hand.reload_t > run_s(m, clip)) {  // it ends as it began, at rest
    hand.reload_t = -1;
    hand.still_t = 0;
    hand.spent = false;
  }
}

void show_reload(const vm::HeldModel& m, double share, HandFrame& f) {
  const int clip = vm::find_held_clip(m, "reload");
  if (clip < 0) return;
  run_frames(m, clip, std::clamp(share, 0.0, 1.0) * run_s(m, clip), f.frame_a, f.frame_b,
             f.frame_t);
}

void aim_hand(const Hand& hand, const ViewSettings& s, std::span<const vm::HeldModel> models,
              const ge::camera::Pose& view, HandFrame& f) {
  if (static_cast<size_t>(hand.held) >= models.size()) return;
  const vm::HeldModel& m = models[static_cast<size_t>(hand.held)];
  hold_idle(m, s, f);
  const double fov_y = gun_fov_y(s);
  vm::muzzle_to_world(m, f.frame_a, f.frame_b, f.frame_t, f.placement, fov_y, view, f.muzzle_at,
                      f.muzzle_dir, f.muzzle_up, hand.barrel);
  f.pair = m.barrels.size() == 2;
  for (int b = 0; f.pair && b < 2; ++b) {
    double dir[3], up[3];
    vm::muzzle_to_world(m, f.frame_a, f.frame_b, f.frame_t, f.placement, fov_y, view,
                        f.barrels_at[b], dir, up, b);
    if (f.placement.mirror) vm::mirror_world_point(view, f.barrels_at[b]);
  }
  f.arc = vm::arc_to_world(m, f.frame_a, f.frame_b, f.frame_t, f.placement, fov_y, view, f.arc_from,
                           f.arc_to);
  // A gun drawn on the left fires from where it is seen.
  if (f.placement.mirror) {
    for (double* p : {f.muzzle_at, f.arc_from, f.arc_to}) vm::mirror_world_point(view, p);
    vm::mirror_world_dir(view, f.muzzle_dir);
    vm::mirror_world_dir(view, f.muzzle_up);
  }
}

}  // namespace shooters_edge::view
