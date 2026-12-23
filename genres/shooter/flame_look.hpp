// THROWN FIRE AND SHOCK WEAPONS AS THE ENGINE DRAWS THEM: a shooter's own flames (flame_stream.hpp)
// handed to the engine's fire (particles/thrown_fire.hpp), and its bodies and its map to the
// engine's seeking lightning (particles/seeking_bolt.hpp). A weapon that throws either gets the
// look with these few lines; what it hurts stays with its rules.
//
//   FlameLook look{fire_look, metres};                         a unit of the map in metres
//   clear_fire(look.drawn);                                    each frame
//   for (FlameJet& jet : stream.jets) draw_jet(look, jet, stream.now, eye);
//   ... render/thrown_look.hpp's fire_sprites(look.drawn, sprites, eye.at, 1, out)
//
//   begin_shocks(s);                                           each frame
//   shock_marks(s, shot, law, foes, sweep, now)                each weapon that fires in it
//   end_shocks(s);                                             one let go forgets its marks
//
// THE GUN THE PLAYER SEES is lower or further aside than the place the rules fire from: with
// `at_muzzle` a jet starts at `muzzle` and is back on its true way `muzzle_fade_m` out.
//
// `draw_jet` also drops the flames the look has joined to a neighbour, so it is for the CLIENT'S
// own stream, never for the one that judges. The engine's frame is metres with y up: `engine_at`
// is a map's place there (its z up, its y ahead). Header only.
//
// ge:summary A shooter's flames as the engine's fire, its bodies and map as its lightning's marks
// ge:keywords flamethrower flame_look draw_jet flame_parts drop_joined thrown-fire fire-look
// ge:keywords shock-weapon tesla lightning seeking-bolt shock_marks shock-foes seek-trace
// ge:keywords from_muzzle jet-from-gun
// ge:skill shooter render
// ge:test tests/shooter_flame_look_test.cpp
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "core/prng.hpp"
#include "particles/seeking_bolt.hpp"
#include "particles/thrown_fire.hpp"
#include "shooter/flame_stream.hpp"
#include "shooter/vec.hpp"

namespace ge::shooter {

inline void engine_at(Vec3f p, double metres, double out[3]) {
  out[0] = static_cast<double>(p.x) * metres;
  out[1] = static_cast<double>(p.z) * metres;
  out[2] = static_cast<double>(p.y) * metres;
}

inline Vec3f map_at(const double p[3], double metres) {
  return {static_cast<float>(p[0] / metres), static_cast<float>(p[2] / metres),
          static_cast<float>(p[1] / metres)};
}

// A jet's flames as the engine's parts, the newest first.
inline void flame_parts(const FlameJet& jet, double metres,
                        std::vector<ge::particles::FirePart>& out) {
  constexpr double kTurn = 6.283185307179586;
  out.clear();
  for (auto f = jet.flames.rbegin(); f != jet.flames.rend(); ++f) {
    ge::particles::FirePart& p = out.emplace_back();
    engine_at(f->at, metres, p.at);
    double way[3];
    engine_at(f->way, 1, way);
    for (int k = 0; k < 3; ++k) p.way[k] = static_cast<float>(way[k]);
    p.size = static_cast<float>(static_cast<double>(flame_width(jet.law, *f)) * metres);
    p.age_s = flame_age(*f);
    p.burnt = std::clamp(p.age_s / flame_life(jet.law, f->force), 0.0f, 1.0f);
    // By the moment it was lit, so a flame keeps its turn for its life.
    core::Rng roll{static_cast<uint32_t>(std::llround(f->lit * 1e4)) * 2654435761u};
    p.roll = static_cast<float>(core::next(roll) * kTurn);
  }
}

// How long the jet's nozzle has been let go, below 0 while it burns.
inline double let_go_s(const FlameJet& jet, double now) {
  return jet.open ? -1 : now - jet.told_at;
}

// The flames the look joined to a neighbour (`joined` counts from the newest) gone from the jet.
inline void drop_joined(FlameJet& jet, std::span<const uint32_t> joined) {
  if (joined.empty()) return;
  const size_t had = jet.flames.size();
  size_t at = 0;
  std::erase_if(jet.flames, [&](const Flame&) {
    const auto from_newest = static_cast<uint32_t>(had - 1 - at++);
    return std::find(joined.begin(), joined.end(), from_newest) != joined.end();
  });
}

struct FlameLook {
  ge::particles::FireLook look;
  double metres = 0.025;  // one of the map's units
  ge::particles::FireDrawn drawn;
  std::vector<ge::particles::FirePart> parts;  // the last jet's, for its lights (fire_hearts)
  bool at_muzzle = false;  // the next jet starts at `muzzle` (the engine's frame)
  double muzzle[3] = {0, 0, 0};
  double muzzle_fade_m = 6.4;
};

// The parts moved so the jet leaves `l.muzzle`: whole at the nozzle, square to the way it points.
inline void from_muzzle(FlameLook& l, const FlameJet& jet) {
  double nozzle[3], way[3], shift[3], along = 0;
  engine_at(jet.told.at, l.metres, nozzle);
  engine_at(jet.told.way, 1, way);
  for (int k = 0; k < 3; ++k) along += (l.muzzle[k] - nozzle[k]) * way[k];
  for (int k = 0; k < 3; ++k) shift[k] = l.muzzle[k] - nozzle[k] - along * way[k];
  for (ge::particles::FirePart& p : l.parts) {
    double far = 0;
    for (int k = 0; k < 3; ++k) far += (p.at[k] - nozzle[k]) * (p.at[k] - nozzle[k]);
    const double gone = std::min(1.0, std::sqrt(far) / l.muzzle_fade_m);
    const double kept = (1 - gone) * (1 - gone) * (1 + 2 * gone);
    for (int k = 0; k < 3; ++k) p.at[k] += shift[k] * kept;
  }
}

inline void draw_jet(FlameLook& l, FlameJet& jet, double now, const ge::particles::FireEye& eye) {
  flame_parts(jet, l.metres, l.parts);
  if (l.at_muzzle) from_muzzle(l, jet);
  ge::particles::draw_fire(l.look, l.parts, eye, let_go_s(jet, now), l.drawn);
  drop_joined(jet, l.drawn.joined);
}

// A SHOCK WEAPON'S LIGHTNING. A body it may strike: alive and of another side, by the game's rule.
struct ShockFoe {
  int32_t id = 0;
  Vec3f at;
};

struct ShockShot {
  int32_t holder = 0;  // whose weapon: one seeker each
  Vec3f from;          // where the bolts leave
  Vec3f bearer;        // the holder's place
  Vec3f aim;           // length one
};

struct ShockSource {
  int32_t holder = 0;
  ge::particles::Seeker seeker;
  bool fired = false;  // in this frame
};

struct Shocks {
  std::vector<ShockSource> sources;
  std::vector<ge::particles::SeekFoe> foes;  // scratch
  double metres = 0.025;
};

inline void begin_shocks(Shocks& s) {
  for (ShockSource& o : s.sources) o.fired = false;
}
inline void end_shocks(Shocks& s) {
  std::erase_if(s.sources, [](const ShockSource& o) { return !o.fired; });
}

// Where the shot's bolts end at `now`, in the engine's frame. `sweep(from, to)` answers a FlameHit
// for a line through the map with no body in it.
template <class Sweep>
const ShockSource& shock_marks(Shocks& s, const ShockShot& shot, const ge::particles::SeekLaw& law,
                               std::span<const ShockFoe> foes, Sweep&& sweep, double now) {
  auto it = std::find_if(s.sources.begin(), s.sources.end(),
                         [&](const ShockSource& o) { return o.holder == shot.holder; });
  if (it == s.sources.end()) {
    s.sources.push_back({.holder = shot.holder,
                         .seeker = ge::particles::make_seeker(static_cast<uint32_t>(shot.holder))});
    it = std::prev(s.sources.end());
  }
  it->fired = true;
  s.foes.clear();
  for (const ShockFoe& f : foes) {
    if (f.id == shot.holder) continue;
    ge::particles::SeekFoe& to = s.foes.emplace_back();
    to.id = static_cast<uint32_t>(f.id);
    engine_at(f.at, s.metres, to.at);
  }
  ge::particles::SeekSource source;
  engine_at(shot.from, s.metres, source.from);
  engine_at(shot.bearer, s.metres, source.bearer);
  engine_at(shot.aim, 1, source.aim);
  source.foes = s.foes;
  const double metres = s.metres;
  const ge::particles::SeekTrace trace = [&sweep, metres](const double from[3],
                                                          const double to[3]) {
    const FlameHit hit = sweep(map_at(from, metres), map_at(to, metres));
    ge::particles::SeekHit h;
    h.fraction = hit.solid ? 0 : static_cast<double>(hit.share);
    if (h.fraction < 1) engine_at(hit.normal, 1, h.normal);
    h.open = hit.sky;
    return h;
  };
  ge::particles::seek_bolts(law, source, trace, now, it->seeker);
  return *it;
}

}  // namespace ge::shooter
