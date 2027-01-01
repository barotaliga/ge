// Quake III Arena's dead players: their bones from their three models' poses, the blows the scene's
// effects show, who is laid down, stepped and torn apart (q3_fallen.hpp).
//
// ge:summary Quake III Arena's dead: bones worked out, blows read off the scene, laid down, burst
// ge:keywords ragdoll fallen q3 q3-fallen makeup killing-blow rail gib burst corpse mover
// ge:skill shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#include "shooters_edge/games/q3/client/q3_fallen.hpp"

#include <algorithm>
#include <cmath>
#include <mutex>
#include <string>
#include <utility>

#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/q3/client/q3_corpse_marks.hpp"
#include "shooters_edge/games/q3/client/q3_gibs.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_figure_files.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
namespace ca = ge::classic::app;
namespace rg = ge::ragdoll;
using ge::core::Vec3;
using ge::detail::add;
using ge::detail::dot;
using ge::detail::length;
using ge::detail::mul;
using ge::detail::sub;
using ge::shooter::Vec3f;

namespace {

constexpr double kUnitM = ge::bsp::kUnitM;
constexpr double kAliveS = 0.5;     // a figure last drawn standing this long ago is dying now
constexpr double kStampS = 0.1;     // the poses kept of the living are this far apart
constexpr double kBeforeS = 0.04;   // the least time a limb's way is measured over
constexpr double kLyingM = 3;       // a burst this near a body's middle is that body's
constexpr float kStoodUnits = 48;   // a burst this near where a figure stood is that figure's
constexpr double kKillS = 0.3;      // the blow that killed him landed within this long
constexpr double kKillM = 1.6;      // and a round this near his middle
constexpr double kRailM = 1.0;      // a rail this near a body's middle went through it
constexpr double kPushShare = 0.7;  // how much of the push along that blow is given where it struck
constexpr double kPushMost = 6;     // m/s
constexpr double kPushLeast = 0.3;  // so the blow counts as one
constexpr double kBlastLift = 0.3;  // a blast throws up as well as away
constexpr int32_t kClipSamples = 4;  // the frames of a clip the bones are found from
constexpr double kDripMs = 1.2;      // a torn piece slower than this drips no blood
constexpr double kKeepLookS = 0.5;

// Every figure of the game is one kind of body: a corpse left where a player lay is his.
constexpr char kKin = 0;

// What a weapon's hit on a body counts as.
effects::BloodBy hit_by(int32_t weapon) {
  switch (weapon) {
    case gc::kQ3Gauntlet:
      return effects::BloodBy::blade;
    case gc::kQ3Machinegun:
    case gc::kQ3Chaingun:
    case gc::kQ3Shotgun:
      return effects::BloodBy::pellet;
    case gc::kQ3LightningGun:
      return effects::BloodBy::arc;
    case gc::kQ3Nailgun:
      return effects::BloodBy::nail;
    default:
      return effects::BloodBy::any;
  }
}

// The point of the line from `a` to `b` nearest `p`.
Vec3 nearest_on(const Vec3& a, const Vec3& b, const Vec3& p) {
  const Vec3 d = sub(b, a);
  const double len2 = dot(d, d);
  const double f = len2 > 0 ? std::clamp(dot(sub(p, a), d) / len2, 0.0, 1.0) : 0;
  return add(a, mul(d, f));
}

Vec3 unit_or_up(const Vec3& v) {
  const double l = length(v);
  return l > 1e-9 ? mul(v, 1 / l) : Vec3{0, 1, 0};
}

void put(const Vec3& v, double out[3]) { out[0] = v.x, out[1] = v.y, out[2] = v.z; }

// The poses a figure's bones are found from: at rest first (the marked one), then through what it
// does on its feet, falling and lying.
std::vector<gc::Q3FigurePose> poses_of(const gc::Q3AnimTable& table) {
  const auto pose = [&](int32_t legs, int32_t legs_step, int32_t torso, int32_t torso_step) {
    gc::Q3FigurePose p;
    for (auto* axes : {&p.legs, &p.torso, &p.head}) *axes = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    const gc::Q3Clip &l = table.clips[size_t(legs)], &t = table.clips[size_t(torso)];
    bool held = false;
    p.legs_frame = p.legs_before = gc::q3_clip_frame(l, legs_step, &held);
    p.torso_frame = p.torso_before = gc::q3_clip_frame(t, torso_step, &held);
    return p;
  };
  std::vector<gc::Q3FigurePose> out{pose(gc::kQ3LegsIdle, 0, gc::kQ3TorsoStand, 0)};
  static constexpr std::pair<int32_t, int32_t> kWith[] = {
      {gc::kQ3AnimDeath1, gc::kQ3AnimDeath1},         {gc::kQ3AnimDeath2, gc::kQ3AnimDeath2},
      {gc::kQ3AnimDeath3, gc::kQ3AnimDeath3},         {gc::kQ3LegsRun, gc::kQ3TorsoAttack},
      {gc::kQ3LegsWalkCrouched, gc::kQ3TorsoAttack2}, {gc::kQ3LegsJump, gc::kQ3TorsoGesture},
      {gc::kQ3LegsSwim, gc::kQ3TorsoRaise},           {gc::kQ3LegsBack, gc::kQ3TorsoDrop}};
  for (const auto& [legs, torso] : kWith) {
    const int32_t ln = std::max(table.clips[size_t(legs)].count, 1);
    const int32_t tn = std::max(table.clips[size_t(torso)].count, 1);
    for (int32_t s = 0; s < kClipSamples; ++s)
      out.push_back(
          pose(legs, s * (ln - 1) / (kClipSamples - 1), torso, s * (tn - 1) / (kClipSamples - 1)));
  }
  return out;
}

// The bones of each body and head worked out so far, kept from map to map.
struct MadeUp {
  std::mutex lock;
  std::unordered_map<std::string, MakeupLater> by_name;
};
MadeUp& made_up() {
  static MadeUp all;
  return all;
}

}  // namespace

void wait_q3_makeups() {
  std::vector<MakeupLater> all;
  {
    const std::lock_guard<std::mutex> hold(made_up().lock);
    for (const auto& [name, made] : made_up().by_name) all.push_back(made);
  }
  for (const MakeupLater& m : all)
    if (m.valid()) m.wait();
}

namespace {

MakeupLater make_up_figure(const gc::content::Q3FigureFiles& files, std::string_view model,
                           const std::string& name) {
  MakeupFrames m;
  std::vector<float> at;
  std::vector<uint32_t> tris;
  ge::morph::Blended scratch;
  const std::vector<gc::Q3FigurePose> poses = poses_of(files.table);
  for (const gc::Q3FigurePose& p : poses) {
    ca::q3_figure_points(files, p, {0, 0, 0}, at, tris, scratch);
    if (at.empty() || (m.verts != 0 && at.size() != size_t(m.verts) * 3)) return {};
    m.verts = uint32_t(at.size() / 3);
    for (size_t v = 0; v < at.size(); v += 3)
      m.at.push_back(mirrored(q3_to_world({at[v], at[v + 1], at[v + 2]})));
    if (m.tris.empty()) m.tris = tris;
    ++m.frames;
  }
  const gc::Q3FigurePlaces hung =
      gc::q3_place_figure(poses[0], files.legs.levels[0], files.torso.levels[0], {0, 0, 0});
  const auto joint = [](const std::array<float, 3>& o) {
    return mirrored(q3_to_world({o[0], o[1], o[2]}));
  };
  const JointsKnown known{.waist = joint(hung.torso.origin), .nape = joint(hung.head.origin)};
  return makeup_later(std::move(m), q3_corpse_marks(model), known, name);
}

}  // namespace

Vec3 q3_to_world(const Vec3f& v) {
  return {double(v.x) * kUnitM, double(v.z) * kUnitM, double(v.y) * kUnitM};
}
Vec3f q3_to_map(const Vec3& w) {
  return {float(w.x / kUnitM), float(w.z / kUnitM), float(w.y / kUnitM)};
}

uint32_t Q3Fallen::add_look(const gc::content::Q3FigureFiles& files, const ca::Q3FigureLook& look,
                            std::string_view model, std::string_view head) {
  Look l;
  l.files = &files;
  uint32_t vertex = 0, index = 0;
  const std::pair<const gc::content::Q3Model*, const ca::Q3ModelLook*> parts[] = {
      {&files.legs, &look.legs}, {&files.torso, &look.torso}, {&files.head, &look.head}};
  bool whole = true;
  for (const auto& [part, drawn] : parts) {
    if (part->levels.empty()) {
      whole = false;
      break;
    }
    const ge::morph::Model& mesh = part->levels[0];
    l.mesh.surface_of.resize((index + mesh.indices.size()) / 3, -1);
    for (size_t s = 0; s < mesh.surfaces.size(); ++s) {
      const ge::morph::Surface& from = mesh.surfaces[s];
      if (drawn->rows.empty() || s >= drawn->rows[0].size()) continue;
      if (drawn->rows[0][s] == ca::kQ3NoMaterial) continue;
      const uint32_t first = index + from.first_index;
      for (uint32_t t = 0; t < from.index_count / 3; ++t)
        if (first / 3 + t < l.mesh.surface_of.size())
          l.mesh.surface_of[first / 3 + t] = int32_t(l.mesh.surfaces.size());
      l.mesh.surfaces.push_back({drawn->rows[0][s], vertex + from.first_vertex, from.vertex_count,
                                 first, from.index_count});
    }
    l.mesh.st.insert(l.mesh.st.end(), mesh.st.begin(), mesh.st.end());
    vertex += mesh.vertex_count();
    index += uint32_t(mesh.indices.size());
  }
  if (whole && l.mesh.st.size() == size_t(vertex) * 2) {
    const std::string name =
        "models/players/" + std::string(model) + " " + std::string(head.empty() ? model : head);
    MadeUp& all = made_up();
    const std::scoped_lock hold(all.lock);
    const auto [it, fresh] = all.by_name.try_emplace(name);
    if (fresh) it->second = make_up_figure(files, model, name);
    l.makeup = it->second;
  }
  looks_.push_back(std::move(l));
  return uint32_t(looks_.size() - 1);
}

const Makeup* Q3Fallen::bones(uint32_t look) const {
  if (look >= looks_.size() || !looks_[look].makeup.valid()) return nullptr;
  return looks_[look].makeup.get().get();
}

bool Q3Fallen::points(const Stand& s, std::vector<Vec3>& out) {
  out.clear();
  if (s.look >= looks_.size()) return false;
  ca::q3_figure_points(*looks_[s.look].files, s.pose, {s.origin.x, s.origin.y, s.origin.z},
                       positions_, tris_, blended_);
  out.reserve(positions_.size() / 3);
  for (size_t v = 0; v + 2 < positions_.size(); v += 3)
    out.push_back(q3_to_world({positions_[v], positions_[v + 1], positions_[v + 2]}));
  return !out.empty();
}

// The scene's fresh effects as blows. A blast's and a round's are where they are; a rail leaves no
// mark on what it goes through, so it is given to each body and each figure standing on its line.
void Q3Fallen::note_blows(const Q3Scene& scene) {
  std::erase_if(blows_, [&](const BodyBlow& b) { return b.t > t_ || t_ - b.t > kBlowKeepS; });
  struct Load {  // a shotgun's pellets in one body are one blow
    int32_t owner = -1;
    int count = 0;
    Vec3 at{0, 0, 0}, way{0, 0, 0};
  };
  std::vector<Load> loads;
  const auto round = [&](effects::BloodBy by, int count, const Vec3& at, const Vec3& way) {
    double p[3], d[3];
    put(at, p);
    put(unit_or_up(way), d);
    blows_.push_back(round_blow(by, count, p, d, t_));
  };
  for (const Q3SceneEffect& e : scene.effects) {
    if (!e.fresh) continue;
    const Vec3 at = q3_to_world(e.at);
    if (e.kind == Q3EffectKind::burst && e.ball) {
      double p[3];
      put(at, p);
      blows_.push_back(blast_blow(p, t_));
    } else if (e.kind == Q3EffectKind::blood) {
      const Vec3 way = e.from_muzzle ? sub(at, q3_to_world(e.to)) : mul(q3_to_world(e.facing), -1);
      if (e.weapon == gc::kQ3Shotgun) {
        auto l = std::ranges::find_if(loads, [&](const Load& o) { return o.owner == e.owner; });
        if (l == loads.end()) l = loads.insert(loads.end(), Load{.owner = e.owner});
        l->count++;
        l->at = add(l->at, at);
        l->way = add(l->way, unit_or_up(way));
      } else {
        round(hit_by(e.weapon), 1, at, way);
      }
    } else if (e.kind == Q3EffectKind::rail) {
      const Vec3 to = q3_to_world(e.to), way = sub(to, at);
      const auto through = [&](const Vec3& middle) {
        const Vec3 near = nearest_on(at, to, middle);
        if (length(sub(near, middle)) > kRailM) return;
        round(effects::BloodBy::any, 1, near, way);
        BodyBlow& b = blows_.back();
        const SlugLine line{{at.x, at.y, at.z}, {to.x, to.y, to.z}, t_};
        mark_slug_blows({&b, 1}, {&line, 1});
      };
      for (const Fallen& b : bodies_.bodies)
        if (b.used) through(fallen_middle(b));
      for (const auto& [entity, l] : living_) through(q3_to_world(l.now.origin));
    }
  }
  for (const Load& l : loads)
    round(effects::BloodBy::pellet, l.count, mul(l.at, 1.0 / l.count), l.way);
}

void Q3Fallen::forget() {
  clear_fallen(bodies_);
  living_.clear();
  blows_.clear();
}

void Q3Fallen::begin(const ThingsFrame& f, const Q3Scene& scene) {
  torn_.clear();
  drips_.clear();
  laid_.clear();
  meshes_.clear();
  told_ = f.fx != nullptr && f.fx->told_deaths;
  on_ = f.picture != nullptr && f.map != nullptr &&
        (told_ || (f.picture->ce.ragdolls && !f.classic &&
                   gc::look::look_of(*f.picture) == gc::look::Look::modern));
  if (!on_) {
    if (!bodies_.bodies.empty()) clear_fallen(bodies_);
    living_.clear();
    blows_.clear();
    return;
  }
  GE_ZONE("world.fallen");
  const double was_t = t_;
  t_ = double(scene.time_ms) / 1000;
  const bool wound = t_ < bodies_.t - 1e-3;  // the clock went back: a recording sought
  if (map_ != f.map || tracer_ == nullptr) {
    clear_fallen(bodies_);
    living_.clear();
    tracer_ = std::make_unique<ge::bsp::BrushTracer>(*f.map);
    map_ = f.map;
  }
  if (told_) {
    living_.clear();
    blows_.clear();
    begin_told(bodies_, t_);
    world_ = {};
    world_.brushes = tracer_.get();
    world_.brush_mask = uint32_t(gc::kQ3MaskDeadSolid);
    world_.gravity_m = kGravityUnits * kUnitM;
    world_.movers = f.movers;
    bleed(was_t);
    return;
  }
  if (wound) living_.clear();
  begin_fallen(bodies_, t_);
  std::erase_if(living_, [&](const auto& l) { return t_ - l.second.now.t > kKeepLookS; });
  if (f.eye != nullptr) put(q3_to_world({f.eye->eye[0], f.eye->eye[1], f.eye->eye[2]}), eye_);
  note_blows(scene);
  world_ = {};
  world_.brushes = tracer_.get();
  world_.brush_mask = uint32_t(gc::kQ3MaskDeadSolid);
  world_.blows = blows_;
  world_.gravity_m = kGravityUnits * kUnitM * kFallenGravity;
  world_.movers = f.movers;
  for (const Q3SceneEffect& e : scene.effects)
    if (e.kind == Q3EffectKind::gibs && e.fresh) burst(e.at);
  step_fallen(bodies_, world_, eye_, t_);
  bleed(was_t);
}

void Q3Fallen::bleed(double from_t) {
  const Q3GibDrips due =
      q3_gib_drips(int32_t(std::lround(from_t * 1000)), int32_t(std::lround(t_ * 1000)));
  if (due.first > due.to_ms) return;
  for (const Fallen& b : bodies_.bodies) {
    if (!b.used || !b.burst) continue;
    for (int32_t i = 0; i < b.corpse.parts; ++i) {
      const size_t at = size_t(i);
      if (b.corpse.island[at] != i || b.corpse.asleep[at]) continue;
      if (b.corpse.body->part[at].tissue != ge::ragdoll::Tissue::flesh) continue;
      const ge::ragdoll::FleshPart& p = b.corpse.part[at];
      if (length(p.v) > kDripMs) drips_.push_back(q3_to_map(out_of_body(b, p.at.p)));
    }
  }
}

// The body the game bursts at `at`: one lying there, else the figure it killed so.
void Q3Fallen::burst(const Vec3f& at) {
  const Vec3 w = q3_to_world(at);
  int32_t place = -1;
  double best = kLyingM;
  for (size_t i = 0; i < bodies_.bodies.size(); ++i) {
    const Fallen& b = bodies_.bodies[i];
    if (!b.used || b.burst) continue;
    // By where the game has it as well: a body thrown far lies elsewhere than its corpse does.
    double d = length(sub(fallen_middle(b), w));
    if (b.entity != 0)
      d = std::min(d, length(sub({b.entity_at[0], b.entity_at[1], b.entity_at[2]}, w)));
    if (d < best) best = d, place = int32_t(i);
  }
  auto stood = living_.end();
  float near = kStoodUnits;
  for (auto l = living_.begin(); l != living_.end(); ++l) {
    const float d = ge::shooter::length(l->second.now.origin - at);
    if (d < near) near = d, stood = l;
  }
  // One who stood right there goes before a corpse some way off.
  if (stood != living_.end() && (place < 0 || double(near) * kUnitM < best)) {
    const Living l = stood->second;
    const Stand* before = nullptr;
    for (const Stand* s : {&l.before, &l.long_before})
      if (before == nullptr && s->look == l.now.look && l.now.t - s->t >= kBeforeS) before = s;
    const int32_t made = lay(stood->first, l.now, before, false);
    if (made >= 0) {
      place = made;
      living_.erase(stood);
    }
  }
  if (place < 0) return;
  burst_fallen(bodies_, world_, place, t_);
  torn_.push_back(at);
}

int32_t Q3Fallen::lay(int32_t entity, const Stand& now, const Stand* before, bool blows) {
  if (now.look >= looks_.size()) return -1;
  Born born;
  born.makeup = makeup_now(looks_[now.look].makeup);
  if (born.makeup == nullptr || !points(now, now_)) return -1;
  born.figure.entity = entity + 1;
  born.figure.kin = &kKin;
  born.figure.dead = true;
  put(q3_to_world(now.origin), born.figure.at);
  born.look = now.look;
  born.verts = now_;
  if (before != nullptr && points(*before, before_)) {
    born.before = before_;
    born.dt = now.t - before->t;
  }
  born.velocity = q3_to_world({now.velocity[0], now.velocity[1], now.velocity[2]});
  born.blows = blows;

  // The push of the blow that killed him, taken out of the speed the game gave all of him.
  FallenWorld world = world_;
  BodyBlow killer;
  if (blows) {
    const Vec3 middle = q3_to_world(now.origin);
    double most = 0;
    for (const BodyBlow& w : blows_) {
      if (w.speed <= 0 || t_ - w.t > kKillS) continue;
      const double off = length(sub(Vec3{w.at[0], w.at[1], w.at[2]}, middle));
      if (off > (w.blast() ? w.reach : kKillM)) continue;
      const double damage = w.blast() ? blast_damage_at(off) : w.damage;
      if (damage > most) most = damage, killer = w;
    }
    if (most > 0) {
      const Vec3 from{killer.at[0], killer.at[1], killer.at[2]};
      const Vec3 way = killer.blast() ? unit_or_up(add(sub(middle, from), Vec3{0, kBlastLift, 0}))
                                      : Vec3{killer.dir[0], killer.dir[1], killer.dir[2]};
      const double push = std::clamp(dot(born.velocity, way), 0.0, kPushMost) * kPushShare;
      born.velocity = sub(born.velocity, mul(way, push));
      const double share =
          killer.blast() ? std::max(0.3, 1 - length(sub(from, middle)) / killer.reach) : 1;
      killer.speed = std::max(push, kPushLeast) / share;
      killer.reach = std::max(killer.reach, kKillM);
      killer.t = t_;
      world.blows = {&killer, 1};
    } else {
      born.blows = false;
    }
  }
  const int32_t place = lay_down(bodies_, world, born, eye_, t_);
  if (place >= 0) laid_.push_back({entity, bodies_.bodies[size_t(place)].serial});
  return place;
}

int32_t Q3Fallen::meet(const Figure& figure) {
  if (!on_ || told_ || figure.pose == nullptr) return -1;
  Stand now{figure.look, *figure.pose, figure.origin, figure.velocity, t_};
  FallenFigure as;
  as.entity = figure.entity + 1;
  as.kin = &kKin;
  as.dead = figure.dead;
  put(q3_to_world(figure.origin), as.at);
  const int32_t place = meet_figure(bodies_, as, t_);
  if (place >= 0) return place;
  const auto it = living_.find(figure.entity);
  if (!figure.dead) {
    Living& l = it == living_.end() ? living_[figure.entity] : it->second;
    if (l.now.look != now.look || t_ - l.now.t > kAliveS) l = {};
    if (l.now.look != ~0u && l.now.t - l.before.t >= kStampS) {
      l.long_before = l.before;
      l.before = l.now;
    }
    l.now = now;
    return -1;
  }
  const bool known =
      it != living_.end() && it->second.now.look == now.look && t_ - it->second.now.t <= kAliveS;
  if (!known && !figure.dying) return -1;
  const Living l = known ? it->second : Living{};
  if (it != living_.end()) living_.erase(it);
  // From how he stood when last alive, where he is now.
  Stand from = known ? l.now : now;
  from.origin = now.origin;
  from.velocity = now.velocity;
  from.t = t_;
  Stand was;
  bool moved = false;
  for (const Stand* s : {&l.before, &l.long_before}) {
    if (moved || !known || s->look != now.look || l.now.t - s->t < kBeforeS) continue;
    was = *s;
    was.t = t_ - (l.now.t - s->t);
    moved = true;
  }
  return lay(figure.entity, from, moved ? &was : nullptr, true);
}

int32_t Q3Fallen::meet_told(const Q3SceneFigure& figure, uint32_t look,
                            const gc::Q3FigurePose& pose) {
  if (!on_ || !told_ || !figure.death.body) return -1;
  int32_t place = told_body(bodies_, figure.entity + 1, figure.death, t_);
  if (place < 0) {
    if (look >= looks_.size() || !looks_[look].makeup.valid()) return -1;
    looks_[look].makeup.wait();  // a film waits for him: the picture is the same at every showing
    Born born;
    born.makeup = makeup_now(looks_[look].makeup);
    if (born.makeup == nullptr || !points({look, pose, figure.origin, {}, t_}, now_)) return -1;
    born.figure.entity = figure.entity + 1;
    born.figure.kin = &kKin;
    born.figure.dead = true;
    put(q3_to_world(figure.origin), born.figure.at);
    born.look = look;
    born.verts = now_;
    place = lay_told(bodies_, world_, born, figure.death, t_);
    if (place < 0) return -1;
    laid_.push_back({figure.entity, bodies_.bodies[size_t(place)].serial});
  }
  step_told(bodies_, world_, place, t_);
  return place;
}

Q3ThingSize Q3Fallen::room(const Q3ThingSize& figure) {
  const ge::bsp::app::MeshRoom all =
      FallenMeshes::room({figure.meshes, figure.vertices, figure.indices});
  return {all.meshes, all.vertices, all.indices};
}

void Q3Fallen::draw(const ThingsFrame& f, ca::Q3MeshList& list, const ge::bsp::app::MeshRoom& most,
                    const ca::Q3FrameEyes& eyes, int32_t own, bool own_shown) {
  meshes_.clear();
  if (!on_) return;
  if (told_) end_told(bodies_);
  meshes_.draw({f, bodies_, list, most, eyes, own, own_shown}, [&](const Fallen& b) {
    return FallenDress{b.look < looks_.size() ? &looks_[b.look].mesh : nullptr};
  });
}

Vec3f Q3Fallen::middle(int32_t place) const {
  if (place < 0 || size_t(place) >= bodies_.bodies.size()) return {};
  return q3_to_map(fallen_middle(bodies_.bodies[size_t(place)]));
}

}  // namespace shooters_edge::client
