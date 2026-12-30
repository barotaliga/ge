// Shooter's Edge's held weapons (games/shooters_edge/view): the set is the eight number keys in
// order, every model loads and mounts muzzle forward (a free one at its stated length, a built one
// round its grip hand), the hand puts a weapon away and raises the next on the game's change (and
// snaps it up on a shot), a shot plays the model's fire clip and comes back to rest (a nailgun
// held firing steps it a frame a shot, each shot from its frame's barrel; an axe of two swings
// plays one a shot, the one the game names or one at random), a shot lights
// the muzzle and fades, the player's cvars move the row, and every built weapon's arms stay inside
// the human ranges at rest and through every clip.
//
// ge:summary Tests for Shooter's Edge's held weapons: the set, the mounts, the switch, the flash
// ge:keywords test shooters-edge viewmodel weapons mount switch flash cvars hand fire-clip built
// ge:keywords arms elbow wrist range-of-motion
// ge:skill render testing
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "assets/gltf.hpp"
#include "assets/pose.hpp"
#include "camera/pose.hpp"
#include "check.hpp"
#include "console/console.hpp"
#include "console/cvar.hpp"
#include "core/math.hpp"
#include "shooters_edge/view/hand.hpp"
#include "shooters_edge/view/held_run.hpp"
#include "shooters_edge/view/weapons.hpp"
#include "viewmodel/arm.hpp"
#include "viewmodel/raster.hpp"

namespace {

namespace se = shooters_edge::view;
namespace vm = ge::viewmodel;

const std::vector<vm::HeldModel>& models() {
  static const std::vector<vm::HeldModel> m = [] {
    std::vector<vm::HeldModel> out;
    std::string error;
    se::load_weapon_models(std::string(GE_SOURCE_DIR) + "/games/shooters_edge/content/models/view",
                           out, &error);
    return out;
  }();
  return m;
}

ge::camera::Pose eye() {
  ge::camera::Pose v;
  v.eye = {0, 1.6, 0};
  v.fov_y = 1.2;
  return v;
}

}  // namespace

TEST(the_set_is_the_number_keys_in_order) {
  CHECK(se::weapon_looks().size() == static_cast<size_t>(se::kWeapons));
  for (int i = 0; i < se::kWeapons; ++i) {
    se::Weapon w;
    CHECK(se::weapon_of_impulse(i + 1, w) && static_cast<int>(w) == i);
    CHECK(se::weapon_look(w).weapon == w);
  }
  se::Weapon w;
  CHECK(!se::weapon_of_impulse(0, w) && !se::weapon_of_impulse(9, w));
  // Only the melee weapon throws no light.
  for (const se::WeaponLook& l : se::weapon_looks())
    CHECK((l.flash_s > 0) == (l.weapon != se::Weapon::melee));
}

TEST(every_weapon_loads_mounted_muzzle_forward) {
  const std::vector<vm::HeldModel>& m = models();
  CHECK(m.size() == static_cast<size_t>(se::kWeapons));
  const std::string dir = std::string(GE_SOURCE_DIR) + "/games/shooters_edge/content/models/view";
  for (size_t i = 0; i < m.size(); ++i) {
    const se::WeaponLook& look = se::weapon_looks()[i];
    vm::HeldModel held, bare;
    std::string error;
    CHECK(se::load_weapon_model(se::weapon_model_path(dir, look), look, held, &error, &bare));
    float lo[3], hi[3];
    vm::held_bounds(bare, lo, hi, 0);
    const bool built = bare.vertex_count() < held.vertex_count();  // it holds itself
    if (built) {
      // Built round its grip hand at kBuiltScale: the hold (the origin) inside the weapon's box,
      // the hands drawn with it but not in its box.
      CHECK(lo[0] < 0 && hi[0] > 0 && lo[1] < 0 && hi[1] > 0 && lo[2] < 0 && hi[2] > 0);
    } else {
      const float along = look.upright ? hi[1] - lo[1] : hi[2] - lo[2];
      CHECK(std::fabs(along - look.length_m) < 1e-3);
    }
    if (look.upright) continue;
    // The grip at the origin: the muzzle ahead of it, the stock behind.
    float tip[3];
    vm::muzzle_at(m[i], 0, 0, 0, tip);
    CHECK(tip[2] > 0.5f * hi[2] && lo[2] < 0);
  }
}

// A gun held higher than its look has it keeps its shoulders where they were: the arms' anchors run
// from 0 at the hand to 1 at the shoulder, the gun has none, and the placement names the move.
TEST(a_gun_moved_by_the_player_leaves_the_shoulders_behind) {
  for (const vm::HeldModel& m : models()) {
    CHECK(m.anchor.size() == m.vertex_count());
    float most = 0;
    bool gun_free = true;
    for (size_t i = 0; i < m.indices.size(); ++i) {
      const float a = m.anchor[m.indices[i]];
      if (m.hand[i / 3] != 0)
        most = std::max(most, a);
      else
        gun_free = gun_free && a == 0;
    }
    CHECK(gun_free && most > 0.8f && most <= 1.0f);
  }
  se::ViewSettings s;
  s.gun_units[1] = 2;
  double moved[3];
  s.centre = 0;
  se::gun_moved_m(se::weapon_look(se::Weapon::shotgun), s, moved);
  CHECK(moved[0] == 0 && moved[1] == 2 * s.unit_m && moved[2] == 0);
  s.centre = 1;
  se::gun_moved_m(se::weapon_look(se::Weapon::shotgun), s, moved);
  CHECK(moved[1] > 0 && moved[1] < se::kCentreMostRaiseM);
}

// A wide lens must not find the upper arm: at rest in every place (centred, right, left) nothing of
// it is in the picture, up to 110 across at 4:3. Seen, it is a piece of sleeve alone in a corner.
TEST(the_upper_arms_stay_out_of_a_wide_view) {
  constexpr double kDeg = ge::core::kPi / 180;
  const std::string dir = std::string(GE_SOURCE_DIR) + "/games/shooters_edge/content/models/view";
  int held = 0;
  for (const auto looks :
       {se::weapon_looks(), se::more_looks(), se::pack_looks(), se::tool_looks()}) {
    for (const se::WeaponLook& look : looks) {
      vm::HeldModel m;
      std::string error;
      CHECK(se::load_weapon_model(se::weapon_model_path(dir, look), look, m, &error));
      std::vector<uint32_t> upper;
      for (size_t t = 0; t + 2 < m.indices.size(); t += 3) {
        const uint32_t* v = &m.indices[t];
        if (m.anchor[v[0]] > 0.9f && m.anchor[v[1]] > 0.9f && m.anchor[v[2]] > 0.9f)
          upper.insert(upper.end(), v, v + 3);
      }
      held += upper.empty() ? 0 : 1;
      m.indices = upper;
      for (const int centre : {1, 0, -1}) {
        se::ViewSettings s;
        s.centre = centre;
        vm::PlaceState state;
        const vm::Placement at = vm::frame_viewmodel(se::held_row(look, s), {}, state, 1.0 / 60);
        for (const double fov : {90.0, 110.0}) {
          const double fov_y = ge::camera::fov_y_of(fov * kDeg, 4.0 / 3.0);
          const double seen = vm::held_coverage(m, at, fov_y, 160, 90);
          if (seen > 0)
            std::printf("%s at centre %d, fov %.0f: its upper arm covers %.4f of the picture\n",
                        std::string(look.name).c_str(), centre, fov, seen);
          CHECK(seen == 0);
        }
      }
    }
  }
  CHECK(held == 29);
}

// The grapple's hook: thrown when his hook is, gone while the reel turns for as long as it is out,
// caught as it comes home.
TEST(the_grapples_hand_follows_the_hook) {
  const std::string dir = std::string(GE_SOURCE_DIR) + "/games/shooters_edge/content/models/view";
  const se::WeaponLook& look = *se::look_named(se::kGrapple);
  vm::HeldModel m;
  std::string error;
  CHECK_MSG(se::load_weapon_model(se::weapon_model_path(dir, look), look, m, &error), error);
  const auto clip = [&](int frame, std::string_view name) {
    const int c = vm::find_held_clip(m, name);
    return c >= 0 && frame >= m.clips[size_t(c)].first && frame <= se::run_end(m, c);
  };
  se::Hand hand;
  se::HandInput in;
  se::HandFrame f;
  const auto run = [&](double s) {
    for (long left = std::lround(s / 0.01); left > 0; --left) {
      f = {};
      se::step_hook(hand, m, in, 0.01, f);
    }
  };
  run(0.1);
  CHECK(hand.hook_t < 0);  // home: its rest
  in.hook_out = true;
  in.hook_runs = 1;
  run(0.05);
  CHECK(clip(f.frame_a, "fire"));
  for (const double way : {1.0, -1.0}) {
    in.hook_runs = way;
    run(3);
    CHECK(clip(f.frame_a, "fire") && hand.hook_t >= se::kHookThrownS - 1e-9);
  }
  in.hook_runs = 0;
  const double held = hand.hook_t;
  run(1);
  CHECK(std::abs(hand.hook_t - held) < 1e-9);
  in.hook_out = false;
  run(0.05);
  CHECK(clip(f.frame_a, se::kCatchClip));
  run(1);
  CHECK(hand.hook_t < 0);
}

// Dragged along a floor by the hook he is faster than any man runs: the gun swings as at a run.
TEST(the_grapple_swings_no_wider_dragged_than_at_a_run) {
  const se::WeaponLook* look = se::look_named(se::kGrapple);
  const std::vector<const se::WeaponLook*> set(1, look);
  const se::ViewSettings s;
  const auto widest = [&](double mps) {
    se::Hand hand;
    hand.looks = set;
    se::HandInput in;
    in.weapon = se::Weapon(0);
    in.place.ground_speed = mps;
    double least = 1e9, most = -1e9;
    for (int i = 0; i < 200; ++i) {
      in.place.stride_s = i * 0.01;
      const se::HandFrame f = se::step_hand(hand, in, s, {}, eye(), 0.01);
      least = std::min(least, f.placement.m[3]);
      most = std::max(most, f.placement.m[3]);
    }
    return most - least;
  };
  const double run = widest(8);
  CHECK(run > 0.01 && widest(4) < run);
  CHECK(widest(20) < run * 1.05);
}

// render/viewmodel.cpp packs every frame's vertices (32 bytes each) in one storage buffer, and a
// device need not bind one over 128 MiB: past that the whole set vanishes from the hand.
TEST(the_sets_frames_fit_one_storage_buffer) {
  size_t bytes = 0;
  for (const vm::HeldModel& m : models())
    for (const vm::HeldFrame& f : m.frames) bytes += f.positions.size() / 3 * se::kPoseVertexBytes;
  CHECK(bytes < size_t{128} << 20);
}

TEST(a_shot_plays_the_fire_clip_and_comes_back_to_rest) {
  const std::vector<vm::HeldModel>& m = models();
  for (const se::WeaponLook& look : se::weapon_looks()) {
    const vm::HeldModel& model = m[static_cast<size_t>(look.weapon)];
    const int clip = vm::find_held_clip(model, "fire");
    if (clip < 0) continue;
    se::Hand hand;
    se::HandInput in;
    in.weapon = look.weapon;
    se::ViewSettings s;
    s.reload = false;  // the reload's own test is below
    const double dt = 1.0 / 60;
    for (int i = 0; i < 20; ++i) se::step_hand(hand, in, s, m, eye(), dt);
    in.fired = true;
    se::HandFrame f = se::step_hand(hand, in, s, m, eye(), dt);
    in.fired = false;
    CHECK(f.frame_a == model.clips[static_cast<size_t>(clip)].first);
    bool moved = false;
    for (int i = 0; i < 120; ++i) {
      f = se::step_hand(hand, in, s, m, eye(), dt);
      moved = moved || f.frame_a > model.clips[static_cast<size_t>(clip)].first;
    }
    CHECK(moved);
    CHECK(f.frame_a == 0 && f.frame_b == 0);  // played through, back to the rest frame
  }
}

TEST(every_built_weapons_arms_stay_inside_their_ranges) {
  // At rest and every 1/60 s of every clip, each arm's shoulder, elbow, wrist and forearm inside
  // the human ranges (viewmodel/arm.hpp): no elbow pointing up or in, no wrist wrung.
  const std::string dir = std::string(GE_SOURCE_DIR) + "/games/shooters_edge/content/models/view";
  const double right[3] = {-1, 0, 0}, up[3] = {0, 1, 0}, forward[3] = {0, 0, -1};
  int built = 0;
  for (const se::WeaponLook& look : se::weapon_looks()) {
    const std::string path = se::weapon_model_path(dir, look);
    if (path.find(std::string("/") + std::string(look.name) + "/") == std::string::npos) continue;
    ge::assets::LoadResult r = ge::assets::load_gltf_file(path);
    CHECK(r.ok);
    if (!r.ok) continue;
    const ge::assets::Model& m = r.model;
    std::vector<ge::assets::Trs> local(m.joints.size());
    std::vector<ge::assets::Affine> global(m.joints.size());
    auto check_pose = [&](const std::string& when) {
      ge::assets::pose_globals(m, local, global);
      vm::ArmPose p[2];
      const int n = vm::arm_poses(m, global, right, up, forward, p);
      CHECK(n > 0);
      for (int a = 0; a < n; ++a) {
        const std::vector<std::string> bad = vm::arm_faults(vm::arm_angles(p[a]));
        if (!bad.empty())
          std::fprintf(stderr, "%s, %s, the %s arm: %s\n", std::string(look.name).c_str(),
                       when.c_str(), p[a].side > 0 ? "right" : "left", bad[0].c_str());
        CHECK(bad.empty());
      }
    };
    ge::assets::rest_pose(m, local);
    check_pose("at rest");
    for (const ge::assets::Clip& clip : m.clips) {
      for (uint32_t f = 0; f < clip.frames; ++f) {
        ge::assets::sample_clip(m, clip, f / 60.0, false, local);
        check_pose(clip.name + " at frame " + std::to_string(f));
      }
    }
    ++built;
  }
  CHECK(built > 0);
}

TEST(a_fired_weapon_is_loaded_again_once_still_and_a_shot_ends_it_at_once) {
  // Every gun of the set has its reload; the axe has none.
  const double dt = 1.0 / 60;
  for (size_t i = 0; i < models().size(); ++i) {
    const vm::HeldModel& m = models()[i];
    const int clip = vm::find_held_clip(m, "reload");
    CHECK((clip >= 0) == (static_cast<se::Weapon>(i) != se::Weapon::melee));
    if (clip < 0) continue;
    const vm::HeldClip& c = m.clips[static_cast<size_t>(clip)];
    const auto loading = [&](const se::HandFrame& f) {
      return f.frame_a >= c.first && f.frame_a <= se::run_end(m, clip);
    };
    se::Hand hand;
    se::HandInput in;
    in.weapon = static_cast<se::Weapon>(i);
    se::ViewSettings s;
    const auto run = [&](double seconds, bool fire_first) {
      bool seen = false;
      for (int k = 0; k * dt < seconds; ++k) {
        in.fired = fire_first && k == 0;
        seen = loading(se::step_hand(hand, in, s, models(), eye(), dt)) || seen;
      }
      return seen;
    };
    CHECK(!run(3, false));                       // never fired: nothing to load
    CHECK(!run(se::kReloadAfterS * 0.5, true));  // still just after the shot
    CHECK(run(2, false));                        // then it loads
    run(4, false);
    CHECK(!run(4, false));  // once
    CHECK(run(1.9, true));
    in.fired = true;  // fired while loading: the shot's own frames on that very frame
    CHECK(!loading(se::step_hand(hand, in, s, models(), eye(), dt)));
    s.reload = false;  // r_viewmodel_reload 0
    CHECK(!run(4, true));
  }
}

// Where the game's rules load the weapon, the clip stands at the share they are through it.
TEST(rules_that_time_the_reload_are_followed_and_nothing_loads_by_itself) {
  const double dt = 1.0 / 60;
  const auto i = static_cast<size_t>(se::Weapon::shotgun);
  const vm::HeldModel& m = models()[i];
  const int clip = vm::find_held_clip(m, "reload");
  if (clip < 0) return;
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  in.rules_reload = true;
  se::ViewSettings s;
  const auto at = [&](double share) {
    in.reload = share;
    return se::step_hand(hand, in, s, models(), eye(), dt);
  };
  in.fired = true;
  at(-1);
  in.fired = false;
  for (int k = 0; k < 240; ++k) {  // 4 s after a shot: none of its own
    const se::HandFrame f = at(-1);
    if (k > 120) CHECK(f.frame_a == m.rest);
  }
  const se::HandFrame first = at(0), middle = at(0.5), last = at(1);
  CHECK(first.frame_a == m.clips[static_cast<size_t>(clip)].first && first.frame_t == 0);
  int a = 0, b = 0;
  double t = 0;
  se::run_frames(m, clip, 0.5 * se::run_s(m, clip), a, b, t);
  CHECK(middle.frame_a == a && middle.frame_b == b && middle.frame_t == t);
  CHECK((last.frame_t < 0.5 ? last.frame_a : last.frame_b) == se::run_end(m, clip));
  s.reload = false;  // r_viewmodel_reload 0
  CHECK(at(0.5).frame_a == m.rest);
}

TEST(a_centred_weapon_never_rises_into_the_eye) {
  se::ViewSettings s;
  const se::WeaponLook& look = se::weapon_look(se::Weapon::rocket_launcher);
  const double at = se::held_row(look, s).offset_m[1];
  double last = at;
  for (int up = 1; up <= 8; ++up) {
    s.gun_units[1] = up;
    const double y = se::held_row(look, s).offset_m[1];
    CHECK(y > last && y < at + se::kCentreMostRaiseM);
    last = y;
  }
  s.gun_units[1] = -4;  // lowered, as far as asked
  CHECK(std::fabs(se::held_row(look, s).offset_m[1] - (at - 4 * s.unit_m)) < 1e-12);
}

TEST(a_change_puts_the_weapon_away_then_raises_the_next) {
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  const se::ViewSettings s;
  const double dt = 1.0 / 60;
  se::HandFrame f = se::step_hand(hand, in, s, models(), eye(), dt);
  CHECK(f.weapon == se::Weapon::shotgun && !f.switching && f.drawn);
  in.weapon = se::Weapon::rocket_launcher;
  bool saw_down = false, saw_old_lowering = false;
  int up_at = -1;
  for (int i = 1; i <= 60 && up_at < 0; ++i) {
    f = se::step_hand(hand, in, s, models(), eye(), dt);
    if (f.weapon == se::Weapon::shotgun && f.switching) saw_old_lowering = true;
    if (!f.drawn) saw_down = true;
    if (f.weapon == se::Weapon::rocket_launcher && !f.switching) up_at = i;
  }
  CHECK(saw_old_lowering && saw_down);
  CHECK(up_at > 0 && up_at * dt <= s.switch_s + 2 * dt);
}

TEST(a_shot_during_a_switch_rushes_the_new_weapon_up) {
  // The old weapon leaves the picture and the new one comes up from low in the picture firing,
  // r_viewmodel_switch_fire times faster than an unhurried raise.
  const se::ViewSettings s;
  const double dt = 1.0 / 120;
  const auto raise_s = [&](bool fire) {
    se::Hand hand;
    se::HandInput in;
    in.weapon = se::Weapon::nailgun;
    se::step_hand(hand, in, s, models(), eye(), dt);
    in.weapon = se::Weapon::beam_gun;
    se::HandFrame f;
    for (int i = 0; i < 6; ++i) f = se::step_hand(hand, in, s, models(), eye(), dt);
    const double was = f.lowered;
    CHECK(f.weapon == se::Weapon::nailgun && was > 0.1 && was < 1);
    in.fired = fire;
    f = se::step_hand(hand, in, s, models(), eye(), dt);
    if (fire) {
      CHECK(f.weapon == se::Weapon::beam_gun && f.drawn && f.flashing && f.rushed);
      CHECK(f.lowered > 0 &&
            f.lowered < se::kRushFrom);  // on its way up from kRushFrom, already in view
    }
    in.fired = false;
    int frames = 1;
    while ((f.switching || f.weapon != se::Weapon::beam_gun) && frames < 200) {
      f = se::step_hand(hand, in, s, models(), eye(), dt);
      ++frames;
    }
    CHECK(!f.rushed && f.lowered == 0);
    return frames * dt;
  };
  const double calm = raise_s(false), rushed = raise_s(true);
  CHECK(rushed < 0.5 * calm);
  CHECK(rushed <= s.switch_s * (1 - se::kSwitchDownShare) / s.switch_fire + 3 * dt);
}

TEST(r_viewmodel_switch_0_changes_the_weapon_at_once) {
  se::ViewSettings s;
  s.switch_s = 0;
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  se::step_hand(hand, in, s, models(), eye(), 1.0 / 60);
  in.weapon = se::Weapon::rocket_launcher;
  const se::HandFrame f = se::step_hand(hand, in, s, models(), eye(), 1.0 / 60);
  CHECK(f.weapon == se::Weapon::rocket_launcher && f.drawn && !f.switching && f.lowered == 0);
}

// Under water the holder's breath is held: with `air` 0 the gun's breath lifts it nothing, with 1
// it rises and falls as at rest.
TEST(the_weapon_holds_its_breath_under_water) {
  se::ViewSettings s;
  const auto most_lift = [&](double air) {
    se::Hand hand;
    se::HandInput in;
    in.weapon = se::Weapon::shotgun;
    in.air = air;
    double most = 0;
    for (int i = 0; i < 60 * 8; ++i)
      most = std::max(
          most, std::abs(se::step_hand(hand, in, s, models(), eye(), 1.0 / 60).placement.breath));
    return most;
  };
  CHECK(most_lift(1) > 0);
  CHECK_MSG(most_lift(0) == 0, std::to_string(most_lift(0)));
  CHECK(most_lift(0.5) < most_lift(1));
}

TEST(a_shot_lights_the_muzzle_and_fades) {
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  const se::ViewSettings s;
  const double dt = 1.0 / 60;
  se::step_hand(hand, in, s, models(), eye(), dt);
  in.fired = true;
  se::HandFrame f = se::step_hand(hand, in, s, models(), eye(), dt);
  const se::WeaponLook& look = se::weapon_look(se::Weapon::shotgun);
  CHECK(f.flashing && f.flash.intensity > 0.9f * look.flash_intensity);
  // In front of the eye and in the middle, where the centred barrel is.
  CHECK(f.flash.position[2] > 0.3 && std::fabs(f.flash.position[0]) < 0.05);
  in.fired = false;
  float last = f.flash.intensity;
  int frames = 1;
  while (f.flashing && frames < 60) {
    f = se::step_hand(hand, in, s, models(), eye(), dt);
    if (f.flashing) CHECK(f.flash.intensity < last);
    last = f.flash.intensity;
    ++frames;
  }
  CHECK(!f.flashing && frames * dt <= look.flash_s + 2 * dt);
}

TEST(the_cvars_move_the_row) {
  ge::console::Cvars cvars;
  se::ViewSettings s;
  se::add_view_cvars(cvars, s);
  CHECK(s.fov_deg == 95 && s.sway == 0);  // the defaults: a lens of its own, held still
  cvars.set("r_viewmodel_sway", "1", ge::console::Source::local);
  const se::WeaponLook& look = se::weapon_look(se::Weapon::shotgun);
  const vm::PlaceRow game = se::held_row(look, s);
  // Centred by default: under the crosshair, nearer and a little higher than the place to the
  // right.
  CHECK(s.centre == 1 && s.hands);
  CHECK(game.offset_m[0] == 0 && game.fov_y > 0);
  CHECK(std::fabs(game.offset_m[1] - (look.offset_m[1] + se::kCentreRiseM)) < 1e-12);
  CHECK(std::fabs(game.offset_m[2] - (look.offset_m[2] - se::kCentreNearM)) < 1e-12);
  CHECK(cvars.set("r_viewmodel_x", "-4", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_fov", "60", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_sway", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  const vm::PlaceRow moved = se::held_row(look, s);
  CHECK(std::fabs(moved.offset_m[0] - (-0.1)) < 1e-12);
  CHECK(std::fabs(moved.fov_y - ge::camera::fov_y_of(60 * 3.14159265358979 / 180, 4.0 / 3.0)) <
        1e-9);  // across at 4:3, as fov is
  CHECK(moved.sway_max == 0 && moved.bob_side == 0 && moved.breath_m == 0 &&
        moved.breath_wander_m == 0);
  CHECK(!s.draw);
  // The breath: r_viewmodel_idle scales its depth, r_viewmodel_idle_rate is breaths a minute at
  // rest and r_viewmodel_idle_exertion scales a run's mark on it.
  CHECK(cvars.set("r_viewmodel_sway", "1", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_idle", "2", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_idle_rate", "30", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_idle_exertion", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  const vm::PlaceRow breathing = se::held_row(look, s);
  CHECK(std::fabs(breathing.breath_m - 2 * game.breath_m) < 1e-12 && game.breath_m > 0);
  CHECK(std::fabs(breathing.breath_hz - 0.5) < 1e-12);
  CHECK(breathing.exert_rate == 0 && breathing.exert_depth == 0);
  // The change: r_viewmodel_switch its time, r_viewmodel_switch_fire a shot's speed-up.
  CHECK(s.switch_s == 0.2 && s.switch_fire == 4);
  CHECK(cvars.set("r_viewmodel_switch", "0.1", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_switch_fire", "2", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(s.switch_s == 0.1 && s.switch_fire == 2);
  // Not drawn: still switching and flashing, unseen.
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  in.fired = true;
  const se::HandFrame f = se::step_hand(hand, in, s, models(), eye(), 1.0 / 60);
  CHECK(!f.drawn && f.flashing);
  // Quake II's hand 2 (held in the middle) draws no weapon either.
  s.draw = true;
  s.hand = 2;
  se::Hand middle;
  CHECK(!se::step_hand(middle, in, s, models(), eye(), 1.0 / 60).drawn);
  s.hand = 0;
  se::Hand right;
  CHECK(se::step_hand(right, in, s, models(), eye(), 1.0 / 60).drawn);
}

TEST(the_gun_drawn_on_the_left_is_mirrored_and_fires_from_there) {
  // cl_gun 1 follows the hand; 2 and 3 force a side; 0 and -1 draw none.
  se::ViewSettings s;
  const int want[5][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {1, -1, 0, 0}, {1, 1, 1, 0}, {-1, -1, -1, 0}};
  for (int gun = -1; gun <= 3; ++gun)
    for (int hand = 0; hand <= 2; ++hand) {
      s.gun = gun;
      s.hand = hand;
      CHECK(se::gun_side(s) == want[gun + 1][hand]);
    }
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  s.gun = 1;
  s.hand = 0;
  se::Hand rh, lh;
  se::HandFrame r, l;
  for (int i = 0; i < 30; ++i) {
    in.fired = i == 29;
    r = se::step_hand(rh, in, s, models(), eye(), 1.0 / 60);
  }
  s.hand = 1;
  for (int i = 0; i < 30; ++i) {
    in.fired = i == 29;
    l = se::step_hand(lh, in, s, models(), eye(), 1.0 / 60);
  }
  CHECK(!r.placement.mirror && l.placement.mirror && l.drawn);
  // The same place in the view, flipped across the eye looking down +z: x the other way.
  const double x = eye().eye.x;
  CHECK(std::fabs((l.muzzle_at[0] - x) + (r.muzzle_at[0] - x)) < 1e-9);
  CHECK(std::fabs(l.muzzle_at[1] - r.muzzle_at[1]) < 1e-9 &&
        std::fabs(l.muzzle_at[2] - r.muzzle_at[2]) < 1e-9);
  CHECK(std::fabs(l.muzzle_dir[0] + r.muzzle_dir[0]) < 1e-9);
  CHECK(l.flashing && std::fabs((l.flash.position[0] - x) + (r.flash.position[0] - x)) < 1e-9);
}

TEST(centre_and_hands_cvars) {
  ge::console::Cvars cvars;
  se::ViewSettings s;
  se::add_view_cvars(cvars, s);
  const se::WeaponLook& look = se::weapon_look(se::Weapon::rocket_launcher);
  CHECK(cvars.set("r_viewmodel_center", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(cvars.set("r_viewmodel_hands", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(s.centre == 0 && !s.hands);
  // To the left: the right's place, drawn mirrored; a hand that hides the gun still hides it.
  se::ViewSettings left = s;
  left.centre = -1;
  CHECK(se::gun_side(left) == -1 && se::gun_side(s) == 1);
  CHECK(se::held_row(look, left).offset_m[0] == look.offset_m[0]);
  left.hand = 2;
  CHECK(se::gun_side(left) == 0);
  const vm::PlaceRow right = se::held_row(look, s);
  CHECK(right.offset_m[0] == look.offset_m[0] && right.offset_m[1] == look.offset_m[1]);
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::rocket_launcher;
  const se::HandFrame f = se::step_hand(hand, in, s, models(), eye(), 1.0 / 60);
  CHECK(!f.hands && f.drawn);
}

TEST(r_viewmodel_shots_is_on_by_default_and_switches_off) {
  ge::console::Cvars cvars;
  se::ViewSettings s;
  s.shots = false;
  se::add_view_cvars(cvars, s);
  CHECK(s.shots);
  CHECK(cvars.set("r_viewmodel_shots", "0", ge::console::Source::local) ==
        ge::console::SetResult::changed);
  CHECK(!s.shots);
}

TEST(built_weapons_mark_their_hands_and_hide_them) {
  for (const se::WeaponLook& look : se::weapon_looks()) {
    const vm::HeldModel& m = models()[static_cast<size_t>(look.weapon)];
    CHECK(m.hand.size() == m.indices.size() / 3);
    size_t hands = 0;
    for (uint8_t h : m.hand) hands += h;
    CHECK(hands > 0 && hands < m.hand.size());
    std::vector<uint8_t> hidden;
    vm::hidden_triangles(m, true, false, hidden);
    CHECK(hidden.empty());  // no flame of its own, the hands kept: nothing hidden
    vm::hidden_triangles(m, true, true, hidden);
    size_t off = 0;
    for (uint8_t h : hidden) off += h;
    CHECK(off == hands);
  }
}

TEST(the_muzzle_rides_the_gun_into_the_world) {
  // The eye looks down +z: the muzzle is ahead of it, under it, pointing ahead, centred by default.
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::Weapon::shotgun;
  const se::ViewSettings s;
  se::HandFrame f;
  for (int i = 0; i < 30; ++i) f = se::step_hand(hand, in, s, models(), eye(), 1.0 / 60);
  const ge::camera::Pose v = eye();
  CHECK(f.muzzle_at[2] > v.eye.z + 0.1);
  CHECK(f.muzzle_at[1] < v.eye.y);
  CHECK(std::fabs(f.muzzle_at[0] - v.eye.x) < 0.05);
  CHECK(f.muzzle_dir[2] > 0.9);
  in.fired = true;
  f = se::step_hand(hand, in, s, models(), eye(), 1.0 / 60);
  CHECK(f.fired);
}

TEST(a_classic_games_own_weapon_is_held_at_the_eye) {
  se::ViewSettings s;
  s.gun_units[1] = -0.8;  // 2 cm down at the brush maps' unit
  s.idle = 0;             // no breath: the place alone
  const vm::PlaceRow eye_row = se::eye_row(s);
  CHECK(eye_row.offset_m[0] == 0 && std::fabs(eye_row.offset_m[1] + 0.02) < 1e-12 &&
        eye_row.offset_m[2] == 0);
  // The same weapon at rest: at the eye it sits where its file put it, on a look it is moved out.
  const std::vector<vm::HeldModel>& m = models();
  se::Hand at_eye, on_look;
  at_eye.at_eye = true;
  se::HandInput in;
  const double dt = 1.0 / 60;
  se::HandFrame a, b;
  for (int i = 0; i < 30; ++i) {
    a = se::step_hand(at_eye, in, s, m, eye(), dt);
    b = se::step_hand(on_look, in, s, m, eye(), dt);
  }
  float o[3] = {0, 0, 0}, pa[3], pb[3];
  vm::place_point(a.placement, o, pa);
  vm::place_point(b.placement, o, pb);
  CHECK(std::fabs(pa[0]) < 1e-4f && std::fabs(pa[1] + 0.02f) < 1e-4f && std::fabs(pa[2]) < 1e-4f);
  CHECK(pb[1] < -0.1f);  // the look's grip, well below the eye
}

TEST(the_classic_look_moves_quakes_weapon_as_quake_did) {
  se::ViewSettings s;
  s.classic = true;
  s.classic_lift = se::classic_gun_lift(100);
  CHECK(s.classic_lift == 2 && se::classic_gun_lift(110) == 1 && se::classic_gun_lift(120) == 0);
  const std::vector<vm::HeldModel>& m = models();
  se::Hand hand;
  hand.at_eye = true;
  se::HandInput in;
  in.quake = true;
  const double dt = 1.0 / 60;
  const float o[3] = {0, 0, 0};
  const auto grip = [&](double pitch, double yaw, double roll, bool fired) {
    ge::camera::Pose v = eye();
    v.pitch = pitch, v.yaw = yaw, v.roll = roll;
    in.place.look_pitch = pitch, in.place.look_yaw = yaw;
    in.fired = fired;
    const se::HandFrame f = se::step_hand(hand, in, s, m, v, dt);
    float p[3];
    vm::place_point(f.placement, o, p);
    return std::array<double, 4>{p[0], p[1], p[2], f.placement.turn[2]};
  };
  for (int i = 0; i < 30; ++i) grip(0, 0, 0, false);
  // Level: 2 units straight up. No breath: the same place frame after frame.
  const auto level = grip(0, 0, 0, false);
  CHECK(std::fabs(level[1] - 0.05) < 1e-6 && std::fabs(level[2]) < 1e-6);
  CHECK(grip(0, 0, 0, false) == level);
  // A sharp turn leaves nothing behind, and a shot does not kick the grip.
  CHECK(std::fabs(grip(0, 1.0, 0, false)[0]) < 1e-6);
  CHECK(std::fabs(grip(0, 1.0, 0, true)[2]) < 1e-6);
  // Looking straight down the world's up is the view's back: the weapon slides towards the eye.
  const auto down = grip(-ge::core::kPi / 2, 1.0, 0, false);
  CHECK(std::fabs(down[1]) < 1e-6 && std::fabs(down[2] + 0.05) < 1e-6);
  // The view rolled: the weapon keeps the world's roll.
  CHECK(std::fabs(grip(0, 1.0, 0.03, false)[3] + 0.03) < 1e-9);
  // Out of the classic look, the modern motion is back: a breath moves it at rest.
  s.classic = false;
  const auto a = grip(0, 1.0, 0, false);
  bool moved = false;
  for (int i = 0; i < 60; ++i) moved |= grip(0, 1.0, 0, false) != a;
  CHECK(moved);
}

TEST(a_nailgun_held_firing_steps_a_frame_a_shot_from_each_barrel_in_turn) {
  // A model of a rest frame and four firing frames, two barrels (vertex 0 on the left, 1 on the
  // right), each firing frame flashing one of them in turn, its clip stepped a frame a shot.
  vm::HeldModel gun;
  gun.frames.resize(5);
  for (vm::HeldFrame& fr : gun.frames) fr.positions = {-0.05f, 0, 0.5f, 0.05f, 0, 0.5f, 0, 0.1f, 0};
  gun.indices = {0, 1, 2};
  gun.muzzle_vertices = {0, 1};
  gun.barrels = {{0}, {1}};
  gun.frame_barrel = {-1, 0, 1, 0, 1};
  gun.clips.push_back({.name = "fire", .first = 1, .count = 4, .fps = 10, .frame_a_shot = true});
  std::vector<vm::HeldModel> set(se::kWeapons, gun);
  se::Hand hand;
  hand.at_eye = true;
  se::HandInput in;
  in.weapon = se::Weapon::nailgun;
  const se::ViewSettings s;
  const double dt = 0.05;  // two display frames a shot
  for (int i = 0; i < 4; ++i) se::step_hand(hand, in, s, set, eye(), dt);
  std::vector<int> frames;
  std::vector<double> xs;
  int last = 0;  // the rest frame before the first shot
  for (int shot = 0; shot < 6; ++shot) {
    in.fired = true;
    const se::HandFrame f = se::step_hand(hand, in, s, set, eye(), dt);
    in.fired = false;
    const se::HandFrame half = se::step_hand(hand, in, s, set, eye(), dt);
    // Turned to from the last shot's frame (from rest on the first) over the frame's 0.1 s: at the
    // shot, then half way a picture later.
    CHECK(f.frame_a == last && f.frame_t == 0);
    CHECK(half.frame_a == last && half.frame_b == f.frame_b &&
          std::fabs(half.frame_t - 0.5) < 1e-9);
    last = f.frame_b;
    frames.push_back(f.frame_b);
    xs.push_back(f.muzzle_at[0]);
  }
  CHECK((frames == std::vector<int>{1, 2, 3, 4, 1, 2}));  // a frame a shot, round the clip
  for (size_t i = 1; i < xs.size(); ++i) CHECK((xs[i] > xs[i - 1]) == (i % 2 == 1));  // L, R, L
  // A frame's time and a half after the last shot it flows back to rest over a frame's time (held
  // there with r_lerpmodels 0); the next burst starts over.
  se::HandFrame f;
  bool flowed = false;
  for (int i = 0; i < 4; ++i) {
    f = se::step_hand(hand, in, s, set, eye(), dt);
    flowed = flowed || (f.frame_a == 2 && f.frame_b == 0 && f.frame_t > 0 && f.frame_t < 1);
  }
  CHECK(flowed);
  for (int i = 0; i < 2; ++i) f = se::step_hand(hand, in, s, set, eye(), dt);
  CHECK(f.frame_a == 0 && f.frame_b == 0);
  in.fired = true;
  const se::HandFrame again = se::step_hand(hand, in, s, set, eye(), dt);
  CHECK(again.frame_a == 0 && again.frame_b == 1);  // from rest to the clip's first frame
}

TEST(a_nailgun_held_firing_without_the_blend_shows_each_shots_frame_at_once) {
  vm::HeldModel gun;
  gun.frames.resize(5);
  for (vm::HeldFrame& fr : gun.frames) fr.positions = {-0.05f, 0, 0.5f, 0.05f, 0, 0.5f, 0, 0.1f, 0};
  gun.indices = {0, 1, 2};
  gun.clips.push_back({.name = "fire", .first = 1, .count = 4, .fps = 10, .frame_a_shot = true});
  std::vector<vm::HeldModel> set(se::kWeapons, gun);
  se::Hand hand;
  hand.at_eye = true;
  se::HandInput in;
  in.weapon = se::Weapon::nailgun;
  se::ViewSettings s;
  s.lerp = false;  // r_lerpmodels 0
  const double dt = 0.05;
  se::step_hand(hand, in, s, set, eye(), dt);
  for (int shot = 0; shot < 5; ++shot) {
    in.fired = true;
    const se::HandFrame f = se::step_hand(hand, in, s, set, eye(), dt);
    in.fired = false;
    const se::HandFrame held = se::step_hand(hand, in, s, set, eye(), dt);
    CHECK(f.frame_a == f.frame_b && f.frame_t == 0 && f.frame_b == 1 + shot % 4);
    CHECK(held.frame_a == f.frame_b && held.frame_b == f.frame_b && held.frame_t == 0);
  }
}

TEST(an_axe_of_two_swings_plays_one_swing_a_shot) {
  // A rest frame and two swings of four frames each (1-4 and 5-8), two `fire` takes.
  vm::HeldModel axe;
  axe.frames.resize(9);
  for (vm::HeldFrame& fr : axe.frames) fr.positions = {-0.05f, 0, 0.5f, 0.05f, 0, 0.5f, 0, 0.1f, 0};
  axe.indices = {0, 1, 2};
  axe.clips.push_back({.name = "fire", .first = 1, .count = 4, .fps = 10});
  axe.clips.push_back({.name = "fire", .first = 5, .count = 4, .fps = 10});
  CHECK(vm::count_held_clips(axe, "fire") == 2);
  CHECK(vm::find_held_clip(axe, "fire", 1) == 1 && vm::find_held_clip(axe, "fire", 2) == -1);
  std::vector<vm::HeldModel> set(se::kWeapons, axe);
  const se::ViewSettings s;
  const double dt = 0.025;
  // One swing: the frames it shows from the shot to rest stay inside one take.
  auto swing = [&](se::Hand& hand, int fire_frame) {
    se::HandInput in;
    in.weapon = se::Weapon::melee;
    in.fired = true;
    in.fire_frame = fire_frame;
    std::vector<int> seen;
    for (int i = 0; i < 24; ++i) {  // 0.6 s: longer than a swing
      const se::HandFrame f = se::step_hand(hand, in, s, set, eye(), dt);
      in.fired = false;
      seen.push_back(f.frame_a);
      if (f.frame_t > 0) seen.push_back(f.frame_b);
    }
    int lo = 9, hi = 0;
    for (int fr : seen)
      if (fr != 0) lo = fr < lo ? fr : lo, hi = fr > hi ? fr : hi;
    CHECK(seen.back() == 0);  // back at rest
    CHECK((lo == 1 && hi == 4) || (lo == 5 && hi == 8));
    return lo == 1 ? 0 : 1;
  };
  se::Hand hand;
  hand.at_eye = true;
  {
    se::HandInput in;
    in.weapon = se::Weapon::melee;
    se::step_hand(hand, in, s, set, eye(), dt);
  }
  // The game's word wins: its weapon frame names the swing.
  CHECK(swing(hand, 5) == 1);
  CHECK(swing(hand, 1) == 0);
  CHECK(swing(hand, 7) == 1);
  // Unsaid, the hand picks: both swings come up, neither always.
  int second = 0;
  for (int i = 0; i < 40; ++i) second += swing(hand, 0);
  CHECK(second > 8 && second < 32);
}

// gun_next and gun_prev step the frame shown (held at 0, the game's own), each saying it;
// gun_model names a weapon of the game's set by its folder, and with no name gives it back.
TEST(the_gun_commands_show_a_frame_and_a_weapon_in_place_of_the_games) {
  static constexpr std::string_view kHeld[] = {"models/weapons/v_blast/tris.md2",
                                               "models/weapons/v_rail/tris.md2"};
  ge::console::Console con;
  se::ViewSettings s;
  se::add_gun_commands(con, s, kHeld);
  con.execute("gun_next; gun_next");
  CHECK(s.gun_frame == 2 && con.output().back() == "frame 2");
  con.execute("gun_prev; gun_prev; gun_prev");
  CHECK(s.gun_frame == 0 && con.output().back() == "frame 0");
  con.execute("gun_model weapons/v_rail");
  CHECK(s.gun_model == 1);
  con.execute("gun_model weapons/v_nothing");
  CHECK(s.gun_model == -1);
  con.execute("gun_model weapons/v_blast; gun_model");
  CHECK(s.gun_model == -1);
}

TEST(cl_gunalpha_draws_the_weapon_see_through) {
  // Quake II's r_viewmodel_alpha (hand.hpp's ViewSettings::alpha) is the share of the weapon drawn.
  const std::vector<vm::HeldModel>& m = models();
  se::Hand hand;
  se::HandInput in;
  in.weapon = se::weapon_looks().front().weapon;
  se::ViewSettings s;
  CHECK(se::step_hand(hand, in, s, m, eye(), 1.0 / 60).opacity == 1);
  s.alpha = 0.4;
  CHECK(se::step_hand(hand, in, s, m, eye(), 1.0 / 60).opacity == 0.4f);
  s.alpha = 3;  // held to solid
  CHECK(se::step_hand(hand, in, s, m, eye(), 1.0 / 60).opacity == 1);
}
