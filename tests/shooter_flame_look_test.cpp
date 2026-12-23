// Tests: a shooter's flames and bodies as the engine draws them (genres/shooter/flame_look.hpp):
// the parts are the jet's own, the newest first and in the engine's frame; a joined flame leaves
// the client's stream and no other does; the strips fade once the nozzle is let go; a shock
// weapon's bolts hold the foe in clear view, never its holder nor one behind a wall, and forget
// their marks when a frame passes without fire.
//
// ge:summary Tests: flames to fire parts, joined ones dropped, a shock weapon's bolts on foes
// ge:keywords test flame_look flame_parts drop_joined draw_jet shock_marks thrown-fire tesla
// ge:skill shooter testing
// ge:test tests/shooter_flame_look_test.cpp
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.hpp"
#include "shooter/flame_look.hpp"

namespace {

namespace pt = ge::particles;
namespace sh = ge::shooter;

constexpr double kMetres = 0.025;

sh::FlameHit open_air(int32_t, sh::Vec3f, sh::Vec3f, float) { return {}; }

// A nozzle held along +x (engine: +x) for `held` seconds, then let go until `until`.
sh::FlameStream jet(double held, double until) {
  sh::FlameStream s;
  const sh::FlameNozzle n{.holder = 1,
                          .law = sh::flame_law(450, 0.9f, 99),
                          .at = {0, 10, 40},
                          .way = {1, 0, 0},
                          .look = {1, 0, 0}};
  for (int i = 0; i <= static_cast<int>(std::lround(until * 60)); ++i) {
    const double t = i / 60.0;
    if (t <= held) sh::feed_flames(s, n, t);
    sh::step_flames(s, t, open_air);
  }
  return s;
}

TEST(the_parts_are_the_jets_flames_newest_first_in_the_engines_frame) {
  const sh::FlameStream s = jet(1, 1);
  CHECK(s.jets.size() == 1);
  std::vector<pt::FirePart> parts;
  sh::flame_parts(s.jets[0], kMetres, parts);
  CHECK(parts.size() == s.jets[0].flames.size() && parts.size() > 10);
  for (size_t i = 0; i < parts.size(); ++i) {
    const sh::Flame& f = s.jets[0].flames[parts.size() - 1 - i];
    CHECK(std::abs(parts[i].at[0] - static_cast<double>(f.at.x) * kMetres) < 1e-6);
    CHECK(std::abs(parts[i].at[1] - 40 * kMetres) < 1e-6);  // up
    CHECK(std::abs(parts[i].at[2] - 10 * kMetres) < 1e-6);
    CHECK(parts[i].way[0] > 0.99f);
    CHECK(parts[i].burnt >= 0 && parts[i].burnt <= 1);
    if (i > 0) CHECK(parts[i].age_s > parts[i - 1].age_s);
  }
  // A flame keeps its turn from frame to frame.
  std::vector<pt::FirePart> again;
  sh::flame_parts(s.jets[0], kMetres, again);
  CHECK(again.back().roll == parts.back().roll && parts[0].roll != parts[1].roll);
}

TEST(only_the_joined_flames_leave_the_stream) {
  sh::FlameStream s = jet(1, 1);
  sh::FlameJet& j = s.jets[0];
  const size_t had = j.flames.size();
  const double newest = j.flames.back().lit, third = j.flames[had - 3].lit;
  const uint32_t joined[] = {1};  // the second newest
  sh::drop_joined(j, joined);
  CHECK(j.flames.size() == had - 1);
  CHECK(j.flames.back().lit == newest && j.flames[had - 3].lit == third);
}

TEST(a_jet_drawn_has_its_strips_until_it_is_let_go) {
  const pt::FireEye eye{.at = {5, 1, -6}, .ahead = {0, 0, 1}};
  sh::FlameLook held{.look = {}, .metres = kMetres, .drawn = {}, .parts = {}};
  sh::FlameStream s = jet(1, 1);
  CHECK(sh::let_go_s(s.jets[0], s.now) < 0);
  sh::draw_jet(held, s.jets[0], s.now, eye);
  CHECK(!held.drawn.billows.empty() && !held.drawn.strips.empty());

  sh::FlameLook gone = held;
  pt::clear_fire(gone.drawn);
  sh::FlameStream after = jet(1, 1.4);
  CHECK(sh::let_go_s(after.jets[0], after.now) > 0.3);
  sh::draw_jet(gone, after.jets[0], after.now, eye);
  CHECK(!gone.drawn.billows.empty());
  CHECK(gone.drawn.strips.empty());
}

TEST(a_jet_leaves_the_gun_the_player_sees_and_joins_its_true_way) {
  sh::FlameStream s = jet(1, 1);
  sh::FlameLook l;
  l.metres = kMetres;
  sh::flame_parts(s.jets[0], kMetres, l.parts);
  const std::vector<pt::FirePart> truly = l.parts;
  l.at_muzzle = true;
  // 12 units under the nozzle and 20 ahead: only the way down is made good.
  sh::engine_at({20, 10, 28}, kMetres, l.muzzle);
  sh::from_muzzle(l, s.jets[0]);
  CHECK(std::abs(l.parts[0].at[1] - truly[0].at[1] + 12 * kMetres) < 0.01);
  for (size_t i = 0; i < truly.size(); ++i) {
    CHECK(std::abs(l.parts[i].at[0] - truly[i].at[0]) < 1e-9);
    if (truly[i].at[0] > l.muzzle_fade_m) CHECK(std::abs(l.parts[i].at[1] - truly[i].at[1]) < 1e-9);
  }
}

TEST(a_shock_weapon_holds_the_foe_in_clear_view_and_forgets_when_let_go) {
  // A wall across the hall at x = 300, one body before it, one behind it, and the holder.
  const auto wall = [](sh::Vec3f from, sh::Vec3f to) {
    if (from.x >= 300 || to.x < 300) return sh::FlameHit{};
    return sh::FlameHit{.share = (300 - from.x) / (to.x - from.x), .normal = {-1, 0, 0}};
  };
  const std::vector<sh::ShockFoe> foes = {{1, {0, 0, 24}}, {2, {200, 20, 24}}, {3, {360, 0, 24}}};
  const sh::ShockShot shot{
      .holder = 1, .from = {16, 0, 40}, .bearer = {0, 0, 24}, .aim = {1, 0, 0}};
  pt::SeekLaw law;
  sh::Shocks s;
  int on_foe = 0, on_wall = 0;
  for (int i = 0; i < 30; ++i) {
    sh::begin_shocks(s);
    const sh::ShockSource& o = sh::shock_marks(s, shot, law, foes, wall, i / 60.0);
    for (int b = 0; b < static_cast<int>(law.bolts); ++b) {
      const pt::BoltMark& m = o.seeker.marks[static_cast<size_t>(b)];
      if (m.kind == pt::MarkKind::foe) {
        CHECK(m.foe == 2);
        ++on_foe;
      }
      if (m.kind == pt::MarkKind::wall) {
        CHECK(std::abs(m.at[0] - 300 * kMetres) < 1e-3);
        CHECK(m.normal[0] < -0.99);
        ++on_wall;
      }
    }
    sh::end_shocks(s);
  }
  CHECK(on_foe > 0);
  CHECK(on_wall > 0);
  CHECK(s.sources.size() == 1);
  sh::begin_shocks(s);
  sh::end_shocks(s);
  CHECK(s.sources.empty());
}

}  // namespace
