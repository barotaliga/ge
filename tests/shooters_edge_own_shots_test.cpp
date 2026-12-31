// THE PLAYER'S OWN SHOTS LEAVE THE GUN HE HOLDS (client/held/own_shots.hpp): in the modern look a
// missile first seen near his eye starts at the drawn muzzle (square to the view) and is on its
// true path a little way out; in the classic look it is moved by the gun's shift the player made,
// and nothing moves with the gun where the game holds it; anyone else's is left where it is. The
// gun's shift itself (view/hand.hpp) and the idle run held under r_viewmodel_idle 0.
//
// ge:summary Tests: own shots drawn from the muzzle or the moved gun, the shift's fade,
// ge:summary the gun's shift, idle held
// ge:keywords test own-shots own_shot_at own_shots_toward gun_shift_units hold_idle
// ge:keywords r_viewmodel_x r_viewmodel_idle
// ge:skill render shooter testing
#include <cmath>

#include "check.hpp"
#include "shooters_edge/client/held/own_shots.hpp"
#include "shooters_edge/view/hand.hpp"

namespace cl = shooters_edge::client;
namespace sv = shooters_edge::view;
namespace sh = ge::shooter;

namespace {

constexpr sh::Vec3f kEye = {0, 0, 22}, kAhead = {1, 0, 0}, kShift = {0, -6, -4};

bool near(const sh::Vec3f& a, const sh::Vec3f& b) {
  return std::fabs(a.x - b.x) < 1e-3f && std::fabs(a.y - b.y) < 1e-3f &&
         std::fabs(a.z - b.z) < 1e-3f;
}

}  // namespace

TEST(own_missile_starts_at_the_moved_gun_and_joins_its_path) {
  cl::OwnShots o;
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  const sh::Vec3f launch = {8, 0, 16};  // a rocket, 8 ahead and 6 under the eye
  const sh::Vec3f drawn = cl::own_shot_at(o, 7, launch);
  const float share = cl::own_shot_share(sh::length(launch - kEye));
  CHECK(share > 0.9f);
  CHECK(near(drawn, sh::mad(launch, share, kShift)));
  CHECK(near(cl::own_shot_at(o, 7, launch), drawn));  // asked twice a frame: the same
  // Someone else's rocket far ahead is left where it is.
  CHECK(near(cl::own_shot_at(o, 9, {400, 0, 22}), sh::Vec3f{400, 0, 22}));
  cl::own_shots_end(o);
  // Turning after the shot does not swing it: the shift it was first seen with is kept.
  cl::own_shots_begin(o, {0, 6, 0}, kEye, kAhead);
  const sh::Vec3f later = {8 + 100, 0, 16};
  const float d = sh::length(launch - kEye) + 100;
  CHECK(near(cl::own_shot_at(o, 7, later), sh::mad(later, cl::own_shot_share(d), kShift)));
  cl::own_shots_end(o);
  // Out past the fade it is on its true path.
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  const sh::Vec3f far = {8 + cl::kOwnShotFadeU, 0, 16};
  CHECK(near(cl::own_shot_at(o, 7, far), far));
}

TEST(nothing_moves_with_the_gun_where_the_game_holds_it) {
  cl::OwnShots o;
  cl::own_shots_begin(o, {0, 0, 0}, kEye, kAhead);
  CHECK(!o.on);
  CHECK(near(cl::own_shot_at(o, 3, {8, 0, 16}), sh::Vec3f{8, 0, 16}));
  CHECK(near(cl::own_line_shift(o, 1, {8, 0, 16}), sh::Vec3f{0, 0, 0}));
}

TEST(a_shot_behind_or_unseen_is_not_his_and_a_reused_number_is_new) {
  cl::OwnShots o;
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  CHECK(near(cl::own_shot_at(o, 4, {-60, 0, 22}), sh::Vec3f{-60, 0, 22}));  // behind him
  cl::own_shots_end(o);
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  cl::own_shots_end(o);  // not seen this frame: forgotten
  CHECK(o.shots.empty());
  // A number that jumps far is another missile: one fresh by his eye is his.
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  cl::own_shot_at(o, 5, {900, 0, 22});
  cl::own_shots_end(o);
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  CHECK(!near(cl::own_shot_at(o, 5, {8, 0, 16}), sh::Vec3f{8, 0, 16}));
}

TEST(a_line_keeps_the_shift_it_first_showed_with) {
  cl::OwnShots o;
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  CHECK(near(cl::own_line_shift(o, 11, {8, 0, 16}), kShift));
  cl::own_shots_end(o);
  cl::own_shots_begin(o, {0, 2, 2}, kEye, kAhead);
  CHECK(near(cl::own_line_shift(o, 11, {8, 0, 16}), kShift));
}

TEST(modern_look_starts_his_missile_at_the_drawn_muzzle) {
  cl::OwnShots o;
  // No weapon drawn yet: nothing moves.
  cl::own_shots_toward(o, kEye, kAhead);
  CHECK(!o.on);
  CHECK(near(cl::own_shot_at(o, 7, {8, 0, 16}), sh::Vec3f{8, 0, 16}));
  cl::own_shots_end(o);
  // The hand drew the muzzle 20 ahead, 5 right, 12 under the eye (world metres, y up, as the hand
  // gives it: 0.025 m a unit).
  const double muzzle_m[3] = {20 * 0.025, 10 * 0.025, -5 * 0.025};
  cl::own_shots_muzzle(o, true, muzzle_m);
  CHECK(near(o.muzzle, sh::Vec3f{20, -5, 10}));
  cl::own_shots_toward(o, kEye, kAhead);
  CHECK(o.on);
  const sh::Vec3f launch = {30, 0, 16};  // a rocket first seen 30 ahead, 6 under the eye
  const sh::Vec3f shift = {0, -5, -6};   // to the muzzle, square to the view
  const float share = cl::own_shot_share(sh::length(launch - kEye));
  CHECK(near(cl::own_shot_at(o, 7, launch), sh::mad(launch, share, shift)));
  // A rocket first seen far off the muzzle is not his (another player's, point-blank).
  CHECK(near(cl::own_shot_at(o, 8, {10, 90, 22}), sh::Vec3f{10, 90, 22}));
  // A rail starting under the eye starts at the muzzle.
  CHECK(near(cl::own_line_shift(o, 3, {14, 0, 22}), sh::Vec3f{0, -5, -12}));
  cl::own_shots_end(o);
  // The weapon put away: nothing moves, and what was moved is forgotten.
  cl::own_shots_muzzle(o, false, muzzle_m);
  cl::own_shots_toward(o, kEye, kAhead);
  CHECK(!o.on && o.shots.empty());
  // Back to the classic look: the gun's shift alone again (none here).
  cl::own_shots_muzzle(o, true, muzzle_m);
  cl::own_shots_toward(o, kEye, kAhead);
  cl::own_shot_at(o, 7, launch);
  cl::own_shots_end(o);
  cl::own_shots_begin(o, {0, 0, 0}, kEye, kAhead);
  CHECK(!o.on && o.shots.empty());
}

// Quake's nailgun: two barrels, whose nails leave 4 units to either side in turn. Whichever barrel
// was last drawn firing, a nail starts at the tip on its own side and never crosses the other's.
TEST(a_nail_leaves_the_barrel_on_the_side_it_flies_on) {
  const double left_m[3] = {20 * 0.025, 10 * 0.025, 1.5 * 0.025};
  const double right_m[3] = {20 * 0.025, 10 * 0.025, -1.5 * 0.025};
  // `strafed`: how far the eye has moved aside since the server fired; `mirrored`: a gun on the
  // left lists its barrels the other way round.
  for (const float strafed : {0.0f, 7.0f, -7.0f})
    for (const bool mirrored : {false, true}) {
      cl::OwnShots o;
      const float yaw = 0;
      for (int n = 0; n < 6; ++n) {
        const float side = n % 2 == 0 ? 4.0f : -4.0f;  // map y: the left is +y
        double tips[2][3];
        for (int k = 0; k < 3; ++k)
          tips[0][k] = mirrored ? right_m[k] : left_m[k],
          tips[1][k] = mirrored ? left_m[k] : right_m[k];
        cl::own_shots_muzzle(o, true, side > 0 ? right_m : left_m);  // the wrong one, always
        cl::own_shots_barrels(o, tips);
        cl::own_shots_toward(o, kEye, kAhead);
        const sh::Vec3f launch = {30, side + strafed, 16};
        const float drawn = cl::own_shot_at(o, 100 + n, launch, &yaw).y;
        // The first nail of a burst has only its own place to go by.
        if (n > 0 || strafed == 0) {
          // Within a little of its barrel's tip: still coming over where the eye moved away from
          // it.
          CHECK(std::fabs(drawn - (side > 0 ? 1.5f : -1.5f)) < 0.5f);
        }
        cl::own_shots_end(o);
        for (int f = 0; f < 5; ++f) cl::own_shots_toward(o, kEye, kAhead), cl::own_shots_end(o);
      }
    }
  // One down the middle (another weapon's) leaves the barrel that fired.
  cl::OwnShots o;
  const double tips[2][3] = {{0.5, 0.25, 0.0375}, {0.5, 0.25, -0.0375}};
  cl::own_shots_muzzle(o, true, tips[1]);
  cl::own_shots_barrels(o, tips);
  cl::own_shots_toward(o, kEye, kAhead);
  CHECK(cl::own_shot_at(o, 1, {30, 0, 16}).y < -1.4f);
  // A gun of one barrel after it: its one muzzle again.
  cl::own_shots_muzzle(o, true, tips[0]);
  CHECK(!o.pair);
}

TEST(his_held_beam_starts_at_the_muzzle_or_where_the_game_has_it) {
  const sh::Vec3f root = {0, 0, 0};  // his origin, 22 under the eye
  cl::OwnShots o;
  cl::own_shots_begin(o, {0, 0, 0}, kEye, kAhead);
  CHECK(near(cl::own_held_root(o, root), root));  // the classic look: from his origin
  cl::own_shots_begin(o, kShift, kEye, kAhead);
  CHECK(near(cl::own_held_root(o, root), root + kShift));  // the gun moved: with it
  cl::own_shots_muzzle(o, true, sh::Vec3f{20, -5, 10});
  cl::own_shots_toward(o, kEye, kAhead);
  CHECK(near(cl::own_held_root(o, root), sh::Vec3f{20, -5, 10}));
  // It follows the gun as the player turns: not kept from the frame it first showed.
  cl::own_shots_muzzle(o, true, sh::Vec3f{5, 20, 10});
  cl::own_shots_toward(o, kEye, {0, 1, 0});
  CHECK(near(cl::own_held_root(o, root), sh::Vec3f{5, 20, 10}));
  cl::own_shots_muzzle(o, false, sh::Vec3f{5, 20, 10});  // no weapon drawn
  cl::own_shots_toward(o, kEye, kAhead);
  CHECK(near(cl::own_held_root(o, root), root));
}

TEST(the_guns_shift_is_the_players_move_mirrored_and_widened) {
  sv::ViewSettings s;
  s.gun_units[0] = 4, s.gun_units[1] = -2, s.gun_units[2] = 3;
  double u[3];
  sv::gun_shift_units(s, 1.0, u);
  CHECK(u[0] == 4 && u[1] == -2 && u[2] == 3);
  sv::gun_shift_units(s, 2.0, u);  // a narrower gun lens: across and up widen, forward does not
  CHECK(u[0] == 8 && u[1] == -4 && u[2] == 3);
  s.hand = 1;  // Quake II's left hand: drawn mirrored
  sv::gun_shift_units(s, 1.0, u);
  CHECK(u[0] == -4);
  s.draw = false;  // no gun drawn: nothing to leave
  sv::gun_shift_units(s, 1.0, u);
  CHECK(u[0] == 0 && u[1] == 0 && u[2] == 0);
  CHECK(sv::gun_lens_k(sv::ViewSettings{}, 1.2) == 1.0);
}

TEST(idle_zero_holds_the_idle_run_on_its_first_frame) {
  ge::viewmodel::HeldModel m;
  m.clips.push_back({.name = "idle", .first = 9, .count = 44});
  sv::ViewSettings s;
  sv::HandFrame f;
  f.frame_a = 20, f.frame_b = 21;
  sv::hold_idle(m, s, f);  // r_viewmodel_idle 1: as the game has it
  CHECK(f.frame_a == 20 && f.frame_b == 21);
  s.idle = 0;
  sv::hold_idle(m, s, f);
  CHECK(f.frame_a == 9 && f.frame_b == 9);
  f.frame_a = 5, f.frame_b = 53;  // firing, and lowering: untouched
  sv::hold_idle(m, s, f);
  CHECK(f.frame_a == 5 && f.frame_b == 53);
}
