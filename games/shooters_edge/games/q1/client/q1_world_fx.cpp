// Quake's row of the effects' module table (client/effects/world_fx.hpp's FxModule): what only
// Quake draws in the shared effect loop. Its enhanced looks are the shared set every game remixes,
// so its row holds just the mission packs' coloured blast (an explosion of code 12): burnt as a
// blast of what its colours stand for, and in the classic look its run of palette shades thrown as
// specks, a mod's scripted `explosion2` in their place when it has one, and its light with no ball
// or sprite. And a spawn's burst (code 4): the splats it leaves.
//
// ge:summary Quake's effects row: the mission packs' coloured blast (explosion code 12)
// ge:keywords q1-effects fx-module q1_fx_module explosion2 te_explosion2 mission-pack-blast
// ge:skill render shooter
// ge:test tests/shooters_edge_game_module_test.cpp
#include <algorithm>
#include <array>
#include <utility>
#include <vector>

#include "shooter/trace.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/view.hpp"

namespace shooters_edge::client {

namespace {

namespace fx = shooters_edge::effects;
namespace sh = ge::shooter;

constexpr double kUp[3] = {0, 1, 0};  // the scripted blast's way

// A spawn burst, most often in the middle of a leap: what it was made of on the nearest of the
// floor and the walls round it, less of it the further it flew.
void spawn_burst(const FxHit& h, FxState& s, double t, FxFrame& out) {
  constexpr sh::Vec3f kWays[] = {{0, 0, -1}, {1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}};
  constexpr float kReachU = 140, kSplat = 2.2f, kFarShare = 0.45f;
  struct Struck {
    float far;  // of the reach
    sh::Vec3f at, way;
  };
  std::array<Struck, 3> nearest;
  size_t n = 0;
  if (h.l.map != nullptr && !h.l.map->bsp.world.models.empty()) {
    const sh::Hull& hull = h.l.map->bsp.world.models[0].hulls[0];
    for (const sh::Vec3f& way : kWays) {
      const sh::HullTrace tr = sh::trace_hull(hull, h.e.at, sh::mad(h.e.at, kReachU, way));
      if (tr.startsolid || tr.fraction >= 1) continue;
      Struck one = {tr.fraction, tr.endpos, way};
      for (size_t k = 0; k < n; ++k)
        if (one.far < nearest[k].far) std::swap(one, nearest[k]);
      if (n < nearest.size()) nearest[n++] = one;
    }
  }
  const auto splat = [&](const sh::Vec3f& at, const sh::Vec3f& way, float scale) {
    const double dir[3] = {way.x, way.z, way.y};
    land_splat(h.l, s, fx::MonsterShot::void_ball, at, dir, t, out, scale);
  };
  if (n == 0) return splat(h.e.at, kWays[0], kSplat);
  for (size_t k = 0; k < n; ++k)
    splat(nearest[k].at, nearest[k].way, kSplat * (1 - (1 - kFarShare) * nearest[k].far));
}

// What a coloured blast burns as, by the run of the palette it throws: the blacks a wraith comes
// apart in, the blue whites of a plasma ball; the fires by the ball or the grenade that ended
// there.
BlastSays coloured_blast(int colour) {
  constexpr int kLastBlack = 15, kFirstBlue = 244, kLastBlue = 246;
  BlastSays says;
  says.known = colour <= kLastBlack || (colour >= kFirstBlue && colour <= kLastBlue);
  says.of = colour <= kLastBlack ? fx::BlastOf::dark : fx::BlastOf::plasma;
  return says;
}

// Where this level's coloured blasts went off up to the one being read.
std::vector<sh::Vec3f> coloured_before(const FxHit& h, const FxState& s) {
  std::vector<sh::Vec3f> at;
  for (const Effect& e : h.l.effects.first(std::min(s.effects_seen, h.l.effects.size())))
    if (e.kind == EffectKind::explosion && e.code == h.e.code) at.push_back(e.at);
  return at;
}

bool q1_effect(FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out) {
  if (stage != FxStage::blast || h.e.kind != EffectKind::explosion) return false;
  if (h.e.code == kSpawnBlast && s.on.monsters) {
    spawn_burst(h, s, t, out);
    return true;
  }
  if (h.e.code != 12) return false;
  if (s.on.explosions && s.on.monsters) {
    burn_blast(h.l, s, h.e.at, coloured_blast(h.e.colour), t, out, coloured_before(h, s));
    return true;
  }
  if (!throw_scripted(s, "explosion2", h.p, kUp, 1, -1e9, t, out))
    fx::explosion2(h.p, h.e.colour, h.e.count, s.seed++, first_shades(s), &out.births);
  s.lit.push_back({engine_point(h.e.at), t, h.e.at, true});  // its light, no sprite
  return true;
}

// A spawn is made of what a vore throws, and burns as it does.
void q1_blast_says(const FxState& s, const FxScene& /*l*/, int code, BlastSays& out) {
  out.known = code == kSpawnBlast && s.on.monsters;
  if (out.known) out.of = fx::BlastOf::void_ball;
}

}  // namespace

extern const FxModule q1_fx_module;
const FxModule q1_fx_module = [] {
  FxModule row = no_fx();  // every other effect answers "not its own"
  row.id = "q1";
  row.of_programs = true;
  row.effect = &q1_effect;
  row.body_sounds = {
      .thud = "zombie/z_fall.wav", .wet = "zombie/z_miss.wav", .clatter = "weapons/tink1.wav"};
  row.blast_says = &q1_blast_says;
  return row;
}();

}  // namespace shooters_edge::client
