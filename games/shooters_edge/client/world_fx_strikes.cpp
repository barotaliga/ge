// A ROUND AND THE WALL IT STRUCK (client/world_fx.hpp's `strike_map`, `strike_effect`): a server's
// hit message carries little more than a point, so what the engine's strikes (render/strike.hpp)
// ask for is worked out here:
//
// - THE ROUND by the message: what the game said it was (Effect::round), else by its kind: a spike
//   a nail (a heavy one for the message of the big gun), a gunshot a pellet, or a bullet where the
//   message is Quake II's lone gunshot (`struck_round`).
// - THE WAY IT CAME: the line it was sent as; else the missile that flew at the point a frame ago
//   (a nail's own flight); else the eye of the player whose aim runs through it, the viewer first;
//   else square onto the face the message names, or from the eye. So a nail shot along a wall
//   ploughs its furrow and stands leaning, whoever shot it.
// - THE FACE it crosses there (face_hit): its normal, its stuff, the colour of its texture under
//   the round and the light lying on it.
//
// A message that stands for several pellets (a match's one gunshot a shot) has them spread as its
// gun spreads them, each traced to the wall it reaches: a blast across a corner marks both walls.
// A round that meets no face of the map hit something that moves (a door, a lift): it throws, and
// leaves no hole that would hang in the air when the door opens.
//
// ge:summary A round's hit on the map as an engine strike: its way, its face, colour and light
// ge:keywords strike strike_map strike_effect struck_round round-pellet round-nail round-bullet
// ge:keywords bullet-hole crater nail pellet shotgun nailgun spread wall hit r_hits r_decals
// ge:keywords hole_colour first_wall mover door
// ge:skill render shooter
// ge:test tests/shooters_edge_strikes_test.cpp
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

#include "brush/map.hpp"
#include "brush/srgb.hpp"
#include "brush/survey.hpp"
#include "brush/trace.hpp"
#include "core/math.hpp"
#include "detail/surfaces.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/client/face_hit.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_fx_internal.hpp"

namespace shooters_edge::client {

namespace gr = ge::render;

using namespace detail::world_fx;

namespace {

constexpr float kAimMissU = 40, kAimSpread = 0.16f;  // a shot this far off an aim is still its own
constexpr float kFlightMissU = 24;    // a missile's line this near the point is the round's
constexpr float kFlightAheadU = 400;  // and the point at most this far ahead of it
constexpr float kSpreadReachU = 2048;
// The spread of a message's pellets, rad each way: a single gun's, and the wide one of the double
// barrels (a message of more pellets than one barrel holds).
constexpr float kSpread[2] = {0.04f, 0.04f}, kWideSpread[2] = {0.14f, 0.08f};
constexpr int kOneBarrel = 6, kPelletsMost = 16;
constexpr float kPlate[3] = {0.16f, 0.15f, 0.14f};  // dull steel, linear
constexpr float kNearFaceU = 16;    // a face this near the point along an axis is the one hit
constexpr double kSparkHard = 0.7;  // a round this hard off metal lights the face it sparks on
// A hot round's light: held this far off the face, reaching this far (a great one's further),
// one light for all within kHotNearM. A moment's light reaching 3 m or less lights nothing
// (bsp.wgsl's kDlightMatchM), and one is as strong as its reach is long past that.
constexpr double kHotLightK = 1700;  // a hole this hot has one
constexpr double kHotLightOffM = 0.3, kHotReachM = 5, kGreatReachM = 9, kHotNearM = 0.6;
constexpr double kHotFlashS = 0.14, kGreatFlashS = 0.4, kHotGlowMostS = 1.2;
constexpr double kHotFlashLevel = 5, kHotGlowLevel = 2.2;
constexpr float kGreatHoleM = 0.3f;  // a crater this wide is a great ball's
// A saw's stream lights the room off metal: a warm lamp this far off the cut, a little longer than
// the tenth of a second between its strikes, so it burns on while the blade is held there.
constexpr double kSawLightOffM = 0.35, kSawLightM = 4.5, kSawLightS = 0.22, kSawLightLevel = 1.3;
constexpr float kWhiteHot[3] = {1.0f, 0.78f, 0.5f}, kEmberRgb[3] = {1.0f, 0.44f, 0.15f};
constexpr double kGlobeShare = 0.65;  // a blast's gas under water against its ball in the air
constexpr float kDeepestU = 4096;     // the water's surface looked for this far over a blast

// The mean colour of texture `index` (linear), off the pack's palette; kept a map. All below 0
// without the texture's pixels or a palette.
void wall_colour(FxState& s, const ge::brush::Map& m, uint32_t index, float out[3]) {
  out[0] = out[1] = out[2] = -1;
  if (const auto c = s.wall_colours.find(index); c != s.wall_colours.end()) {
    for (int k = 0; k < 3; ++k) out[k] = c->second[k];
    return;
  }
  std::array<float, 3> mean = {-1, -1, -1};
  if (index < m.textures.size() && !m.textures[index].indexed.empty() && s.palette.size() >= 768) {
    double sum[3] = {0, 0, 0};
    const std::vector<uint8_t>& px = m.textures[index].indexed;
    for (const uint8_t i : px)
      for (int k = 0; k < 3; ++k) {
        sum[k] += ge::brush::srgb_decode(s.palette[size_t(i) * 3 + size_t(k)]);
      }
    for (int k = 0; k < 3; ++k) mean[k] = static_cast<float>(sum[k] / double(px.size()));
  }
  s.wall_colours[index] = mean;
  for (int k = 0; k < 3; ++k) out[k] = mean[k];
}

// THE COLOUR WHERE A ROUND WENT IN: the texture's own texels round the point `st` (Vertex::st's
// kind) it struck, kHolePatch across and wrapping as the texture tiles, their mean in linear light
// through the palette; the whole texture's mean (`wall_colour`) where the map holds no pixels for
// it or its coordinates are not texels. So what a hit tears off a brick is the brick's, off the
// mortar the mortar's.
constexpr int kHolePatch = 4;  // texels: about a hole's width on a classic wall

void hole_colour(FxState& s, const ge::brush::Map& m, uint32_t index, const float st[2],
                 float out[3]) {
  const ge::brush::Texture* tex = index < m.textures.size() ? &m.textures[index] : nullptr;
  if (tex == nullptr || !m.st_texels || tex->width == 0 || tex->height == 0 ||
      tex->indexed.size() < size_t(tex->width) * tex->height || s.palette.size() < 768) {
    wall_colour(s, m, index, out);
    return;
  }
  const int w = static_cast<int>(tex->width), h = static_cast<int>(tex->height);
  const int x0 = static_cast<int>(std::floor(st[0])) - kHolePatch / 2;
  const int y0 = static_cast<int>(std::floor(st[1])) - kHolePatch / 2;
  double sum[3] = {0, 0, 0};
  for (int dy = 0; dy < kHolePatch; ++dy)
    for (int dx = 0; dx < kHolePatch; ++dx) {
      const int x = ((x0 + dx) % w + w) % w, y = ((y0 + dy) % h + h) % h;
      const uint8_t i = tex->indexed[size_t(y) * size_t(w) + size_t(x)];
      for (int k = 0; k < 3; ++k) {
        sum[k] += ge::brush::srgb_decode(s.palette[size_t(i) * 3 + size_t(k)]);
      }
    }
  for (int k = 0; k < 3; ++k) out[k] = static_cast<float>(sum[k] / (kHolePatch * kHolePatch));
}

// What the line from `from` to `at` struck.
struct Struck {
  uint32_t texture = 0;
  sh::Vec3f normal{0, 0, 1};
  ge::detail::SurfaceClass surface = ge::detail::SurfaceClass::unknown;
  float light[3] = {-1, -1, -1};
  float st[2] = {0, 0};
  sh::Vec3f on{0, 0, 0};
};

// The map's face there; the shot's own line first, else (a line that is only a guess passes the
// face by) the first met along the axes, one met from its front before any met from behind (a
// curved wall is met both ways).
bool face_there(const ge::brush::Map& m, const sh::Vec3f& from, const sh::Vec3f& at, Struck& f) {
  if (face_hit(m, from, at, &f.texture, &f.normal, &f.surface, f.light, f.st, &f.on)) return true;
  bool found = false;
  for (int axis = 0; axis < 3; ++axis)
    for (const float sign : {-1.0f, 1.0f}) {
      sh::Vec3f back = at;
      (axis == 0 ? back.x : axis == 1 ? back.y : back.z) += sign * kNearFaceU;
      Struck met;
      bool behind = false;
      if (!face_hit(m, back, at, &met.texture, &met.normal, &met.surface, met.light, met.st,
                    &met.on, &behind) ||
          (behind && found))
        continue;
      f = met;
      found = true;
      if (!behind) return true;
    }
  return found;
}

// The missile that flew at `at` a frame ago, a point behind it on its line into `from`.
bool flown_from(const FxState& s, const sh::Vec3f& at, sh::Vec3f& from) {
  float best = kFlightMissU;
  bool found = false;
  for (const auto* flights : {&s.flights, &s.flights_was})
    for (const auto& [id, f] : *flights) {
      if (f.grenade) continue;
      const float n = std::sqrt(f.dir.x * f.dir.x + f.dir.y * f.dir.y + f.dir.z * f.dir.z);
      if (n < 1e-3f) continue;
      const sh::Vec3f u = {f.dir.x / n, f.dir.y / n, f.dir.z / n};
      const sh::Vec3f d = at - f.at;
      const float along = d.x * u.x + d.y * u.y + d.z * u.z;
      if (along < -kFlightMissU || along > kFlightAheadU) continue;
      const sh::Vec3f off = ge::shooter::mad(d, -along, u);
      const float miss = std::sqrt(off.x * off.x + off.y * off.y + off.z * off.z);
      if (miss >= best) continue;
      best = miss;
      found = true;
      from = ge::shooter::mad(at, -64, u);
    }
  return found;
}

// Where the round of `e` came from (map units; see the file's head).
sh::Vec3f shot_from(const FxScene& l, const FxState& s, const Effect& e, const sh::Vec3f& eye_map) {
  // The message's own other end, if it has one: Quake II's hits name their point as both.
  const sh::Vec3f line = e.at - e.end;
  const bool ended = e.end.x != 0 || e.end.y != 0 || e.end.z != 0;
  if (ended && (line.x != 0 || line.y != 0 || line.z != 0)) return e.end;
  sh::Vec3f from = eye_map;
  const gr::StrikeRound& r = struck_round(e);
  if ((r.nail_m > 0 || r.melt > 0) && flown_from(s, e.at, from)) return from;
  const sh::Vec3f d = e.at - eye_map;
  const float far = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
  if (aimed_from(l, eye_map, e.at, std::max(kAimMissU, kAimSpread * far), from)) return from;
  if (e.way.x != 0 || e.way.y != 0 || e.way.z != 0) return ge::shooter::mad(e.at, 64, e.way);
  return eye_map;
}

// The first wall of the map from `from` to `to` (map units) into `at`; false: none.
bool first_wall(const FxScene& l, FxState& s, const sh::Vec3f& from, const sh::Vec3f& to,
                sh::Vec3f& at) {
  if (l.map == nullptr) return false;
  if (!l.map->bsp.world.models.empty()) {
    const sh::HullTrace tr = sh::trace_hull(l.map->bsp.world.models[0].hulls[0], from, to);
    at = tr.endpos;
    return !tr.startsolid && tr.fraction < 1;
  }
  const ge::brush::Map& m = l.map->bsp.map;
  if (s.limb_map != &m || s.limb_brushes == nullptr) {
    s.limb_brushes = std::make_shared<ge::brush::BrushTracer>(m);
    s.limb_map = &m;
  }
  constexpr int32_t kSolid = 1;  // both brush families' solid contents
  const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z}, point[3] = {0, 0, 0};
  const ge::brush::Trace tr = s.limb_brushes->trace(a, b, point, point, kSolid);
  at = {tr.end[0], tr.end[1], tr.end[2]};
  return !tr.start_solid && tr.fraction < 1;
}

// The face `f` a hit met told to it: its surface, its colour and the light on it, the floor under
// it, the water it is in. Not `fixed`: a mover's, or none.
void meet_face(const FxScene& l, FxState& s, const Struck& f, bool fixed, const sh::Vec3f& from,
               RoundHit& h) {
  const ge::brush::Map* map = l.map ? &l.map->bsp.map : nullptr;
  h.strike.surface = gr::strike_surface(ge::detail::surface_name(f.surface));
  h.strike.wall[0] = h.strike.wall[1] = h.strike.wall[2] = -1;
  if (fixed) {
    hole_colour(s, *map, f.texture, f.st, h.strike.wall);
    h.texture = f.texture;
  }
  for (int k = 0; k < 3; ++k) h.strike.light[k] = f.light[k] >= 0 ? 2 * f.light[k] : -1;
  if (map == nullptr) return;
  h.strike.floor_y = wall_floor_under(*l.map, f.on, f.normal, from);
  const sh::Vec3f out_of = fixed ? f.on + f.normal : f.on;
  const float p[3] = {out_of.x, out_of.y, out_of.z};
  const ge::brush::Cell c = ge::brush::cell_at(*map, p);
  h.strike.wet = c == ge::brush::Cell::water || c == ge::brush::Cell::slime;
}

// A hot round lights the room where it lands: a flash in its own colour, then its hole's glow,
// weaker and orange, for as long as it is seen to cool.
void hot_light(FxState& s, const gr::StrikeRound& r, const double at[3], const double normal[3],
               double t) {
  if (r.heat_k < kHotLightK) return;
  const bool great = r.crater_m > kGreatHoleM;
  LitGlow g;
  g.born = t;
  for (int k = 0; k < 3; ++k) {
    g.glow.at[k] = at[k] + normal[k] * kHotLightOffM;
    g.glow.rgb[k] = r.melt > 0 ? r.glow[k] : kWhiteHot[k];
  }
  g.glow.radius_m = great ? kGreatReachM : kHotReachM;
  g.glow.fade_s = great ? kGreatFlashS : kHotFlashS;
  g.level = kHotFlashLevel;
  light_glow(s, g, kHotNearM);
  std::copy(kEmberRgb, kEmberRgb + 3, g.glow.rgb);
  g.glow.fade_s = std::min(double(r.heat_s), kHotGlowMostS);
  g.level = kHotGlowLevel;
  light_glow(s, g, kHotNearM);
}

// THE SAW'S CUT (`StrikeRound::cut_m`) `h`, the blade upright in the view along `ahead` (map
// units): its teeth travel in the blade's own plane along the face, down a wall and toward whoever
// holds it on a floor, and off metal its sparks light the room.
void steer_saw(FxState& s, const sh::Vec3f& ahead, double t, RoundHit& h) {
  const float flat = std::sqrt(ahead.x * ahead.x + ahead.y * ahead.y);
  const sh::Vec3f right =
      flat > 1e-3f ? sh::Vec3f{ahead.y / flat, -ahead.x / flat, 0} : sh::Vec3f{1, 0, 0};
  double side[3];
  engine_dir(right, side);
  const double* n = h.strike.normal;
  const double way[3] = {n[1] * side[2] - n[2] * side[1], n[2] * side[0] - n[0] * side[2],
                         n[0] * side[1] - n[1] * side[0]};
  const double len = std::sqrt(way[0] * way[0] + way[1] * way[1] + way[2] * way[2]);
  if (len > 1e-3)  // a wall met edge on keeps the line's own way
    for (int k = 0; k < 3; ++k) h.strike.dir[k] = way[k] / len;
  if (!s.on.hits || h.strike.wet || h.strike.surface == nullptr || h.strike.surface->id != "metal")
    return;
  LitGlow g;
  g.born = t;
  for (int k = 0; k < 3; ++k) {
    g.glow.at[k] = h.strike.at[k] + n[k] * kSawLightOffM;
    g.glow.rgb[k] = kWhiteHot[k];
  }
  g.glow.radius_m = kSawLightM;
  g.glow.fade_s = kSawLightS;
  g.level = kSawLightLevel;
  light_glow(s, g, kHotNearM);
}

}  // namespace

const gr::StrikeRound& struck_round(const Effect& e) {
  static const gr::StrikeRound* const kPellet = gr::strike_round("round.pellet");
  static const gr::StrikeRound* const kBullet = gr::strike_round("round.bullet");
  static const gr::StrikeRound* const kNail = gr::strike_round("round.nail");
  static const gr::StrikeRound* const kSpike = gr::strike_round("round.spike");
  if (!e.round.empty())
    if (const gr::StrikeRound* said = gr::strike_round(e.round); said != nullptr) return *said;
  // The big gun's nails: the message's own code, or its count of two.
  if (e.kind == EffectKind::spike) return e.code == 1 || e.count > 1 ? *kSpike : *kNail;
  constexpr int kShotgunCode = 4;  // Quake II's message of a pellet; its bullets have others
  return e.q2_specks > 0 && e.code != kShotgunCode ? *kBullet : *kPellet;
}

bool strike_map(const FxScene& l, FxState& s, const sh::Vec3f& from, const sh::Vec3f& at,
                const gr::StrikeRound& round, double t, FxFrame& out) {
  using ge::detail::SurfaceClass;
  portal_round(s, from, at, round, out);
  if (!s.on.hits && !s.on.decals) return false;
  RoundHit h;
  h.round = round;
  engine_dir(at - from, h.strike.dir);
  Struck f;
  const ge::brush::Map* map = l.map ? &l.map->bsp.map : nullptr;
  const bool fixed = map != nullptr && face_there(*map, from, at, f);
  if (fixed && (f.surface == SurfaceClass::sky || f.surface == SurfaceClass::liquid)) return false;
  if (fixed) {
    engine_dir(f.normal, h.strike.normal);
  } else {
    for (int k = 0; k < 3; ++k) h.strike.normal[k] = -h.strike.dir[k];
    f.on = at;
  }
  if (!fixed || !s.on.decals) h.round.crater_m = h.round.nail_m = h.round.cut_m = 0;
  if (!s.on.hits) h.round.throws = 0;
  put(engine_point(f.on), h.strike.at);
  meet_face(l, s, f, fixed, from, h);
  if (!fixed) {  // armour, or a door's plate: it rings and sparks, and nothing breaks off it
    h.strike.surface = gr::strike_surface(ge::detail::surface_name(SurfaceClass::metal));
    for (int k = 0; k < 3; ++k) h.strike.wall[k] = kPlate[k];
    f.surface = SurfaceClass::metal;
  }
  h.strike.born_s = t;
  h.strike.seed = s.seed++;
  if (s.on.hits && !h.strike.wet) {
    if (h.round.melt <= 0 && h.round.hard >= kSparkHard && f.surface == SurfaceClass::metal) {
      ge::camera::Vec3 off;  // its sparks' flick on the face round it
      off.x = h.strike.at[0] + h.strike.normal[0] * 0.1;
      off.y = h.strike.at[1] + h.strike.normal[1] * 0.1;
      off.z = h.strike.at[2] + h.strike.normal[2] * 0.1;
      s.sparked.push_back({off, t, f.on});
    }
    // A blade's cut is lit by its sparks (steer_saw), not by a hot hole.
    if (fixed && round.cut_m <= 0) hot_light(s, h.round, h.strike.at, h.strike.normal, t);
  }
  out.strikes.push_back(h);
  return true;
}

void strike_blast_mark(const FxScene& l, FxState& s, const gr::Blast& blast, const sh::Vec3f& boom,
                       const sh::Vec3f& on, FxFrame& out) {
  using ge::detail::SurfaceClass;
  RoundHit h;
  if (!s.on.decals || l.map == nullptr || !gr::strike_blast(blast, h.strike)) return;
  Struck f;
  if (!face_there(l.map->bsp.map, boom, on, f)) return;  // a mover keeps no crater
  if (f.surface == SurfaceClass::sky || f.surface == SurfaceClass::liquid) return;
  // On the face itself: the blast goes off a little way out from it.
  put(engine_point(f.on), h.strike.at);
  engine_dir(f.normal, h.strike.normal);
  for (int k = 0; k < 3; ++k) h.strike.dir[k] = -h.strike.normal[k];
  h.round = *h.strike.round;
  meet_face(l, s, f, true, boom, h);
  out.strikes.push_back(h);
}

bool blast_under_water(const FxScene& l, FxState& s, const gr::Blast& blast, const double* normal,
                       double t, FxFrame& out) {
  if (l.map == nullptr) return false;
  const ge::brush::Map& map = l.map->bsp.map;
  const auto in_water = [&map](const sh::Vec3f& at) {
    const float p[3] = {at.x, at.y, at.z};
    const ge::brush::Cell c = ge::brush::cell_at(map, p);
    return c == ge::brush::Cell::water || c == ge::brush::Cell::slime;
  };
  const double radius = kGlobeShare * gr::look_of(blast).radius_m * blast.scale;
  gr::GasGlobe g;
  for (int k = 0; k < 3; ++k)
    g.at[k] = blast.at[k] + (normal != nullptr ? normal[k] * radius * 0.5 : 0);
  // Told at the globe's middle: the blast itself may be just inside what it struck.
  const sh::Vec3f middle = map_point({g.at[0], g.at[1], g.at[2]});
  if (!in_water(middle)) return false;
  // The surface over it: by strides up out of the water, then halved down on.
  float wet = 0, dry = 0;
  while (dry < kDeepestU && in_water({middle.x, middle.y, middle.z + dry})) wet = dry, dry += 32;
  for (int i = 0; i < 6; ++i) {
    const float mid = (wet + dry) / 2;
    (in_water({middle.x, middle.y, middle.z + mid}) ? wet : dry) = mid;
  }
  g.radius_m = radius;
  g.surface_y = g.at[1] + double(wet) * ge::brush::kUnitM;
  g.born_s = t;
  g.seed = blast.seed;
  out.globes.push_back(g);
  WetFlash flash;
  flash.born = t;
  if (effects::blast_light(blast, blast.born_s, &flash.light)) s.wet_flashes.push_back(flash);
  return true;
}

void strike_effect(const FxScene& l, FxState& s, const Effect& e, const sh::Vec3f& eye_map,
                   double t, FxFrame& out, const gr::StrikeRound* as) {
  const gr::StrikeRound& round = as != nullptr ? *as : struck_round(e);
  const sh::Vec3f from = shot_from(l, s, e, eye_map);
  const bool met = strike_map(l, s, from, e.at, round, t, out);
  if (round.cut_m > 0) {  // a blade held to it: no round flew
    if (met) steer_saw(s, e.at - from, t, out.strikes.back());
    return;
  }
  const bool line = round.nail_m <= 0 && round.melt <= 0;  // a pellet or a bullet: too fast to see
  if (line) round_line(l, s, from, e.at, out);
  if (e.kind == EffectKind::spike || e.count <= 1) return;
  // The other pellets of the shot this message stands for, round the one it names.
  const float* spread = e.count > kOneBarrel ? kWideSpread : kSpread;
  sh::Vec3f fwd = e.at - from;
  const float far = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
  if (far < 1e-3f) return;
  fwd = {fwd.x / far, fwd.y / far, fwd.z / far};
  const float flat = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y);
  const sh::Vec3f right =
      flat > 1e-3f ? sh::Vec3f{fwd.y / flat, -fwd.x / flat, 0} : sh::Vec3f{1, 0, 0};
  const sh::Vec3f up = {right.y * fwd.z - right.z * fwd.y, right.z * fwd.x - right.x * fwd.z,
                        right.x * fwd.y - right.y * fwd.x};
  for (int i = 1; i < std::min(e.count, kPelletsMost); ++i) {
    const uint32_t h = s.seed++ * 2654435761u;
    const float u = (float(h & 0xffu) / 127.5f - 1) * spread[0];
    const float v = (float(h >> 16 & 0xffu) / 127.5f - 1) * spread[1];
    const sh::Vec3f way = fwd + ge::shooter::mad({up.x * v, up.y * v, up.z * v}, u, right);
    sh::Vec3f at;
    if (first_wall(l, s, from, ge::shooter::mad(from, kSpreadReachU, way), at))
      if (strike_map(l, s, from, at, round, t, out)) round_line(l, s, from, at, out);
  }
}

}  // namespace shooters_edge::client
