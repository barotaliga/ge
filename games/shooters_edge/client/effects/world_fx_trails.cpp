// THE TRAILS LAID (client/effects/world_fx.hpp's `lay_trail`, `trail_line`, `barrel_wisp`): what
// flies says where it is each frame, and the engine's strands (render/strand.hpp) keep what it left
// behind: one thread of smoke or light a thing, never puffs. Which thing leaves which is here; the
// light on it and the water round it are the drawer's to add (world_draw_strands.cpp).
//
// - A MISSILE lays its strand by its entity under r_trails: a rocket's smoke, a grenade's, a
// glowing
//   shot's streak, the faint line of a nail. Its own bubbles under water are the strand's.
// - A ROUND too fast to see (a pellet, a bullet) leaves its whole line at once, one in three; cut
//   where it goes through a liquid's surface, so its air is faint and its water is a row of
//   bubbles.
// - A GUN just fired smokes at its barrel for a moment once it stops.
// - THE HELD BOLT (`land_bolt`): whether it lands on the map (its fingers crawl over the face) or
//   ends in the air at its full reach, and the water it boils along its way while it is in it.
//
// ge:summary Trails laid by what flies: missiles' strands, rounds' lines, a hot barrel's wisp
// ge:keywords trails strand lay_trail trail_line barrel_wisp rocket-smoke grenade nail bolt bubbles
// ge:keywords r_trails wisp hot-barrel smoke land_bolt boiled-water wet-bolt
// ge:skill render shooter
// ge:test tests/shooters_edge_trails_test.cpp
#include <algorithm>
#include <cmath>

#include "bsp/map.hpp"
#include "bsp/survey.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/face_hit.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;

using namespace detail::world_fx;

namespace {

// A rail's light: up to this many along its line, one each kRailLightEveryM.
constexpr int kRailLights = 6;
constexpr double kRailLightEveryM = 3, kRailLightM = 5, kRailLightLevel = 1.6, kRailLightS = 0.3;
constexpr int kEveryRound = 3;       // one round in this many leaves its line
constexpr float kLineFromU = 24;     // a line starts this far out of the eye it was fired from
constexpr double kWispFromS = 0.12;  // the barrel smokes from this long after its last flash
constexpr double kWispForS = 0.8;    // and for this long
constexpr int kWispKey = -1;         // the wisp's own strand, no entity's
constexpr float kLandU = 8;          // a bolt's face is looked for from this far before its end
constexpr double kBoilEveryS = 0.1;  // a bolt in water boils a line of it this often

const gr::StrandLook* look(std::string_view id) { return gr::strand_look(id); }

bool in_liquid(const ge::bsp::Map& m, const sh::Vec3f& at) {
  const float p[3] = {at.x, at.y, at.z};
  const ge::bsp::Cell c = ge::bsp::cell_at(m, p);
  return c == ge::bsp::Cell::water || c == ge::bsp::Cell::slime;
}

}  // namespace

const gr::StrandLook* missile_strand(const Missile& m) {
  static const gr::StrandLook* const kFuse = look("strand.fuse");
  static const gr::StrandLook* const kRocket = look("strand.rocket");
  static const gr::StrandLook* const kGrenade = look("strand.grenade");
  static const gr::StrandLook* const kBolt = look("strand.bolt");
  static const gr::StrandLook* const kPlasma = look("strand.plasma");
  static const gr::StrandLook* const kNail = look("strand.nail");
  if (m.fuse) return kFuse;
  if (m.plasma) return kPlasma;
  if (m.bolt || (m.q2_mark != 0 && m.tint != 0)) return kBolt;
  if (m.bfg || m.q2_mark != 0 || m.q2_spin) return nullptr;  // the game's own glows
  if (m.rocket) return m.grenade ? kGrenade : kRocket;
  return kNail;
}

void lay_trail(FxFrame& out, int key, const gr::StrandLook& strand, const double at[3],
               uint32_t tint) {
  TrailPoint p;
  p.key = key;
  p.look = &strand;
  for (int k = 0; k < 3; ++k) p.at[k] = at[k];
  p.tint = tint;
  out.trails.push_back(p);
}

void trail_line(const FxScene& l, const gr::StrandLook& strand, const sh::Vec3f& from,
                const sh::Vec3f& to, uint32_t seed, FxFrame& out, uint32_t tint) {
  const auto push = [&](const sh::Vec3f& a, const sh::Vec3f& b, bool wet) {
    TrailLine t;
    t.look = &strand;
    put(engine_point(a), t.from);
    put(engine_point(b), t.to);
    t.seed = seed;
    t.tint = tint;
    t.wet = wet;
    out.trail_lines.push_back(t);
  };
  const ge::bsp::Map* m = l.map ? &l.map->bsp.map : nullptr;
  const bool wet_from = m != nullptr && in_liquid(*m, from);
  const bool wet_to = m != nullptr && in_liquid(*m, to);
  if (wet_from == wet_to) return push(from, to, wet_from);
  float lo = 0, hi = 1;  // the surface it goes through, halved to
  for (int i = 0; i < 12; ++i) {
    const float f = 0.5f * (lo + hi);
    (in_liquid(*m, ge::shooter::mad(from, f, to - from)) == wet_from ? lo : hi) = f;
  }
  const sh::Vec3f at = ge::shooter::mad(from, hi, to - from);
  push(from, at, wet_from);
  push(at, to, wet_to);
}

// Only what of the line runs under water: a fast round leaves bubbles there and nothing in the air.
static void lay_wet_line(const FxScene& l, const gr::StrandLook& strand, const sh::Vec3f& from,
                         const sh::Vec3f& to, uint32_t seed, FxFrame& out) {
  const size_t was = out.trail_lines.size();
  trail_line(l, strand, from, to, seed, out);
  out.trail_lines.erase(
      std::remove_if(out.trail_lines.begin() + std::ptrdiff_t(was), out.trail_lines.end(),
                     [](const TrailLine& a) { return !a.wet; }),
      out.trail_lines.end());
}

void rail_light(FxState& s, const sh::Vec3f& from, const sh::Vec3f& to, double t, uint32_t tint) {
  static const gr::StrandLook* const kRail = look("strand.rail");
  if (kRail == nullptr) return;
  double a[3], b[3];
  put(engine_point(from), a);
  put(engine_point(to), b);
  const double len = std::hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]);
  const int n = std::clamp(int(len / kRailLightEveryM), 1, kRailLights);
  LitGlow g;
  g.born = t;
  g.level = kRailLightLevel;
  g.glow.fade_s = kRailLightS;
  g.glow.radius_m = kRailLightM;
  for (int k = 0; k < 3; ++k)
    g.glow.rgb[k] = tint != 0 ? float(tint >> (16 - 8 * k) & 255) / 255 : kRail->glow[size_t(k)];
  for (int i = 0; i < n; ++i) {
    for (int k = 0; k < 3; ++k) g.glow.at[k] = a[k] + (b[k] - a[k]) * (i + 0.5) / n;
    s.glows.push_back(g);
  }
}

sh::Vec3f drawn_root(const FxState& s, const sh::Vec3f& from) {
  const OwnShots& own = s.own_shots;
  const sh::Vec3f off = from - own.eye;
  const bool his =
      own.on && own.to_muzzle && own.has_muzzle &&
      off.x * off.x + off.y * off.y + off.z * off.z < kOwnShotMuzzleU * kOwnShotMuzzleU;
  return his ? own.muzzle : from;
}

sh::Vec3f fired_root(const FxState& s, const sh::Vec3f& from, double t) {
  double at[3];
  put(engine_point(from), at);
  return leave_barrel(s, at, t, at) ? map_point({at[0], at[1], at[2]}) : drawn_root(s, from);
}

void round_line(const FxScene& l, FxState& s, const sh::Vec3f& from, const sh::Vec3f& at,
                FxFrame& out) {
  static const gr::StrandLook* const kPellet = look("strand.pellet");
  if (!s.on.trails || kPellet == nullptr || s.rounds++ % kEveryRound != 0) return;
  // The viewer's own from his drawn barrel, another's from a little out of his eye.
  const sh::Vec3f d = at - from;
  const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  if (len < 2 * kLineFromU) return;
  const sh::Vec3f drawn = drawn_root(s, from);
  const bool own = drawn.x != from.x || drawn.y != from.y || drawn.z != from.z;
  const sh::Vec3f root = own ? drawn : ge::shooter::mad(from, kLineFromU / len, d);
  lay_wet_line(l, *kPellet, root, at, s.seed++, out);
}

void barrel_wisp(FxState& s, bool drawn, bool flashing, const double muzzle_m[3], double t,
                 FxFrame& out) {
  static const gr::StrandLook* const kWisp = look("strand.wisp");
  if (flashing) s.fired_s = t;
  if (!s.on.trails || kWisp == nullptr || !drawn) return;
  const double since = t - s.fired_s;
  if (since < kWispFromS || since > kWispFromS + kWispForS) return;
  lay_trail(out, kWispKey, *kWisp, muzzle_m, 0);
}

void land_bolt(const FxScene& l, FxState& s, HeldBeam& b, double t, FxFrame& out) {
  static const gr::StrandLook* const kBoil = look("strand.bolt");
  const ge::bsp::Map* m = l.map ? &l.map->bsp.map : nullptr;
  const sh::Vec3f d = b.map_to - b.map_from;
  const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  b.wet = false;
  b.shot.lands = false;
  if (m == nullptr || len < 1) return;
  uint32_t texture = 0;
  sh::Vec3f n;
  ge::detail::SurfaceClass surface{};
  float light[3], st[2];
  // The face is looked for in the leaf just short of the end told, which an end past the wall would
  // put inside it: a second look starts from a hand back.
  const auto meets = [&](float back) {
    return face_hit(*m, ge::shooter::mad(b.map_to, -(kLandU + back) / len, d),
                    ge::shooter::mad(b.map_to, -back / len, d), &texture, &n, &surface, light, st);
  };
  b.shot.lands = (meets(0) || meets(kLandU)) && surface != ge::detail::SurfaceClass::sky;
  b.wet = in_liquid(*m, b.map_from) || in_liquid(*m, ge::shooter::mad(b.map_to, -kLandU / len, d));
  if (!b.wet || !s.on.trails || kBoil == nullptr || t - b.boiled_s < kBoilEveryS) return;
  b.boiled_s = t;
  lay_wet_line(l, *kBoil, drawn_root(s, b.map_from), b.map_to, s.seed++, out);
}

}  // namespace shooters_edge::client
