// THE CREATURES' ATTACKS STEPPED (client/effects/creature_fx.hpp): what each creature's body does
// this frame, off its game's rows (classic/creature_moves.hpp) and its model as it is posed; the
// globs it threw, flown in their models' place; and what they leave where they land.
//
// - A ROW runs while the creature's frame is one of the row's. A gather's age is the frames it has
//   been through, so a creature first seen halfway through its wind-up is halfway bright, and one
//   that is hurt out of it stops at once; one that ends lets go in a flash.
// - A SPOT is a corner of the model, found once a model as the nearest to the row's point, and
//   followed through every pose: between two frames it is where the model is drawn.
// - A GLOB takes its model's place in the air. Once it stops or is gone it is kept until its last
//   drops are down.
// - WHAT HOLDS something (a tongue, a cable) is told once a server frame and drawn on until it is
//   not told again; then its far end snaps back.
//
// ge:summary The creatures' attacks stepped: wind-ups, swings, globs in the air, splats, tongues
// ge:keywords creatures monsters step_fx_creatures fly_glob land_splat hold_tether gather swipe
// ge:keywords glob splat tether wind-up claws nearest-corner posed_corner r_missiles
// ge:skill render shooter
// ge:test tests/shooters_edge_creature_moves_test.cpp
#include <algorithm>
#include <cmath>
#include <span>
#include <vector>

#include "shooters_edge/classic/creature_moves.hpp"
#include "shooters_edge/client/effects/creature_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_creature_moves.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_creature_moves.hpp"
#endif

namespace shooters_edge::client {

namespace gr = ge::render;
namespace gc = ge::classic;

using namespace detail::world_fx;

namespace {

constexpr double kFrameS = 0.1;  // a frame of a creature's model
constexpr float kSpotOffU = 6;   // a row's point further than this from any corner is not on it
constexpr double kSwingEveryS = 1.0 / 90;  // an edge is laid no oftener: a curve joins the rest
constexpr double kStillS = 0.08;           // a glob that has not moved for this long has landed
constexpr double kToldS = 0.25;            // a tether not told of for this long has let go
constexpr double kSeenM = 45;        // a creature further off than this is not looked at so closely
constexpr double kEaseS = 0.05;      // a tether's ends come up to where they were told to be
constexpr float kBeforeU = 8;        // a shot's last place seen may be just inside what it struck
constexpr double kSplashOffM = 0.8;  // a splash's light stands this far off the wall
constexpr float kFleshScale = 0.7f;  // a fistful, not a head
constexpr float kSawnScale = 0.4f;   // a scrap a saw throws
constexpr double kMouthM = 0.4;    // two spots nearer than this are a mouth's rim: it fills midway
constexpr int kThrowFrames = 4;    // a hand goes on for these before what it held has left it
constexpr double kThrowS = 0.45;   // and what it held is waited for no longer than this
constexpr double kHandReachM = 9;  // a shot starts no further than this from the hand it left
constexpr int kAimFrames = 12;     // a barrel is followed for these past its charge, while it fires
constexpr double kAimS = 0.25;     // and is its beam's for this long once it is not
constexpr double kBarrelM = 2.5;   // a beam starts no further than this from its barrel
constexpr double kGripSunkM = 0.15;  // a grip starts this far in, so its open end is never seen
constexpr double kGrownShare = 0.7;  // of a hold: by then what it holds is whole

bool gathers(const gc::CreatureMove& m) { return m.does == gc::CreatureDoes::gather; }

double lasts(const gc::CreatureMove& m) {
  return (m.last - m.first + 1) * kFrameS + double(m.lead);
}

// The rows for the model file `path`, each with its spots found on `shape`.
void find_rows(std::span<const gc::CreatureMove> table, const std::string& path,
               const gr::MorphModel& shape, std::vector<CreatureState::Worked>& rows) {
  for (const gc::CreatureMove& m : table) {
    if (m.model != path) continue;
    const int a = nearest_corner(shape, m.a), b = nearest_corner(shape, m.b);
    if ((m.a.frame >= 0 && a < 0) || (m.b.frame >= 0 && b < 0)) continue;  // another's model
    if (m.last >= static_cast<int>(shape.positions.size())) continue;
    rows.push_back({&m, a, b});
  }
}

// The rows of every game in this build that has creatures; a build may hold none of them.
const std::vector<std::span<const gc::CreatureMove>>& tables() {
  static const std::vector<std::span<const gc::CreatureMove>> kTables = {
#if SE_BUILT_Q1
      gc::q1_creatures::kMoves,
#endif
#if SE_BUILT_Q2
      gc::q2_creatures::kMoves,
#endif
  };
  return kTables;
}

const std::vector<CreatureState::Worked>& rows_of(FxState& s, int modelindex) {
  static const std::vector<CreatureState::Worked> kNone;
  const ModelKind& k = s.models->kinds[size_t(modelindex)];
  if (k.is != ModelKind::Is::alias || k.first >= s.models->shapes.size()) return kNone;
  std::vector<CreatureState::Kind>& kinds = s.creatures.kinds;
  if (kinds.size() < s.models->kinds.size()) kinds.resize(s.models->kinds.size());
  CreatureState::Kind& at = kinds[size_t(modelindex)];
  if (at.path == k.path && at.first == k.first) return at.rows;
  at.path = k.path;
  at.first = k.first;
  at.rows.clear();
  const gr::MorphModel& shape = s.models->shapes[k.first];
  for (const std::span<const gc::CreatureMove> table : tables()) {
    find_rows(table, at.path, shape, at.rows);
  }
  return at.rows;
}

const gr::GlobLook* shot_glob(fx::MonsterShot kind) {
  static const gr::GlobLook* const kAcid = gr::glob_look("glob.acid");
  static const gr::GlobLook* const kVoid = gr::glob_look("glob.void");
  static const gr::GlobLook* const kLava = gr::glob_look("glob.lava");
  static const gr::GlobLook* const kFlesh = gr::glob_look("glob.flesh");
  switch (kind) {
    case fx::MonsterShot::acid:
      return kAcid;
    case fx::MonsterShot::void_ball:
      return kVoid;
    case fx::MonsterShot::lava:
      return kLava;
    case fx::MonsterShot::flesh:
      return kFlesh;
    default:
      return nullptr;
  }
}

const gr::SplatLook* shot_splat(fx::MonsterShot kind) {
  static const gr::SplatLook* const kAcid = gr::splat_look("splat.acid");
  static const gr::SplatLook* const kVoid = gr::splat_look("splat.void");
  static const gr::SplatLook* const kLava = gr::splat_look("splat.lava");
  static const gr::SplatLook* const kFlesh = gr::splat_look("splat.flesh");
  switch (kind) {
    case fx::MonsterShot::acid:
      return kAcid;
    case fx::MonsterShot::void_ball:
      return kVoid;
    case fx::MonsterShot::lava:
      return kLava;
    case fx::MonsterShot::flesh:
      return kFlesh;
    default:
      return nullptr;
  }
}

// The face a shot flying `dir` (engine axes) into `at` met, its normal and how far off it `at` is:
// the one its way crosses, else the nearest within a hand of it. False: a body, or the air.
bool struck_face(const LoadedMap& m, const sh::Vec3f& at, const double dir[3], double normal[3],
                 double* off) {
  constexpr double kHandM = 0.4;
  const sh::Vec3f way = {float(dir[0]), float(dir[2]), float(dir[1])};
  if (m.bsp.world.models.empty()) {
    if (brush_face_near(m, at, way, kNearSurfaceU, normal, off) && *off < kHandM) return true;
  } else {
    const sh::Hull& hull = m.bsp.world.models[0].hulls[0];
    const sh::HullTrace tr =
        sh::trace_hull(hull, sh::mad(at, -kBeforeU, way), sh::mad(at, kNearSurfaceU, way));
    if (!tr.startsolid && tr.fraction < 1) {
      engine_dir(tr.plane.normal, normal);
      const sh::Vec3f &n = tr.plane.normal, &e = tr.endpos;
      *off = double((at.x - e.x) * n.x + (at.y - e.y) * n.y + (at.z - e.z) * n.z) * ge::bsp::kUnitM;
      if (std::abs(*off) < kHandM) return true;
    }
  }
  return surface_near(m, at, normal, off) && *off < kHandM;
}

// The light of a gather at its power, standing between its ends.
void light_gather(const gr::Gather& g, FxFrame& out) {
  const float power = gr::gather_power(g.age_s, g.lasts_s);
  if (power <= 0.02f) return;
  fx::Light l;
  for (int k = 0; k < 3; ++k) {
    l.pos[k] = 0.5 * (g.a[k] + g.b[k]);
    l.colour[k] = double(g.look->rgb[k]) * std::min(g.look->keys, 5.0f) * 0.55 * power;
  }
  l.radius = 3.6 + 1.6 * double(g.scale);
  l.casts = true;
  out.lights.push_back(l);
}

// One row of a creature drawn at `t`: `a` and `b` where its spots are.
void act(const FxScene& l, FxState& s, CreatureState::Acting& now, bool begun, double t,
         FxFrame& out) {
  const gc::CreatureMove& m = *now.move;
  const double age = t - now.began;
  switch (m.does) {
    case gc::CreatureDoes::gather: {
      gr::Gather g;
      g.look = gr::gather_look(m.look);
      if (g.look == nullptr) return;
      double apart = 0;
      for (int k = 0; k < 3; ++k) apart = std::max(apart, std::abs(now.a[k] - now.b[k]));
      const double half = apart < kMouthM ? 0.5 : 0;
      for (int k = 0; k < 3; ++k) {
        g.a[k] = now.a[k] + half * (now.b[k] - now.a[k]);
        g.b[k] = now.b[k] + half * (now.a[k] - now.b[k]);
      }
      g.age_s = float(age);
      g.lasts_s = float(lasts(m));
      g.scale = m.scale * now.scale;
      g.seed = now.seed;
      out.creatures.gathers.push_back(g);
      light_gather(g, out);
      return;
    }
    case gc::CreatureDoes::swing: {
      if (!begun && t - now.laid < kSwingEveryS && t >= now.laid) return;
      now.laid = t;
      SwungEdge e;
      e.id = now.swing;
      e.look = gr::swipe_look(m.look);
      if (e.look == nullptr) return;
      for (int k = 0; k < 3; ++k) e.node.root[k] = now.a[k], e.node.tip[k] = now.b[k];
      e.node.t_s = t;
      out.creatures.swings.push_back(e);
      if (e.look->glow_keys <= 0) return;
      fx::Light hot;  // a burning edge lights what it passes
      for (int k = 0; k < 3; ++k) {
        hot.pos[k] = 0.4 * now.a[k] + 0.6 * now.b[k];
        hot.colour[k] = double(e.look->glow[k]) * 1.6;
      }
      hot.radius = 4;
      hot.casts = true;
      out.lights.push_back(hot);
      return;
    }
    case gc::CreatureDoes::hold: {
      if (now.thrown >= 0 && t > now.thrown) return;
      gr::Glob g;
      g.look = gr::glob_look(m.look);
      if (g.look == nullptr) return;
      for (int k = 0; k < 3; ++k) g.at[k] = now.a[k];
      const double grown = std::clamp(age / (lasts(m) * kGrownShare), 0.0, 1.0);
      g.way[0] = 0, g.way[1] = 1, g.way[2] = 0;
      g.age_s = float(age);
      g.scale = float(grown * (2 - grown)) * m.scale * now.scale;
      g.seed = now.seed;
      if (g.scale > 0.05f) out.creatures.globs.push_back(g);
      return;
    }
    case gc::CreatureDoes::tear: {
      if (!begun || age > kFrameS * 1.5) return;
      const sh::Vec3f at = map_point({now.a[0], now.a[1], now.a[2]});
      gr::Splat p;
      p.look = gr::splat_look(m.look);
      for (int k = 0; k < 3; ++k) p.at[k] = now.a[k];
      p.way[0] = 0, p.way[1] = 1, p.way[2] = 0;
      p.born_s = t;
      p.scale = 0.7f * m.scale;
      p.floor_y = l.map ? floor_under(*l.map, at, at) : -1e9;
      p.on_body = true;
      p.seed = now.seed;
      if (p.look != nullptr) out.creatures.splats.push_back(p);
      if (!s.on.blood || s.on.blood_amount <= 0) return;
      fx::BloodHit h;
      for (int k = 0; k < 3; ++k) h.at[k] = now.a[k];
      h.dir[0] = 0, h.dir[1] = 1, h.dir[2] = 0;
      h.amount = 0.6 * s.on.blood_amount;
      h.by = fx::BloodBy::blade;
      h.floor_y = p.floor_y;
      fx::blood_spray(h, s.seed++, &out.births);
      return;
    }
    case gc::CreatureDoes::grip:  // drawn as the rules tell of it (root_held)
      return;
    case gc::CreatureDoes::reach: {
      gr::Tether r;
      r.look = gr::tether_look(m.look);
      if (r.look == nullptr) return;
      for (int k = 0; k < 3; ++k) r.from[k] = now.a[k], r.to[k] = now.b[k];
      r.age_s = float(age);
      r.gone_s = float(std::max(age - lasts(m), 0.0));
      r.seed = now.seed;
      out.creatures.tethers.push_back(r);
      return;
    }
  }
}

// How long a row goes on once its frames are past.
double after(const gc::CreatureMove& m) {
  if (gathers(m)) return gr::kGatherLetGo;
  if (m.does == gc::CreatureDoes::reach) return gr::kTetherLetGo;
  if (m.does == gc::CreatureDoes::hold) return kThrowS;
  return 0;
}

void step_bodies(const FxScene& l, FxState& s, double t, FxFrame& out) {
  CreatureState& c = s.creatures;
  const ge::camera::Vec3 eye = l.pose.eye;
  for (const Placed& p : out.models) {
    if (p.entity <= 0 || p.modelindex <= 0 || p.modelindex >= int(s.models->kinds.size())) continue;
    const std::vector<CreatureState::Worked>& rows = rows_of(s, p.modelindex);
    if (rows.empty()) continue;
    const ge::camera::Vec3 at = engine_point(p.origin);
    if (ge::core::hypot3(at.x - eye.x, at.y - eye.y, at.z - eye.z) > kSeenM) continue;
    for (size_t i = 0; i < rows.size(); ++i) {
      const gc::CreatureMove& m = *rows[i].move;
      const uint64_t key = uint64_t(uint32_t(p.entity)) << 16 | i;
      if (p.frame > m.last && p.frame <= m.last + (gathers(m) ? kAimFrames : kThrowFrames)) {
        // Just past its frames: what it lets go of goes on with the hand until it has left it.
        const auto past = c.acting.find(key);
        if (past != c.acting.end() && past->second.frame == m.last) {
          posed_spot(*s.models, p, t, rows[i].a, past->second.a);
          posed_spot(*s.models, p, t, rows[i].b, past->second.b);
          past->second.followed = t;
        }
      }
      if (p.frame < m.first || p.frame > m.last) continue;
      if (p.skin < m.skin || p.skin >= m.skin_end) continue;
      auto [it, begun] = c.acting.try_emplace(key);
      CreatureState::Acting& now = it->second;
      // Again from its start (a loop, a second swing), or another creature in its number.
      if (now.move != &m || p.frame < now.frame) begun = true;
      if (begun) {
        now.move = &m;
        now.began = t - (p.frame - m.first) * kFrameS - double(m.lead);
        now.swing = ++c.swings;
        now.seed = uint32_t(key) * 2654435761u + uint32_t(t * 1000);
        now.laid = -1;
        now.thrown = -1;
      }
      now.frame = p.frame;
      now.seen = t;
      now.scale = p.scale;
      const bool arc = m.does == gc::CreatureDoes::swing;
      if (!posed_spot(*s.models, p, t, rows[i].a, now.a, arc) ||
          !posed_spot(*s.models, p, t, rows[i].b, now.b, arc)) {
        c.acting.erase(it);
        continue;
      }
      act(l, s, now, begun, t, out);
    }
  }
  // Those whose frames are past: a wind-up lets go in its hand, an arm snaps back, and what was
  // held stays in the hand until the shot it is has left (its creature may throw a frame or more
  // later).
  std::erase_if(c.acting, [&](auto& kv) {
    CreatureState::Acting& now = kv.second;
    if (now.seen == t) return false;
    const gc::CreatureMove& m = *now.move;
    if (t < now.seen || now.frame != m.last) return true;
    if (gathers(m) && t - now.seen >= after(m))  // spent: its barrel is known while it fires
      return t - std::max(now.seen, now.followed) >= kAimS;
    if (t - now.seen >= after(m)) return true;
    if (m.does == gc::CreatureDoes::hold && (now.followed != t || now.thrown >= 0)) return true;
    now.began = std::min(now.began, t - lasts(m));  // its last frame may have been cut short
    act(l, s, now, false, t, out);
    return false;
  });
}

// The globs not flown this frame: their last drops.
void step_thrown(FxState& s, double t, FxFrame& out) {
  std::erase_if(s.creatures.thrown, [&](auto& kv) {
    CreatureState::Thrown& g = kv.second;
    if (g.seen == t && !g.landed) return false;
    const double gone = t - (g.landed ? g.moved : g.seen);
    const bool over = gone < 0 || gone > double(gr::glob_after_s(*g.glob.look));
    if (over) return g.seen != t;  // one lying where it landed is known until it is taken away
    gr::Glob o = g.glob;
    o.gone_s = float(std::max(gone, 1e-3));
    out.creatures.globs.push_back(o);
    return false;
  });
}

// A held tether's near end stays on the corner of its creature's model it came out of, however the
// creature moves: the server tells of a mouth or an arm once in a tenth of a second, and lets go
// before the head draws back.
void root_held(FxState& s, CreatureState::Held& h, int entity, double t, const FxFrame& out) {
  constexpr double kRootM = 0.5;
  const auto p = std::find_if(out.models.begin(), out.models.end(),
                              [entity](const Placed& m) { return m.entity == entity; });
  if (p == out.models.end() || p->modelindex <= 0 ||
      size_t(p->modelindex) >= s.models->kinds.size())
    return;
  double at[3];
  if (h.root_model != p->modelindex) {
    h.root_model = p->modelindex;
    h.root = -1;
    h.sunk = 0;
    const ModelKind& k = s.models->kinds[size_t(p->modelindex)];
    if (k.is != ModelKind::Is::alias || k.first >= s.models->shapes.size()) return;
    const std::vector<std::vector<float>>& poses = s.models->shapes[k.first].positions;
    const int corners = poses.empty() ? 0 : int(poses[0].size() / 3);
    int nearest = -1;
    double near2 = kRootM * kRootM;
    for (const CreatureState::Worked& w : rows_of(s, p->modelindex)) {
      if (w.move->does != gc::CreatureDoes::grip) continue;
      h.root = w.a;
      h.sunk = kGripSunkM;
      h.tether.look = gr::tether_look(w.move->look);
    }
    for (int c = 0; h.root < 0 && c < corners; ++c) {
      if (!posed_spot(*s.models, *p, t, c, at)) return;
      double d2 = 0;
      for (int i = 0; i < 3; ++i) d2 += (at[i] - h.from[i]) * (at[i] - h.from[i]);
      if (d2 < near2) near2 = d2, nearest = c;
    }
    if (h.root < 0) h.root = nearest;
  }
  if (h.root < 0 || !posed_spot(*s.models, *p, t, h.root, at)) return;
  double way[3];
  for (int k = 0; k < 3; ++k) way[k] = h.tether.to[k] - at[k];
  const double len = std::max(ge::core::hypot3(way[0], way[1], way[2]), 1e-6);
  for (int k = 0; k < 3; ++k) h.tether.from[k] = at[k] - way[k] * (h.sunk / len);
}

void step_held(FxState& s, double t, FxFrame& out) {
  std::erase_if(s.creatures.held, [&](auto& kv) {
    CreatureState::Held& h = kv.second;
    const double gone = t - h.told - kToldS;
    if (t < h.told || gone > gr::kTetherLetGo) return true;
    const double ease = 1 - std::exp(-std::max(t - h.eased, 0.0) / kEaseS);
    h.eased = t;
    for (int k = 0; k < 3; ++k) {
      h.tether.from[k] += (h.from[k] - h.tether.from[k]) * ease;
      h.tether.to[k] += (h.to[k] - h.tether.to[k]) * ease;
    }
    root_held(s, h, kv.first, t, out);
    h.tether.age_s = float(t - h.born);
    h.tether.gone_s = float(std::max(gone, 0.0));
    out.creatures.tethers.push_back(h.tether);
    if (h.tether.look->glow_keys <= 0 || gone > 0) return false;
    fx::Light run;  // what runs down it lights what it holds
    for (int k = 0; k < 3; ++k) {
      run.pos[k] = h.tether.to[k];
      run.colour[k] = double(h.tether.look->glow[k]) * (1.2 + 0.4 * std::sin(t * 9));
    }
    run.pos[1] += 0.5;
    run.radius = 4;
    run.casts = true;
    out.lights.push_back(run);
    return false;
  });
}

// Where between its poses the corner at `i` goes along a curve through the pose before the two it
// is between and the one after, not the straight line a blend draws: a swing is an arc.
void round_pose(const detail::world_models::BodyPose& pose, size_t i, float scale, float v[3]) {
  if (pose.f <= 0 || pose.f >= 1) return;
  const std::vector<std::vector<float>>& all = pose.shape->positions;
  const auto place = [&all](const float* points) {
    return std::find_if(all.begin(), all.end(),
                        [points](const std::vector<float>& f) { return f.data() == points; });
  };
  const auto from = place(pose.a), to = place(pose.b);
  if (from == all.end() || to == all.end() || to != from + 1) return;  // two motions meeting
  const float* const before = from == all.begin() ? pose.a : (from - 1)->data();
  const float* const after = to + 1 == all.end() ? pose.b : (to + 1)->data();
  const float f = pose.f, f2 = f * f, f3 = f2 * f;
  for (size_t c = 0; c < 3; ++c) {
    const float p0 = before[i + c], p1 = pose.a[i + c], p2 = pose.b[i + c], p3 = after[i + c];
    v[c] = scale * 0.5f *
           (2 * p1 + (p2 - p0) * f + (2 * p0 - 5 * p1 + 4 * p2 - p3) * f2 +
            (3 * p1 - p0 - 3 * p2 + p3) * f3);
  }
}

}  // namespace

int nearest_corner(const gr::MorphModel& shape, const gc::CreatureSpot& spot) {
  if (spot.frame < 0 || size_t(spot.frame) >= shape.positions.size()) return -1;
  const std::vector<float>& p = shape.positions[size_t(spot.frame)];
  double at[3];
  ge::bsp::to_engine(spot.at, at);
  const double most = kSpotOffU * ge::bsp::kUnitM;
  double best = most * most;
  int found = -1;
  for (size_t i = 0; i + 2 < p.size(); i += 3) {
    const double x = p[i] - at[0], y = p[i + 1] - at[1], z = p[i + 2] - at[2];
    const double d = x * x + y * y + z * z;
    if (d >= best) continue;
    best = d;
    found = int(i / 3);
  }
  return found;
}

bool posed_spot(const WorldModels& models, const Placed& p, double t, int corner, double at[3],
                bool curved) {
  if (corner < 0) {  // what it holds furthest ahead of it
    double ahead[3];
    const double yaw = p.angles.y * ge::core::kPi / 180;
    engine_dir({float(std::cos(yaw)), float(std::sin(yaw)), 0}, ahead);
    return held_tip(models, p, t, ahead, at);
  }
  detail::world_models::BodyPose pose;
  const ModelKind& k = models.kinds[size_t(p.modelindex)];
  if (fallen_of(models.fallen.bodies, p.entity) >= 0) return false;
  if (!detail::world_models::body_pose(models, p, k, t, pose)) return false;
  const size_t i = size_t(corner) * 3;
  if (i + 2 >= pose.shape->positions[0].size()) return false;
  float v[3];
  for (size_t c = 0; c < 3; ++c)
    v[c] = (pose.f > 0 ? pose.a[i + c] + (pose.b[i + c] - pose.a[i + c]) * pose.f : pose.a[i + c]) *
           p.scale;
  if (curved) round_pose(pose, i, p.scale, v);
  const float ang[3] = {p.angles.x, p.angles.y, p.angles.z};
  float q[4];
  models::rotation_of(ang, models.alias_pitch_up, q);
  const double x = q[0], y = q[1], z = q[2], w = q[3];
  const double u[3] = {2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]),
                       2 * (x * v[1] - y * v[0])};
  double o[3];
  detail::world_models::to_world(p.origin, o);
  at[0] = o[0] + v[0] + w * u[0] + (y * u[2] - z * u[1]);
  at[1] = o[1] + v[1] + w * u[1] + (z * u[0] - x * u[2]);
  at[2] = o[2] + v[2] + w * u[2] + (x * u[1] - y * u[0]);
  return true;
}

double glob_radius(fx::MonsterShot kind) {
  const gr::GlobLook* const look = shot_glob(kind);
  return look == nullptr ? 0 : double(look->radius_m);
}

// Whether a saw is at work by `at`: the meat thrown from there is what it cut.
static bool saw_near(const FxState& s, const double at[3], double t) {
  constexpr double kReachM = 3, kLatelyS = 0.3;
  for (const auto& kv : s.creatures.acting) {
    const CreatureState::Acting& a = kv.second;
    if (a.move->look == "swipe.saw" && t - a.seen < kLatelyS &&
        ge::core::hypot3(a.a[0] - at[0], a.a[1] - at[1], a.a[2] - at[2]) < kReachM)
      return true;
  }
  return false;
}

bool leave_hand(FxState& s, fx::MonsterShot kind, const double at[3], double t, double hand[3],
                double* held_s) {
  const gr::GlobLook* const look = shot_glob(kind);
  if (look == nullptr) return false;
  CreatureState::Acting* by = nullptr;
  double near2 = kHandReachM * kHandReachM;
  for (auto& [key, now] : s.creatures.acting) {
    if (now.move->does != gc::CreatureDoes::hold || now.thrown >= 0 || t - now.seen > kThrowS ||
        gr::glob_look(now.move->look) != look)
      continue;
    double d2 = 0;
    for (int k = 0; k < 3; ++k) d2 += (at[k] - now.a[k]) * (at[k] - now.a[k]);
    if (d2 < near2) near2 = d2, by = &now;
  }
  if (by == nullptr) return false;
  by->thrown = t;
  *held_s = std::max(t - by->began, 0.0);
  std::copy_n(by->a, 3, hand);
  return true;
}

bool leave_barrel(const FxState& s, const double from[3], double t, double at[3]) {
  const CreatureState::Acting* by = nullptr;
  double near = kBarrelM;
  double mid[3];
  for (const auto& [key, now] : s.creatures.acting) {
    if (!gathers(*now.move) || t - std::max(now.seen, now.followed) > kAimS) continue;
    for (int k = 0; k < 3; ++k) mid[k] = 0.5 * (now.a[k] + now.b[k]);
    const double off = ge::core::hypot3(mid[0] - from[0], mid[1] - from[1], mid[2] - from[2]);
    if (off < near) near = off, by = &now;
  }
  if (by == nullptr) return false;
  for (int k = 0; k < 3; ++k) at[k] = 0.5 * (by->a[k] + by->b[k]);
  return true;
}

bool fly_glob(FxState& s, FxFrame& out, int entity, fx::MonsterShot kind, const double at[3],
              const double way[3], double speed, double t, double held_s) {
  const gr::GlobLook* const look = shot_glob(kind);
  if (look == nullptr) return false;
  auto [it, fresh] = s.creatures.thrown.try_emplace(entity);
  CreatureState::Thrown& g = it->second;
  if (fresh || g.glob.look != look) {
    g = {};
    g.glob.look = look;
    if (kind == fx::MonsterShot::flesh)
      g.glob.scale = saw_near(s, at, t) ? kSawnScale : kFleshScale;
    g.glob.seed = uint32_t(entity) * 2654435761u + uint32_t(t * 1000);
    g.born = t - held_s;
    g.moved = t;
  }
  double by = 0;
  for (int k = 0; k < 3; ++k) {
    by += std::abs(at[k] - g.glob.at[k]);
    g.glob.at[k] = at[k];
  }
  if (by > 1e-4) {
    g.moved = t;
    g.landed = false;
    g.glob.speed = float(speed);
    for (int k = 0; k < 3; ++k) g.glob.way[k] = float(way[k]);
  }
  g.seen = t;
  std::erase_if(out.models, [entity](const Placed& p) { return p.entity == entity; });
  if (g.landed || fresh) return false;
  if (t - g.moved > kStillS) {
    g.landed = true;
    return true;
  }
  g.glob.age_s = float(t - g.born);
  g.glob.gone_s = 0;
  out.creatures.globs.push_back(g.glob);
  return false;
}

void land_splat(const FxScene& l, FxState& s, fx::MonsterShot kind, const sh::Vec3f& at,
                const double dir[3], double t, FxFrame& out, float scale) {
  const gr::SplatLook* const look = shot_splat(kind);
  if (look == nullptr || !l.map) return;
  gr::Splat p;
  p.look = look;
  const ge::camera::Vec3 e = engine_point(at);
  const double hit[3] = {e.x, e.y, e.z};
  double off = 0;
  const bool face = struck_face(*l.map, at, dir, p.normal, &off);
  for (int k = 0; k < 3; ++k) p.at[k] = hit[k], p.way[k] = dir[k];
  if (face) {
    for (int k = 0; k < 3; ++k) p.at[k] -= p.normal[k] * off;
  } else {  // a body, or the air: only what it throws
    p.on_body = true;
    for (int k = 0; k < 3; ++k) p.normal[k] = -dir[k];
  }
  p.born_s = t;
  p.scale = scale;
  p.floor_y = floor_under(*l.map, at, at);
  p.seed = s.seed++;
  out.creatures.splats.push_back(p);
  // Its light on the room as it bursts, off the wall so it falls on the wall round it too.
  FxState::MonsterSplash sp;
  for (int k = 0; k < 3; ++k) sp.at[k] = p.at[k] + p.normal[k] * kSplashOffM;
  sp.t = t;
  sp.kind = kind;
  s.monster_splashes.push_back(sp);
}

void burn_in(const FxScene& l, FxState& s, const sh::Vec3f& at, const double dir[3], double t,
             FxFrame& out) {
  static const gr::StrikeRound* const kBolt = gr::strike_round("round.bolt");
  double normal[3], off = 0;
  if (!l.map || !struck_face(*l.map, at, dir, normal, &off)) return;  // a body
  // Told half a unit off the face: a point behind it lies in no leaf that lists the face.
  const sh::Vec3f way = {float(dir[0]), float(dir[2]), float(dir[1])};
  const sh::Vec3f out_of = {float(normal[0]), float(normal[2]), float(normal[1])};
  const sh::Vec3f on = sh::mad(at, 0.5f - float(off / ge::bsp::kUnitM), out_of);
  strike_map(l, s, sh::mad(on, -kBeforeU, way), on, *kBolt, t, out);
}

void hold_tether(FxState& s, int entity, std::string_view look, const double from[3],
                 const double to[3], double t) {
  auto [it, fresh] = s.creatures.held.try_emplace(entity);
  CreatureState::Held& h = it->second;
  const gr::TetherLook* const is = gr::tether_look(look);
  if (fresh || h.told_as != is || t - h.told > kToldS) {
    h.born = h.eased = t;
    h.root_model = 0;
    h.tether.look = is;
    h.tether.seed = uint32_t(entity) * 2654435761u + uint32_t(t * 1000);
    for (int k = 0; k < 3; ++k) h.tether.from[k] = from[k], h.tether.to[k] = to[k];
  }
  h.told_as = is;
  for (int k = 0; k < 3; ++k) h.from[k] = from[k], h.to[k] = to[k];
  h.told = t;
}

void step_fx_creatures(const FxScene& l, FxState& s, double t, FxFrame& out) {
  if (!s.on.monsters || s.models == nullptr) {
    s.creatures.acting.clear();
    s.creatures.thrown.clear();
    s.creatures.held.clear();
    return;
  }
  step_bodies(l, s, t, out);
  // The bare light a caster's hands hold as he draws his power in: his gather is it.
  std::erase_if(out.models, [&s](const Placed& p) {
    return p.modelindex > 0 && size_t(p.modelindex) < s.models->kinds.size() &&
           s.models->kinds[size_t(p.modelindex)].effect == "monster.charge";
  });
  step_thrown(s, t, out);
  step_held(s, t, out);
}

}  // namespace shooters_edge::client
