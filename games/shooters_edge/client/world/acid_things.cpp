// The things in a slime followed frame to frame (acid_things.hpp): each one's speed, how long it
// has been in, what of it goes through the surface, and the shots that do.
//
// ge:summary Things in a slime followed by number: in, out, soaked, and the strikes on its surface
// ge:keywords watch_acid acid slime contact resident entry strike blast matter_of_model
// ge:skill shooter water
// ge:test tests/shooters_edge_acid_things_test.cpp
#include "shooters_edge/client/world/acid_things.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace shooters_edge::client {

namespace {

using ge::water::Contact;
using ge::water::Matter;

constexpr double kGapS = 0.5;      // a clock further on than this is a jump: everything resident
constexpr double kResidentS = 20;  // how long a resident has been eaten at when it is first seen
constexpr double kNewShare = 0.8;  // of the reach: a thing turning up nearer than this is new
constexpr double kHandedM = 0.7;   // a thing turning up this near one that was in goes on from it
constexpr double kStaysM = 0.05;   // this much over the surface is still in it (a bobbing thing)
constexpr double kDeepestM = 2.5;  // this far under it, over its own height, nothing shows
constexpr double kBodySpeed = 5;   // m/s: a body jumping in, `push` 1
constexpr double kBodyRadius = 0.34;
constexpr double kFastest = 2.5, kHardest = 2;  // a bolt at 50 m/s hits by its size
constexpr double kLeapMs = 0.8;   // rising faster than this out of it throws some of it up
constexpr double kNewPush = 0.4;  // a new thing's, its speed not known
constexpr double kBlastOver = 1.2, kBlastUnder = 1.5;  // m: a blast this near the surface hits it
constexpr double kBlastAside = 0.7;                    // m: and this far past its edge
constexpr double kHeldGapS = 0.3;                      // a bolt off longer than this strikes anew
constexpr double kToldS = 1.5;
constexpr int kMostShots = 12;  // a frame's lines told, at most (a shotgun or two)

// A wader's numbers (render/liquid_wade.hpp: his entity + 1), the players' entities.
constexpr int kWaderEntities = 64;

bool has(std::string_view name, std::string_view part) {
  return name.find(part) != std::string_view::npos;
}

double in(double v, double lo, double hi) { return std::clamp(v, lo, hi); }

// The slime a piece at (x, z) from `lo` to `hi` is in; `was`: the body it was in.
const AcidPool* pool_round(std::span<const AcidPool> pools, const AcidMap& map, double x, double z,
                           double lo, double hi, int was) {
  for (const AcidPool& p : pools) {
    const double top = p.level + (p.body == was ? kStaysM : 0);
    if (x < p.box[0] || x > p.box[2] || z < p.box[1] || z > p.box[3] || lo >= top || hi < p.floor)
      continue;
    if (p.level - lo > hi - lo + kDeepestM) continue;
    // The middle of what is under the surface, by the map's own word.
    const double at[3] = {x, 0.5 * (lo + std::min(hi, p.level)) - (lo >= p.level ? kStaysM : 0), z};
    if (map.wet != nullptr && !map.wet(map.ctx, at)) continue;
    return &p;
  }
  return nullptr;
}

uint32_t seed_of(uint64_t id, double t) {
  return uint32_t(id) * 2654435761u ^ uint32_t(int64_t(t * 1000));
}

double push_of(const double v[3], double radius) {
  const double fast = std::max(-v[1], 0.35 * std::sqrt(v[0] * v[0] + v[2] * v[2]));
  return in(std::min(fast / kBodySpeed, kFastest) * in(radius / kBodyRadius, 0.1, 1.4), 0.05,
            kHardest);
}

// Told in the last moments already (and again now).
bool told_before(AcidWatch& w, uint64_t key, double within, double t) {
  if (key == 0) return false;
  for (AcidWatch::Told& k : w.told) {
    if (k.key != key) continue;
    const bool before = t - k.t <= within;
    k.t = t;
    return before;
  }
  w.told.push_back({key, t});
  return false;
}

void take_blast(AcidWatch& w, std::span<const AcidPool> pools, const AcidMap& map,
                const LiquidStrike& s, double t) {
  for (const AcidPool& p : pools) {
    const double over = s.to[1] - p.level;
    if (over > kBlastOver || over < -kBlastUnder) continue;
    const double at[3] = {in(s.to[0], p.box[0], p.box[2]), p.level,
                          in(s.to[2], p.box[1], p.box[3])};
    if (std::hypot(at[0] - s.to[0], at[2] - s.to[2]) > kBlastAside) continue;
    const double under[3] = {at[0], p.level - kStaysM, at[2]};
    if (map.wet != nullptr && !map.wet(map.ctx, under)) continue;
    if (told_before(w, s.key, kToldS, t)) return;
    const double fall = 1 - std::abs(over) / (over > 0 ? kBlastOver : kBlastUnder);
    const double push = s.push * (0.25 + 0.75 * fall);
    Contact c;
    c.body = p.body;
    c.x = at[0], c.z = at[2];
    c.depth = in(-over, 0.05, 0.6);
    c.y = p.level - c.depth;
    c.vy = -1;
    c.radius = s.radius;
    c.push = push;
    c.matter = s.matter;
    w.contacts.push_back(c);
    w.entries.push_back(
        {.body = p.body, .at = {at[0], at[1], at[2]}, .strength = push, .seed = seed_of(s.key, t)});
    return;
  }
}

bool take_line(AcidWatch& w, std::span<const AcidPool> pools, const AcidMap& map,
               const LiquidStrike& s, double t) {
  const AcidPool* best = nullptr;
  double first = 2, at[3] = {0, 0, 0};
  for (const AcidPool& p : pools) {
    if (s.from[1] <= p.level || s.to[1] >= p.level) continue;
    const double f = (s.from[1] - p.level) / (s.from[1] - s.to[1]);
    const double x = s.from[0] + f * (s.to[0] - s.from[0]);
    const double z = s.from[2] + f * (s.to[2] - s.from[2]);
    if (f >= first || x < p.box[0] || x > p.box[2] || z < p.box[1] || z > p.box[3]) continue;
    const double under[3] = {x, p.level - kStaysM, z};
    if (map.wet != nullptr && !map.wet(map.ctx, under)) continue;
    best = &p;
    first = f;
    at[0] = x, at[1] = p.level, at[2] = z;
  }
  if (best == nullptr) return false;
  if (map.clear != nullptr && !map.clear(map.ctx, s.from, at)) return false;
  const bool again =
      s.held != 0 ? told_before(w, ~s.held, kHeldGapS, t) : told_before(w, s.key, kToldS, t);
  if (again && s.held == 0) return false;
  Contact c;
  if (s.held != 0) c.id = uint64_t{2} << 40 | s.held;
  c.body = best->body;
  c.x = at[0], c.y = best->level - s.radius, c.z = at[2];
  c.vy = -1;
  c.radius = s.radius;
  c.depth = s.radius;
  c.height = 0.5;
  c.push = again ? 0 : s.push;
  c.matter = s.matter;
  w.contacts.push_back(c);
  if (!again)
    w.entries.push_back({.body = best->body,
                         .at = {at[0], at[1], at[2]},
                         .strength = s.push,
                         .seed = seed_of(s.held != 0 ? s.held : s.key, t)});
  return true;
}

}  // namespace

std::optional<Matter> matter_of_model(std::string_view path) {
  // The second generation's packs name a folder for each kind of thing.
  if (path.starts_with("models/")) {
    for (const std::string_view seen :
         {"/smoke", "explode", "/fire/", "/flash/", "/light", "/trapfx", "/dmspot", "/black/"})
      if (has(path, seen)) return std::nullopt;
    for (const std::string_view bolt : {"/laser", "/blaser", "/plas1", "models/proj/", "/segment"})
      if (has(path, bolt)) return has(path, "/flechette") ? Matter::metal : Matter::energy;
    if (has(path, "/debris")) return Matter::stone;
    for (const std::string_view flesh : {"/monsters/", "/deadbods/", "/c_head", "/loogy"})
      if (has(path, flesh)) return Matter::flesh;
    if (has(path, "gib"))
      return has(path, "/gear") || has(path, "metal") ? Matter::metal : Matter::flesh;
    return Matter::metal;  // items, weapons, ammunition, barrels, grenades, rockets
  }
  if (path.starts_with("players/")) return Matter::flesh;
  // The first generation's, one folder of short names.
  if (path.starts_with("maps/")) return Matter::metal;  // the boxes: ammunition and health
  const size_t slash = path.rfind('/');
  const std::string_view name = slash == path.npos ? path : path.substr(slash + 1);
  for (const std::string_view bolt : {"bolt", "beam", "laser.", "plasma", "k_spike", "w_spike",
                                      "lasrspik", "v_spike", "w_ball", "s_light", "s_expl"})
    if (name.starts_with(bolt)) return Matter::energy;
  for (const std::string_view stone : {"rubble", "lavaball", "lavarock", "fireball"})
    if (name.starts_with(stone)) return Matter::stone;
  for (const std::string_view metal :
       {"g_",      "v_",      "armor",    "backpack", "grenade",  "missile", "spik",
        "s_spike", "lspike",  "quaddama", "invisib",  "invulner", "suit",    "wetsuit",
        "mervup",  "rockup",  "proxbomb", "horn",     "empathy",  "shield",  "p_shield",
        "beltup",  "sphere",  "end",      "candle",   "lantern",  "flag",    "hook",
        "star",    "buzzsaw", "pendulum", "ctfmodel", "ctfbase",  "bit."})
    if (name.starts_with(metal)) return Matter::metal;
  if (has(name, "_key")) return Matter::metal;
  return Matter::flesh;
}

uint64_t strike_key(double t, const double at[3], uint64_t salt) {
  uint64_t h = 0x9e3779b97f4a7c15u ^ salt;
  for (const double v : {t, at[0], at[1], at[2]}) {
    h ^= std::bit_cast<uint64_t>(v);
    h *= 0xff51afd7ed558ccdu;
    h ^= h >> 33;
  }
  return h | 1;
}

uint64_t acid_id(int entity, int part) {
  if (part == 0 && entity > 0 && entity <= kWaderEntities) return uint64_t(entity) + 1;
  return uint64_t{1} << 40 | uint64_t(uint32_t(entity)) << 3 | uint64_t(part);
}

void watch_acid(AcidWatch& w, std::span<const AcidPool> pools, const AcidMap& map,
                std::span<const FigureBox> figures, std::span<const LiquidStrike> strikes,
                const double eye[3], double t_s) {
  w.contacts.clear();
  w.entries.clear();
  if (t_s == w.t) return;
  const double dt = t_s - w.t;
  const bool runs = dt > 0 && dt <= kGapS;
  if (!runs) {
    w.tracks.clear();
    w.told.clear();
  }
  w.t = t_s;
  std::erase_if(w.told, [&](const AcidWatch::Told& k) { return t_s - k.t > kToldS; });
  const size_t before = w.tracks.size();  // the tracks past these are this frame's
  for (const FigureBox& f : figures) {
    if (!f.matter) continue;
    for (int i = 0; i < f.parts; ++i) {
      const FigurePart& p = f.part[size_t(i)];
      const uint64_t id = acid_id(f.entity, i);
      // A second model on the same number (the weapon in a hand) is the same thing.
      if (std::any_of(w.tracks.begin() + std::ptrdiff_t(before), w.tracks.end(),
                      [id](const AcidWatch::Track& k) { return k.id == id; }))
        continue;
      const auto known = std::find_if(w.tracks.begin(), w.tracks.begin() + std::ptrdiff_t(before),
                                      [id](const AcidWatch::Track& k) { return k.id == id; });
      const bool had = known != w.tracks.begin() + std::ptrdiff_t(before);
      const double at[3] = {p.x, p.lo, p.z};
      AcidWatch::Track now;
      now.id = id;
      now.matter = *f.matter;
      std::copy(at, at + 3, now.at);
      const AcidPool* pool = pool_round(pools, map, p.x, p.z, p.lo, p.hi, had ? known->body : -1);
      now.body = pool != nullptr ? pool->body : -1;
      if (had)
        for (int a = 0; a < 3; ++a) now.v[a] = (at[a] - known->at[a]) / dt;
      double push = 0;
      if (pool != nullptr) {
        if (had && known->body >= 0) {
          now.soaked = known->soaked + dt;
        } else if (had) {
          push = push_of(now.v, p.radius);
        } else {
          // Not seen before: handed on from what lay there, new, or here all along.
          const AcidWatch::Track* from = nullptr;
          for (size_t k = 0; k < before && from == nullptr; ++k) {
            const AcidWatch::Track& o = w.tracks[k];
            if (o.body == now.body && o.matter == now.matter &&
                std::hypot(o.at[0] - at[0], o.at[1] - at[1], o.at[2] - at[2]) < kHandedM)
              from = &o;
          }
          const double far = std::hypot(at[0] - eye[0], at[1] - eye[1], at[2] - eye[2]);
          if (from != nullptr)
            now.soaked = from->soaked + dt;
          else if (runs && far < kNewShare * kAcidReachM)
            push = kNewPush * in(p.radius / kBodyRadius, 0.1, 1.4);
          else
            now.soaked = kResidentS;
        }
        Contact c;
        c.id = id;
        c.body = pool->body;
        c.x = p.x, c.y = p.lo, c.z = p.z;
        c.vx = now.v[0], c.vy = now.v[1], c.vz = now.v[2];
        c.radius = p.radius;
        c.depth = std::max(pool->level - p.lo, 0.01);
        c.height = std::max(p.hi - p.lo, 0.02f);
        c.push = push;
        c.matter = *f.matter;
        c.soaked = now.soaked;
        w.contacts.push_back(c);
      }
      const bool wades = id <= uint64_t(kWaderEntities) + 1;
      if (push > 0) {
        w.entries.push_back({.body = now.body,
                             .at = {p.x, pool->level, p.z},
                             .strength = push,
                             .wades = wades,
                             .matter = *f.matter,
                             .id = id,
                             .seed = seed_of(id, t_s)});
      } else if (pool == nullptr && had && known->body >= 0 && now.v[1] > kLeapMs) {
        const auto left = std::find_if(pools.begin(), pools.end(),
                                       [&](const AcidPool& q) { return q.body == known->body; });
        if (left != pools.end())
          w.entries.push_back(
              {.body = left->body,
               .at = {p.x, left->level, p.z},
               .strength =
                   in(now.v[1] / kBodySpeed * in(p.radius / kBodyRadius, 0.1, 1.4), 0.05, 1),
               .out = true,
               .wades = wades,
               .matter = *f.matter,
               .id = id,
               .seed = seed_of(id, t_s)});
      }
      w.tracks.push_back(now);
    }
  }
  w.tracks.erase(w.tracks.begin(), w.tracks.begin() + std::ptrdiff_t(before));
  int shots = 0;
  for (const LiquidStrike& s : strikes) {
    if (s.blast)
      take_blast(w, pools, map, s, t_s);
    else if (shots < kMostShots && take_line(w, pools, map, s, t_s))
      ++shots;
  }
}

}  // namespace shooters_edge::client
