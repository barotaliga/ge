// What flies in the world's effects (world_fx.hpp): the monsters' missiles, the eye's aim turning,
// the pieces of a body bleeding, the game's own round its models, and the missiles' trails, glows
// and lights.
//
// ge:summary The world's effects of what flies: monsters' missiles, gibs bleeding, trails, rocket
// ge:summary lights
// ge:keywords world-fx monster_missiles missiles trails rocket-glow haze bleeding gibs flies
// ge:skill render shooter
#include "bsp/srgb.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"

#include <algorithm>
#include <array>
#include <cmath>

#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "camera/pose.hpp"
#include "core/math.hpp"
#include "core/prng.hpp"
#include "detail/receivers.hpp"
#include "detail/surfaces.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "shooter/hull.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/enhance/weapons.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/held/fuse.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/face_hit.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace shooters_edge::client {

namespace fx = shooters_edge::effects;

using namespace detail::world_fx;

namespace {

// The specks thrown from here on taken back when this goes out of scope while `on` (a trail the
// game's switch leaves out).
struct BirthsCut {
  fx::Particles& births;
  size_t keep = 0;
  bool on = false;
  BirthsCut(fx::Particles& b, bool cut) : births(b), keep(b.size()), on(cut) {}
  BirthsCut(const BirthsCut&) = delete;
  BirthsCut& operator=(const BirthsCut&) = delete;
  ~BirthsCut() {
    // Shrinking never allocates; erase, unlike resize, is not one that may grow.
    if (on && births.size() > keep)
      births.erase(births.begin() + static_cast<std::ptrdiff_t>(keep), births.end());
  }
};

// The hot air a rocket's motor leaves (render/haze.hpp's preset).
const ge::render::HazeLook* const kRocketHaze = ge::render::haze_look("haze.rocket");

// What a monster's shot leaves along its way: a thread of what it is made of. A torn piece's are
// the drops its glob lets fall.
const ge::render::StrandLook* shot_strand(fx::MonsterShot kind) {
  static const ge::render::StrandLook* const kVenom = ge::render::strand_look("strand.venom");
  static const ge::render::StrandLook* const kFire = ge::render::strand_look("strand.fire");
  static const ge::render::StrandLook* const kVoid = ge::render::strand_look("strand.void");
  static const ge::render::StrandLook* const kEmber = ge::render::strand_look("strand.ember");
  static const ge::render::StrandLook* const kBolt = ge::render::strand_look("strand.bolt");
  switch (kind) {
    case fx::MonsterShot::acid:
      return kVenom;
    case fx::MonsterShot::flame:
      return kFire;
    case fx::MonsterShot::void_ball:
      return kVoid;
    case fx::MonsterShot::lava:
      return kEmber;
    case fx::MonsterShot::laser:
      return kBolt;
    default:
      return nullptr;
  }
}

constexpr double kBleedJumpM = 10;  // a piece that moved this far in a frame jumped: no trail
// A piece's size: half the widest side of its model's first frame's box (m); a head counts as too
// big to stick.
double piece_size(const FxState& s, int modelindex) {
  if (s.models == nullptr || modelindex <= 0 || size_t(modelindex) >= s.models->kinds.size())
    return 1e9;
  const ModelKind& k = s.models->kinds[size_t(modelindex)];
  if (k.path.find("/h_") != std::string::npos || k.path.find("head") != std::string::npos ||
      k.first >= s.models->shapes.size() || s.models->shapes[k.first].positions.empty())
    return 1e9;
  const std::vector<float>& f = s.models->shapes[k.first].positions[0];
  // Half its widest side across its box: a model need not sit about its origin.
  float lo[3] = {1e9f, 1e9f, 1e9f}, hi[3] = {-1e9f, -1e9f, -1e9f};
  for (size_t i = 0; i + 2 < f.size(); i += 3)
    for (size_t c = 0; c < 3; ++c)
      lo[c] = std::min(lo[c], f[i + c]), hi[c] = std::max(hi[c], f[i + c]);
  return 0.5 * double(std::max({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]}));
}

constexpr double kStruckMs = 3;  // a piece's way turned by this much in a frame: it struck
constexpr int kMostStrikes = 4;  // the blood spots one piece leaves where it strikes
constexpr double kHeldS = 0.3;   // a piece still longer than this has come to rest

// A shot this many units back from its last place, against its way, is another shot in its number.
constexpr float kNextShotU = 24;
constexpr float kWayU = 4;           // a missile's way is read over this much of its flight
constexpr float kFirstWayU = 0.5f;   // ... and over this much the first time, to know one at all
constexpr double kGlobBack = 1.25;   // a glob's back behind its middle, its radii
constexpr double kNozzleM = 0.35;    // a rocket's nozzle behind its middle
constexpr double kOwnRocketM = 1.5;  // a rocket first seen this near the eye is the eye's own

// THE MONSTERS' MISSILES (app/monster_fx.hpp): every drawn model the replacement table or its
// trail flags name a monster's shot lays its trail over the stretch it flew since the last frame
// (the classic specks, or under r_missiles the modern look) and carries its light and flame; one
// gone this frame is kept for the splash where it landed, and a laser gone throws its sparks there.
// The monsters' shots are taken out of `missiles`, so the player's weapons' trails pass them by.
constexpr double kMonsterJumpM = 10;  // a shot that moved this far in a frame jumped: no trail
constexpr double kFromHandS = 0.4;    // a shot is drawn this long coming from the hand to its way
constexpr double kOnItsWayM = 0.2;    // this near its way it lays its trail: before, a hook stands

// A monster's gun, from its origin (map units: ahead, up), and a flash again after this long.
constexpr float kMonsterGunU = 22, kMonsterGunUpU = 10;

constexpr double kMonsterRefireS = 0.15;

constexpr float kPlayerGunU = 18, kPlayerGunUpU = 16;  // a player's gun (map units: ahead, up)

constexpr int kMuzzleFlash = 2;  // the entity's muzzle-flash effect bit

void monster_missiles(const FxScene& l, FxState& s, double t, double dt, FxFrame& out,
                      std::vector<Missile>& missiles) {
  s.monster_next.clear();
  s.monster_gone.clear();
  // The globs and balls of light among them, flown once the models are walked (each takes its
  // model's place).
  struct Flying {
    int entity;
    ShotOrb orb;
    ge::camera::Vec3 at;
    double dir[3];
    fx::MonsterShot kind;
    double speed, held_s;
  };
  thread_local std::vector<Flying> flying;
  flying.clear();
  const bool modern = s.on.monsters;
  if (s.models != nullptr) {
    for (const Placed& m : out.models) {
      if (m.entity <= 0 || m.modelindex <= 0 ||
          m.modelindex >= static_cast<int>(s.models->kinds.size()))
        continue;
      const ModelKind& k = s.models->kinds[size_t(m.modelindex)];
      fx::MonsterShot kind = fx::monster_shot_of(k.effect);
      if (kind == fx::MonsterShot::none) kind = fx::monster_shot_of_flags(k.flags);
      if (kind == fx::MonsterShot::none && (k.flags & fx::kTrailZombieGib) != 0)
        kind = fx::MonsterShot::flesh;
      // A zombie's flesh in the classic look is the bleeding pieces' (above).
      if (kind == fx::MonsterShot::none || (kind == fx::MonsterShot::flesh && !modern)) continue;
      FxState::MonsterFlight now;
      now.at = engine_point(m.origin);
      now.map_at = m.origin;
      now.kind = kind;
      now.born = t;
      now.told = (kind == fx::MonsterShot::acid || kind == fx::MonsterShot::flame) &&
                 k.path.starts_with("progs/");
      double to[3];
      put(now.at, to);  // where it is drawn: it comes from the hand onto its way (kFromHandS)
      const auto was = s.monster_flights.find(m.entity);
      if (was != s.monster_flights.end() && was->second.kind == kind) {
        double from[3];
        put(engine_point(was->second.map_at), from);
        now.born = was->second.born;
        std::copy_n(was->second.hand, 3, now.hand);
        now.held_s = was->second.held_s;
        const double d[3] = {to[0] - from[0], to[1] - from[1], to[2] - from[2]};
        const double len = ge::core::hypot3(d[0], d[1], d[2]);
        now.count = was->second.count;
        for (int c = 0; c < 3; ++c) now.dir[c] = was->second.dir[c];
        if (len > 1e-4 && len < kMonsterJumpM) {
          for (int c = 0; c < 3; ++c) now.dir[c] = d[c] / len;
          if (!modern)
            now.count = fx::classic_tracer(kind, from, to, now.count, s.seed++, first_shades(s),
                                           &out.births);
        }
      }
      if (modern) {
        double hand[3];
        if (now.born == t && leave_hand(s, kind, to, t, hand, &now.held_s))
          for (int c = 0; c < 3; ++c) now.hand[c] = hand[c] - to[c];
        const double left = std::clamp(1 - (t - now.born) / kFromHandS, 0.0, 1.0);
        const double share = left * left * (3 - 2 * left);
        for (int c = 0; c < 3; ++c) to[c] += now.hand[c] * share;
        now.at = {to[0], to[1], to[2]};
        double speed = 0;
        if (was != s.monster_flights.end() && dt > 0) {
          const ge::camera::Vec3 a = was->second.at;
          speed =
              std::min(ge::core::hypot3(now.at.x - a.x, now.at.y - a.y, now.at.z - a.z) / dt, 60.0);
        }
        flying.push_back({m.entity,
                          monster_orb(kind),
                          now.at,
                          {now.dir[0], now.dir[1], now.dir[2]},
                          kind,
                          speed,
                          now.held_s});
        const double off = share * ge::core::hypot3(now.hand[0], now.hand[1], now.hand[2]);
        if (const ge::render::StrandLook* const strand = shot_strand(kind);
            strand != nullptr && off < kOnItsWayM) {
          // From its back, so the thread never lies over the body it comes off.
          const double back = kGlobBack * glob_radius(kind);
          const double tail[3] = {to[0] - now.dir[0] * back, to[1] - now.dir[1] * back,
                                  to[2] - now.dir[2] * back};
          lay_trail(out, m.entity, *strand, tail);
        }
        fx::Light light;
        if (fx::monster_glow(kind, to, now.dir, uint32_t(m.entity), t, &light))
          out.lights.push_back(light);
      } else if (kind == fx::MonsterShot::lava) {
        out.lights.push_back(fx::rocket_light(to));  // the classic's light on a rocket's trail
      }
      s.monster_next[m.entity] = now;
    }
  }
  for (const Flying& f : flying) {
    double at[3];
    put(f.at, at);
    if (glob_radius(f.kind) <= 0) {
      fly_orb(s, out, f.entity, f.orb, at, f.dir, t);
      continue;
    }
    // One that came to rest lands there: a piece of flesh lies until the game takes it away.
    if (fly_glob(s, out, f.entity, f.kind, at, f.dir, f.speed, t, f.held_s))
      land_splat(l, s, f.kind, map_point(f.at), f.dir, t, out);
  }
  // A monster's flash (the entity's muzzle-flash bit: a soldier's or an enforcer's shot, a caster's
  // throw): a light at its hands, and under r_missiles the muzzle fire at a gun's (`monster.gun`).
  // A flash is new when the last began more than kMonsterRefireS ago.
  for (const Placed& m : out.models) {
    if (m.entity <= 0 || (m.effects & kMuzzleFlash) == 0 || s.on.muzzle_flash == 0) continue;
    const double yaw = m.angles.y * ge::core::kPi / 180;
    // Another player's gun (the own is the hand's): its light a little ahead and above its middle.
    if (m.entity <= static_cast<int>(sh::kMaxClients)) {
      if (m.entity == l.own || !l.flash_bit) continue;
      double at[3];
      const sh::Vec3f gun = {m.origin.x + float(std::cos(yaw) * kPlayerGunU),
                             m.origin.y + float(std::sin(yaw) * kPlayerGunU),
                             m.origin.z + kPlayerGunUpU};
      put(engine_point(gun), at);
      out.lights.push_back(fx::muzzle_light(at));
      continue;
    }
    const sh::Vec3f gun = {m.origin.x + float(std::cos(yaw) * kMonsterGunU),
                           m.origin.y + float(std::sin(yaw) * kMonsterGunU),
                           m.origin.z + kMonsterGunUpU};
    double at[3], dir[3];
    put(engine_point(gun), at);
    engine_dir({float(std::cos(yaw)), float(std::sin(yaw)), 0}, dir);
    out.lights.push_back(fx::muzzle_light(at));
    auto [it, fresh] = s.monster_fired.try_emplace(m.entity, t);
    if (!fresh && t - it->second > kMonsterRefireS) it->second = t;
  }
  std::erase_if(s.monster_fired, [&](const auto& kv) { return t - kv.second > 1; });
  if (modern) {
    for (const Placed& m : out.models) {
      const auto f = s.monster_fired.find(m.entity);
      if (f == s.monster_fired.end() || t - f->second > fx::kMonsterMuzzleS) continue;
      // Only a gun's: a caster's flash as it throws is a light alone.
      if (s.models == nullptr || m.modelindex <= 0 ||
          m.modelindex >= static_cast<int>(s.models->kinds.size()) ||
          s.models->kinds[size_t(m.modelindex)].effect != "monster.gun")
        continue;
      // At the barrel's tip as this frame holds it, so the fire rides the gun.
      const double yaw = m.angles.y * ge::core::kPi / 180;
      double at[3], dir[3];
      engine_dir({float(std::cos(yaw)), float(std::sin(yaw)), 0}, dir);
      if (!held_tip(*s.models, m, t, dir, at)) {
        const sh::Vec3f gun = {m.origin.x + float(std::cos(yaw) * kMonsterGunU),
                               m.origin.y + float(std::sin(yaw) * kMonsterGunU),
                               m.origin.z + kMonsterGunUpU};
        put(engine_point(gun), at);
      }
      out.flames.push_back(fx::monster_muzzle(
          at, dir, uint32_t(m.entity) * 31u + uint32_t(f->second * 77), f->second));
    }
  }
  // Those gone, in entity order (each draws on the seed in turn).
  thread_local std::vector<int> gone;
  gone.clear();
  for (const auto& kv : s.monster_flights)
    if (!s.monster_next.contains(kv.first)) gone.push_back(kv.first);
  std::sort(gone.begin(), gone.end());
  for (const int entity : gone) {
    const FxState::MonsterFlight& f = s.monster_flights[entity];
    s.monster_gone.push_back(f);
    // What it was made of, where it ended: unless the server says where, or it lay there already.
    if (modern && !f.told && glob_radius(f.kind) > 0) {
      const auto was = s.creatures.thrown.find(entity);
      if (was == s.creatures.thrown.end() || !was->second.landed)
        land_splat(l, s, f.kind, f.map_at, f.dir, t, out);
    }
    // A laser leaves no message where it ends: its sparks where it was last seen, off the face it
    // was flying into.
    if (f.kind != fx::MonsterShot::laser || !modern || !l.map) continue;
    double normal[3], off = 0, p[3];
    const bool face = surface_near(*l.map, f.map_at, normal, &off);
    put(f.at, p);
    const double floor_y = floor_under(*l.map, f.map_at, f.map_at);
    fx::monster_splash(f.kind, p, face ? normal : nullptr, f.dir, floor_y, s.seed++, t, &s.blasts,
                       &out.births);
    burn_in(l, s, f.map_at, f.dir, t, out);
    FxState::MonsterSplash sp;
    put(f.at, sp.at);
    sp.t = t;
    sp.kind = f.kind;
    s.monster_splashes.push_back(sp);
  }
  s.monster_flights.swap(s.monster_next);
  std::erase_if(missiles, [&](const Missile& m) { return s.monster_flights.contains(m.entity); });
  // The splashes' light while it fades.
  std::erase_if(s.monster_splashes, [&](const FxState::MonsterSplash& sp) {
    fx::Light light;
    if (!modern || !fx::splash_light(sp.kind, sp.at, t - sp.t, &light))
      return t - sp.t > fx::kSplashLightS || t < sp.t;
    out.lights.push_back(light);
    return false;
  });
}

}  // namespace

// What flies: the monsters' missiles, the eye's aim turning, the pieces of a body bleeding, Quake
// II's flies, the missiles' trails, glows and lights, the haze they leave.
void step_fx_flights(const FxScene& l, FxState& s, double t, double dt, FxFrame& out,
                     std::vector<Missile>& missiles) {
  monster_missiles(l, s, t, dt, out, missiles);
  const FxModule& own = *l.arms_fx;
  // A lent missile's own smoke is its game's to draw in the classic look (world_fx_lent.cpp).
  const auto lent = [&](const Missile& m) {
    return s.lent != nullptr && !s.on.trails && std::ranges::any_of(l.models, [&](const Placed& p) {
             return p.entity == m.entity && s.lent->draws_missile(p.modelindex);
           });
  };

  // The eye's aim turning (rad/s: right and up), for a rocket's launch it fires.
  if (s.aimed && dt > 0) {
    double turn = l.pose.yaw - s.aim_yaw;
    turn -= 2 * ge::core::kPi * std::floor((turn + ge::core::kPi) / (2 * ge::core::kPi));
    s.aim_rate[0] = turn / dt;
    s.aim_rate[1] = (l.pose.pitch - s.aim_pitch) / dt;
  }
  s.aim_yaw = l.pose.yaw;
  s.aim_pitch = l.pose.pitch;
  s.aimed = true;

  // The pieces of a body (a gib, a head: their model files' trail flags) bleed over the stretch
  // each flew since the last frame; one new, changed or moved too far (a teleport, a new map)
  // starts again where it is.
  s.bleeding_next.clear();
  if (s.models != nullptr) {
    for (const Placed& m : l.models) {
      if (m.entity <= 0 || m.modelindex <= 0 ||
          m.modelindex >= static_cast<int>(s.models->kinds.size()))
        continue;
      if (s.claimed.contains(m.entity)) continue;  // the server's piece of a body ours threw
      // A game's pieces may bleed by their gib bit where its model files name no trail.
      const uint32_t flags =
          s.models->kinds[size_t(m.modelindex)].flags | (m.bleeds ? fx::kTrailGib : 0u);
      if ((flags & (fx::kTrailGib | fx::kTrailZombieGib)) == 0) continue;
      // A zombie's flesh under r_missiles is the monsters' missiles' (monster_missiles).
      if ((flags & fx::kTrailGib) == 0 && s.on.monsters) continue;
      if ((flags & fx::kTrailGib) != 0 && s.on.gibs_hidden) continue;  // cl_gibfilter: none flies
      FxState::Bleeding now{engine_point(m.origin), m.modelindex, 0};
      const auto was = s.bleeding.find(m.entity);
      // A piece seen for the first time: maybe a body bursting (r_blood_gibs).
      if ((was == s.bleeding.end() || was->second.modelindex != m.modelindex) &&
          (flags & fx::kTrailGib) != 0 && s.on.blood && s.on.blood_gibs > 0)
        note_gib_piece(s, m.entity, m.origin, t);
      if (was != s.bleeding.end() && was->second.modelindex == m.modelindex) {
        const ge::camera::Vec3 a = was->second.at;
        const double from[3] = {a.x, a.y, a.z}, to[3] = {now.at.x, now.at.y, now.at.z};
        const double far = ge::core::hypot3(to[0] - from[0], to[1] - from[1], to[2] - from[2]);
        now.carry = was->second.carry;
        now.count = was->second.count;
        now.strikes = was->second.strikes;
        // Its way now, and a sudden turn from its way before: it struck something (r_blood_gibs).
        // Read over the time since it last moved: a server's step may hold it for a few frames.
        now.moved_t = was->second.moved_t;
        now.moving = was->second.moving;
        for (int k = 0; k < 3; ++k) now.v[k] = was->second.v[k];
        const double since = t - was->second.moved_t;
        if (far > 1e-5 && far < kBleedJumpM) {
          now.moved_t = t;
          if (was->second.moved_t >= 0 && since > 1e-6 && since < kHeldS) {
            for (int k = 0; k < 3; ++k) now.v[k] = (to[k] - from[k]) / since;
            const double* v0 = was->second.v;
            const double turn =
                ge::core::hypot3(now.v[0] - v0[0], now.v[1] - v0[1], now.v[2] - v0[2]);
            if (was->second.moving && turn > kStruckMs && now.strikes < kMostStrikes &&
                !s.gib_held.contains(m.entity) && s.on.blood && s.on.blood_gibs > 0 &&
                (flags & fx::kTrailGib) != 0) {
              piece_struck(s, from, v0, t, m.entity, piece_size(s, m.modelindex));
              now.strikes++;
            }
            now.moving = true;
          }
        } else if (far <= 1e-5 && now.moving && since >= kHeldS) {
          // Come to rest from a fall: it struck what it lies on.
          if (ge::core::hypot3(now.v[0], now.v[1], now.v[2]) > kStruckMs &&
              now.strikes < kMostStrikes && !s.gib_held.contains(m.entity) && s.on.blood &&
              s.on.blood_gibs > 0 && (flags & fx::kTrailGib) != 0) {
            piece_struck(s, from, now.v, t, m.entity, piece_size(s, m.modelindex));
            now.strikes++;
          }
          now.moving = false;
        }
        // A piece stuck to a wall trails nothing: its smear is the trail. The game's own
        // piece trails its own reds, thinning as it flies.
        const bool held = s.gib_held.contains(m.entity);
        if (!held && far < kBleedJumpM && !own.piece_trail(s, m, from, to, now.count, out)) {
          now.carry = fx::blood_trail(
              from, to, (flags & fx::kTrailGib) != 0 ? fx::kBloodStep : fx::kThinBloodStep,
              now.carry, s.seed++, first_shades(s), &out.births);
        }
      }
      s.bleeding_next.emplace(m.entity, now);
    }
  }
  s.bleeding.swap(s.bleeding_next);
  own.sustains(s, t, out);         // the game's own growing effects
  own.scene_fx(l, s, t, dt, out);  // and what it throws round the models every frame

  // The missiles: a trail over the stretch each flew since the last frame, a rocket's glow.
  s.next.clear();
  for (Missile& m : missiles) {
    if (s.on.own_things && m.grenade && !m.trail_only && !m.fuse) {
      const auto drawn = std::find_if(out.models.begin(), out.models.end(),
                                      [&](const Placed& p) { return p.entity == m.entity; });
      if (drawn != out.models.end()) {
        m.fuse = true;
        m.fuse_at =
            fuse_end(drawn->origin, drawn->angles, s.models == nullptr || s.models->alias_pitch_up);
      }
    }
    // The game's switch may leave its trail out.
    const BirthsCut cut{out.births,
                        own.flight(FlightStage::cut, l, s, m, nullptr, nullptr, t, out)};
    ge::camera::Vec3 at = engine_point(m.origin);
    // A rocket's launch as it looks (r_trails): off its true place while it leaves the tube, the
    // shooter's sway on it when it is the eye's own; its model, flame, trail, light and haze there.
    double launch_age = 1e9;
    if (m.rocket && !m.grenade && s.on.trails) {
      auto [it, fresh] = s.launched.try_emplace(m.entity);
      FxState::Launched& la = it->second;
      const ge::camera::Vec3 eye = l.pose.eye;
      const double aim[3] = {std::cos(l.pose.pitch) * std::sin(l.pose.yaw), std::sin(l.pose.pitch),
                             std::cos(l.pose.pitch) * std::cos(l.pose.yaw)};
      if (fresh) {
        la.born = t;
        la.launch.seed = static_cast<uint32_t>(m.entity);
        if (ge::core::hypot3(at.x - eye.x, at.y - eye.y, at.z - eye.z) < kOwnRocketM) {
          const ge::camera::Vec3 vel = engine_point(l.me.velocity);
          const double vv[3] = {vel.x, vel.y, vel.z};
          fx::launch_kick(aim, vv, s.aim_rate[0], s.aim_rate[1], la.launch.kick);
        }
      }
      launch_age = t - la.born;
      double dir[3] = {aim[0], aim[1], aim[2]};
      if (const auto f = s.flights.find(m.entity); f != s.flights.end()) {
        const ge::camera::Vec3 d = engine_point(f->second.dir);  // a direction: no origin in it
        const double dl = ge::core::hypot3(d.x, d.y, d.z);
        if (dl > 1e-6) dir[0] = d.x / dl, dir[1] = d.y / dl, dir[2] = d.z / dl;
      }
      double off[3];
      fx::launch_offset(launch_age, dir, la.launch, off);
      at = {at.x + off[0], at.y + off[1], at.z + off[2]};
      // Its model where it is seen (map units, z up).
      const sh::Vec3f by = {float(off[0] / ge::bsp::kUnitM), float(off[2] / ge::bsp::kUnitM),
                            float(off[1] / ge::bsp::kUnitM)};
      for (Placed& p : out.models)
        if (p.entity == m.entity) p.origin = p.origin + by;
      if (launch_age < fx::kLaunchS) out.launches.push_back({m.entity, by});
    }
    const bool lit = launch_age >= fx::kIgniteS;  // the motor burning (a classic's always)
    s.next[m.entity] = at;
    bool next_shot = false;
    if (const auto f = s.flights.find(m.entity); f != s.flights.end()) {
      const sh::Vec3f d = {m.origin.x - f->second.at.x, m.origin.y - f->second.at.y,
                           m.origin.z - f->second.at.z};
      const float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
      const sh::Vec3f& was_dir = f->second.dir;
      // Thrown back a stride from the way it flew: the next shot, in the number the last one had.
      // Its strand is let go (none laid this frame) and its ball begins again.
      next_shot =
          !m.grenade && len > kNextShotU && d.x * was_dir.x + d.y * was_dir.y + d.z * was_dir.z < 0;
      if (next_shot) s.orbs.erase(m.entity);
      // Its way, read over a stretch long enough for it: the last frame's step alone is a few
      // hundredths of a unit in slow motion, and turned by whatever a place is rounded to.
      FxState::Flight now{m.origin,  was_dir,  !m.rocket && !m.bolt && !m.bfg,
                          m.grenade, m.plasma, f->second.from};
      const sh::Vec3f flown = m.origin - now.from;
      const float far = ge::shooter::length(flown);
      const bool known = was_dir.x != 0 || was_dir.y != 0 || was_dir.z != 0;
      if (next_shot) {
        now.dir = {0, 0, 0};
        now.from = m.origin;
      } else if (far > (known ? kWayU : kFirstWayU)) {
        now.dir = flown * (1 / far);
        now.from = m.origin;
      }
      s.flights_next[m.entity] = now;
    } else {
      s.flights_next[m.entity] = {m.origin,  {0, 0, 0}, !m.rocket && !m.bolt && !m.bfg,
                                  m.grenade, m.plasma,  m.origin};
    }
    double to[3];
    put(at, to);
    const auto was = s.last.find(m.entity);
    if (s.on.trails && !next_shot)
      if (const ge::render::StrandLook* strand = missile_strand(m); strand != nullptr) {
        // A rocket's smoke comes out of its nozzle, not its middle; a fuse burns at its end.
        double tail[3] = {to[0], to[1], to[2]};
        if (m.fuse) put(engine_point(m.fuse_at), tail);
        const sh::Vec3f& dir = s.flights_next[m.entity].dir;
        if (m.rocket && !m.grenade && (dir.x != 0 || dir.y != 0 || dir.z != 0)) {
          double way[3];
          engine_dir(dir, way);
          for (int c = 0; c < 3; ++c) tail[c] -= way[c] * kNozzleM;
        }
        lay_trail(out, m.entity, *strand, tail, m.tint);
      }
    const ShotOrb orb = s.on.trails ? missile_orb(m) : ShotOrb{};
    if (orb.look != nullptr) {
      const sh::Vec3f& dir = s.flights_next[m.entity].dir;
      double way[3] = {0, 0, 0};  // nobody knows it yet: a ball seen for the first time
      if (dir.x != 0 || dir.y != 0 || dir.z != 0) engine_dir(dir, way);
      fly_orb(s, out, m.entity, orb, to, way, t);
    }
    if (m.trail_only) continue;
    // The hot air behind a rocket's motor, a stretch a frame.
    if (was != s.last.end() && s.on.trails && m.rocket && !m.grenade && lit) {
      ge::render::HazeTrail h;
      put(was->second, h.a);
      put(at, h.b);
      h.born_s = t;
      h.look = kRocketHaze;
      h.seed = static_cast<uint32_t>(m.entity);
      s.haze.push_back(h);
    }
    // The game's other marks by their bits.
    if (m.q2_mark != 0 || m.q2_spin) {
      double from[3] = {0, 0, 0};
      if (was != s.last.end()) put(was->second, from);
      own.mark_fx(s, m, was != s.last.end(), from, to, t, out);
    }
    // The glowing shots (a blaster's bolt, the BFG's ball): a light riding each, and in the
    // modern look a trail of shining specks behind it.
    if (m.bolt || m.bfg) {
      const float* rgb = m.bfg ? fx::kBfgRgb : fx::kBoltRgb;
      if (!s.on.trails && was != s.last.end() && !lent(m)) {  // the game's own bolt's specks
        double from[3];
        put(was->second, from);
        own.flight(FlightStage::bolt, l, s, m, from, to, t, out);
      }
      out.lights.push_back(fx::shot_glow(to, rgb, m.bfg ? fx::kBfgGlowM : fx::kBoltGlowM,
                                         m.bfg ? fx::kBfgGlowLevel : fx::kBoltGlowLevel, m.entity));
      continue;
    }
    if (!m.rocket) continue;
    if (was != s.last.end()) {
      double from[3];
      put(was->second, from);
      if (lent(m) || (!s.on.trails && own.flight(FlightStage::rocket, l, s, m, from, to, t, out))) {
        // the lending game's, or the game's own: thinning smoke, a rocket's fire beside it
      } else if (!s.on.trails) {
        if (trail_scripted(s, m.grenade ? "grenade_trail" : "rocket_trail", from, to, out)) {
        } else if (m.grenade) {
          fx::grenade_trail(from, to, s.seed++, first_shades(s), &out.births);
        } else {
          fx::rocket_trail(from, to, s.seed++, first_shades(s), &out.births);
        }
      } else if (!m.grenade && !lit) {  // out of the tube, the motor not yet lit
        continue;
      } else if (!m.grenade) {
        // Out of its motor along its own way: held while the world stands still.
        const sh::Vec3f& way = s.flights_next[m.entity].dir;
        double dir[3] = {0, 0, 0};
        if (way.x != 0 || way.y != 0 || way.z != 0) {
          engine_dir(way, dir);
          out.flames.push_back(fx::exhaust(to, dir, static_cast<uint32_t>(m.entity), t));
        }
        // The motor's fire lights the world round it (the classic rocket's steady light below).
        out.lights.push_back(fx::motor_light(to, dir, static_cast<uint32_t>(m.entity), t));
        continue;
      }
    }
    if (m.grenade) {  // no motor: a classic grenade gives no light; its painted ends glow faintly
      if (s.on.trails && s.models != nullptr)
        for (const Placed& p : out.models) {
          if (p.entity != m.entity || p.modelindex <= 0 ||
              p.modelindex >= static_cast<int>(s.models->kinds.size()))
            continue;
          const ModelKind& k = s.models->kinds[size_t(p.modelindex)];
          if (k.glow_share > 0) out.lights.push_back(fx::grenade_glow(to, k.glow_rgb, m.entity));
          break;
        }
      continue;
    }
    if (s.on.trails) {  // its first frame seen: no flight yet, the light on it
      if (!lit) continue;
      const double still[3] = {0, 0, 0};
      out.lights.push_back(fx::motor_light(to, still, static_cast<uint32_t>(m.entity), t));
    } else {
      out.lights.push_back(fx::rocket_light(to));
    }
  }
  std::swap(s.last, s.next);
  std::erase_if(s.launched, [&](const auto& kv) { return !s.last.contains(kv.first); });
  std::erase_if(s.orbs, [&](const auto& kv) { return kv.second.seen != t; });
  std::erase_if(s.q2_trails, [&](const auto& kv) { return !s.last.contains(kv.first); });
  std::erase_if(s.haze,
                [&](const ge::render::HazeTrail& h) { return ge::render::haze_cold(h, t); });
  if (!s.on.trails) s.haze.clear();
  out.haze.assign(s.haze.begin(), s.haze.end());
}

}  // namespace shooters_edge::client
