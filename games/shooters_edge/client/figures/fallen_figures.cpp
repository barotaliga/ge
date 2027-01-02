// See fallen_figures.hpp.
//
// ge:summary Finds the figures that die each frame, lays their bodies down and lists them to draw
// ge:keywords ragdoll fall_models living stamp pose death_steps make_up_kind movers gibbed
// ge:skill shooter render
// ge:test tests/shooters_edge_fallen_test.cpp
#include "shooters_edge/client/figures/fallen_figures.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <utility>

#include "morph/model.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/classic/figure_frames.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/client/figures/guest_model.hpp"
#include "shooters_edge/client/figures/own_skeleton.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_models_internal.hpp"

namespace shooters_edge::client {

using namespace detail::world_models;
using ge::core::Vec3;

namespace {

constexpr double kAliveS = 0.5;    // a figure last seen alive this long ago is dying now
constexpr double kStampS = 0.1;    // the poses kept of the living are this far apart
constexpr double kBeforeS = 0.04;  // the least time a limb's way is measured over
constexpr uint8_t kSeenDying = 2;  // first seen by this step of its death, it still falls
constexpr double kForgetS = 1;     // a living figure not drawn this long is forgotten
// The kin of every player's figure: the corpse a game leaves of one may be drawn as another.
constexpr char kPlayerKin = 'p';

std::string stem(std::string_view name) {
  std::string s;
  for (char c : name) s.push_back(char(std::tolower(static_cast<unsigned char>(c))));
  while (!s.empty() && std::isdigit(static_cast<unsigned char>(s.back())) != 0) s.pop_back();
  return s;
}

// The number a frame's name ends with (death7: 7, death136: 136); -1 when none.
int64_t frame_number(std::string_view name) {
  size_t i = name.size();
  while (i > 0 && std::isdigit(static_cast<unsigned char>(name[i - 1])) != 0) i--;
  if (i == name.size() || name.size() - i > 9) return -1;
  int64_t n = 0;
  for (size_t k = i; k < name.size(); k++) n = n * 10 + (name[k] - '0');
  return n;
}

// The map's brush models that stand this frame, as boxes a body may lie on.
void list_movers(const WorldModels& m, const br::Map& map, std::span<const Placed> placed,
                 std::vector<FallenMover>& out) {
  for (const Placed& p : placed) {
    if (p.modelindex <= 0 || size_t(p.modelindex) >= m.brush_of.size()) continue;
    const uint32_t n = m.brush_of[size_t(p.modelindex)];
    if (n == 0 || n >= map.models.size()) continue;
    const br::Model& bm = map.models[n];
    const float lo[3] = {bm.mins[0] + p.origin.x, bm.mins[1] + p.origin.y, bm.mins[2] + p.origin.z};
    const float hi[3] = {bm.maxs[0] + p.origin.x, bm.maxs[1] + p.origin.y, bm.maxs[2] + p.origin.z};
    double a[3], b[3];
    br::to_engine(lo, a);
    br::to_engine(hi, b);
    FallenMover& mv = out.emplace_back();
    mv.entity = p.entity;
    for (int k = 0; k < 3; k++) mv.lo[k] = std::min(a[k], b[k]), mv.hi[k] = std::max(a[k], b[k]);
  }
}

// `p` (drawn as `k`) as it stands at `t`: its model, frames and place, as prepare_models has them.
LivingFigure::Stamp stand(const WorldModels& m, const Placed& p, const ModelKind& k, double t) {
  LivingFigure::Stamp s;
  s.t = t;
  const double at = k.synced ? t : t + double(uint32_t(p.entity) * 2654435761u % 1000) * 1e-3;
  s.model = k.first + models::frame_in(k.skins, p.skin, at);
  float f = 0;
  frames_of(k, p, at, s.pose.frame_a, s.pose.frame_b, f);
  s.pose.blend = f;
  s.pose.scale = p.scale;
  double w[3];
  to_world(p.origin, w);
  for (int c = 0; c < 3; c++) s.pose.position[c] = w[c];
  float ang[3];
  drawn_angles(k, p, t, ang);
  models::rotation_of(ang, m.alias_pitch_up, s.pose.rotation);
  return s;
}

// A pose's vertices in the world (m); false when its model does not hold the frames.
bool stood_verts(const WorldModels& m, const LivingFigure::Stamp& s, std::vector<Vec3>& out) {
  out.clear();
  if (s.model >= m.shapes.size()) return false;
  const std::vector<std::vector<float>>& frames = m.shapes[s.model].positions;
  if (s.pose.frame_a >= frames.size() || s.pose.frame_b >= frames.size()) return false;
  const std::vector<float>&a = frames[s.pose.frame_a], &b = frames[s.pose.frame_b];
  const ge::core::Quat q{double{s.pose.rotation[0]}, double{s.pose.rotation[1]},
                         double{s.pose.rotation[2]}, double{s.pose.rotation[3]}};
  const double f = s.pose.blend, scale = s.pose.scale;
  out.reserve(a.size() / 3);
  for (size_t i = 0; i + 2 < a.size(); i += 3) {
    double v[3];
    for (size_t c = 0; c < 3; c++) v[c] = (a[i + c] + (b[i + c] - a[i + c]) * f) * scale;
    const Vec3 r = ge::core::rotate(q, {v[0], v[1], v[2]});
    out.push_back({r.x + s.pose.position[0], r.y + s.pose.position[1], r.z + s.pose.position[2]});
  }
  return true;
}

struct Faller {
  WorldModels& m;
  FallenFigures& f;
  const FallenWorld& world;
  const FallIn& in;

  // The body `p` leaves from the pose `now`, reached from `was` (null: not known).
  int32_t lay(const Placed& p, const FallenFigure& figure, const ModelKind& k,
              const LivingFigure::Stamp& now, const LivingFigure::Stamp* was,
              const ToldDeath* told = nullptr) {
    const std::shared_ptr<const Makeup> made = makeup_now(k.makeup);
    if (made == nullptr || !fallen_fits(f.pool, *made) || !stood_verts(m, now, f.now)) return -1;
    Born born;
    born.figure = figure;
    for (int c = 0; c < 3; c++) born.figure.at[c] = now.pose.position[c];
    born.makeup = made;
    born.look = now.model;
    born.scale = now.pose.scale;
    born.verts = f.now;
    if (was != nullptr && was->model < m.shapes.size() && stood_verts(m, *was, f.before)) {
      born.before = f.before;
      born.dt = now.t - was->t;
    }
    if (told == nullptr) born.velocity = way_of(f.bodies, p.entity);
    const int32_t place = told != nullptr ? lay_told(f.bodies, world, born, *told, in.t)
                                          : lay_down(f.bodies, world, born, in.eye, in.t);
    if (place < 0) return -1;
    f.looks.resize(size_t(kFallenPlaces));
    FallenLook& look = f.looks[size_t(place)];
    look = {};
    look.placed = p;
    look.rest = now.model;
    return place;
  }

  // The same from the last pose it was drawn alive in.
  int32_t lay_living(const LivingFigure& l, const FallenFigure& figure) {
    Worn worn;
    const ModelKind& k = drawn_kind(m, l.placed, &worn);
    const LivingFigure::Stamp* was = nullptr;
    for (const LivingFigure::Stamp* s : {&l.before, &l.long_before})
      if (was == nullptr && s->model == l.now.model && l.now.t - s->t >= kBeforeS) was = s;
    return lay(l.placed, figure, k, l.now, was);
  }

  void meet(const Placed& p) {
    if (p.entity <= 0 || p.entity >= kCarriedEntity || p.modelindex <= 0 ||
        size_t(p.modelindex) >= m.kinds.size())
      return;
    Worn worn;
    const ModelKind& k = drawn_kind(m, p, &worn);
    const bool falls = k.is == ModelKind::Is::alias && k.kin != nullptr && k.makeup.valid();
    if (!falls && fallen_of(f.bodies, p.entity) < 0) {
      f.living.erase(p.entity);
      return;
    }
    LivingFigure::Stamp now;
    uint8_t step = 0;
    if (falls) {
      now = stand(m, p, k, in.t);
      // The frame it is on its way to: a death begins as soon as its first frame does.
      if (now.pose.frame_b < k.death_step.size()) step = k.death_step[now.pose.frame_b];
    }
    FallenFigure figure;
    figure.entity = p.entity;
    figure.modelindex = p.modelindex;
    figure.kin = k.kin;
    figure.dead = step > 0;
    to_world(p.origin, figure.at);
    int32_t place = meet_figure(f.bodies, figure, in.t);
    if (!falls) return;
    const auto it = f.living.find(p.entity);
    if (step == 0) {
      track_way(f.bodies, p.entity, figure.at, in.t);
      LivingFigure& l = it == f.living.end() ? f.living[p.entity] : it->second;
      if (l.kin != k.kin || l.now.model != now.model || in.t - l.now.t > kAliveS) l = {};
      if (l.now.model != gr::kNoMaterial && l.now.t - l.before.t >= kStampS) {
        l.long_before = l.before;
        l.before = l.now;
      }
      l.placed = p;
      l.kin = k.kin;
      l.now = now;
      return;
    }
    if (place < 0) {
      if (it != f.living.end() && it->second.kin == k.kin && in.t - it->second.now.t <= kAliveS)
        place = lay_living(it->second, figure);
      else if (step <= kSeenDying)
        place = lay(p, figure, k, now, nullptr);
    }
    f.living.erase(p.entity);
    if (place < 0) return;
    // The corpse a game leaves of a player wears none of his looks: his body keeps them.
    Placed& look = f.looks[size_t(place)].placed;
    if (look.entity == p.entity)
      look = p;
    else
      look.alpha = p.alpha, look.warp = p.warp;
  }

  // One a film tells is dead, as the frame has him: in the pose he died in, where he did.
  void meet_told(const Placed& p) {
    if (!p.death.told() || !p.death.body || p.entity <= 0 || p.entity >= kCarriedEntity ||
        p.modelindex <= 0 || size_t(p.modelindex) >= m.kinds.size())
      return;
    int32_t place = told_body(f.bodies, p.entity, p.death, in.t);
    if (place < 0) {
      Worn worn;
      const ModelKind& k = drawn_kind(m, p, &worn);
      if (k.is != ModelKind::Is::alias || k.kin == nullptr || !k.makeup.valid()) return;
      k.makeup.wait();  // a film waits for him: the picture is the same at every showing
      Placed still = p;
      still.frame_from = -1;
      still.lerp = false;
      FallenFigure figure;
      figure.entity = p.entity;
      figure.modelindex = p.modelindex;
      figure.kin = k.kin;
      figure.dead = true;
      place = lay(still, figure, k, stand(m, still, k, in.t - p.death.since_s), nullptr, &p.death);
      if (place < 0) return;
    }
    step_told(f.bodies, world, place, in.t);
    f.looks[size_t(place)].placed = p;
  }

  void tear(int entity) {
    int32_t place = fallen_of(f.bodies, entity);
    if (place < 0) {
      const auto it = f.living.find(entity);
      if (it == f.living.end()) return;
      const LivingFigure l = std::move(it->second);
      f.living.erase(it);
      FallenFigure figure;
      figure.entity = entity;
      figure.modelindex = l.placed.modelindex;
      figure.kin = l.kin;
      figure.dead = true;
      place = lay_living(l, figure);
    }
    burst_fallen(f.bodies, world, place, in.t);
  }
};

// `b` in place `place` as the frame's list has it.
Placed body_placed(const FallenFigures& f, const Fallen& b, int32_t place) {
  Placed p = f.looks[size_t(place)].placed;
  p.entity = b.entity != 0 ? b.entity : kFallenEntity + int(place);
  p.fallen = place;
  const Vec3 mid = fallen_middle(b);
  p.origin = {float(mid.x / br::kUnitM), float(mid.z / br::kUnitM), float(mid.y / br::kUnitM)};
  p.angles = {0, 0, 0};
  p.turns = p.turns_as_q2 = p.spinning = p.bobs = false;
  p.frame_from = -1;
  p.lerp = false;
  p.cut = false;
  p.vwep = 0;
  p.vwep_bare = false;
  p.carried = 0;
  p.bleeds = b.burst;  // in pieces: what hides a game's gibs hides them
  return p;
}

// `placed` with the bodies in their figures' place.
std::span<const Placed> with_bodies(ge::gpu::Device* d, WorldModels& m,
                                    std::span<const Placed> placed, const FallIn& in) {
  FallenFigures& f = m.fallen;
  bool any = false;
  for (size_t i = 0; i < f.bodies.bodies.size(); i++) {
    const Fallen& b = f.bodies.bodies[i];
    if (!b.used) continue;
    any = true;
    GE_ZONE("fallen.write");
    write_fallen(m.has_morph ? d : nullptr, m.has_morph ? &m.morph : nullptr, m.shapes, f.pool, b,
                 int32_t(i), m.shapes[f.looks[i].rest]);
  }
  if (!any) return placed;

  f.placed.clear();
  for (const Placed& p : placed) {
    // What it carried goes with it: a weapon of its own model is the item its game drops.
    const int of = p.entity >= kCarriedEntity ? p.entity % kCarriedEntity : p.entity;
    if (of > 0 && fallen_of(f.bodies, of) >= 0) continue;
    f.placed.push_back(p);
  }
  for (size_t i = 0; i < f.bodies.bodies.size(); i++) {
    const Fallen& b = f.bodies.bodies[i];
    if (!b.used) continue;
    const bool eyes = in.own > 0 && b.entity == in.own && b.seen != f.bodies.frame;
    if (eyes && !b.burst) continue;  // left out of the list: these are his own eyes
    f.placed.push_back(body_placed(f, b, int32_t(i)));
  }
  return f.placed;
}

}  // namespace

std::vector<uint8_t> death_steps(std::span<const std::string> names, std::string_view path,
                                 std::span<const DyingAct> acts) {
  std::vector<uint8_t> out(names.size(), 0);
  std::string last;
  int64_t last_n = -1;
  uint8_t step = 0;
  for (size_t i = 0; i < names.size(); i++) {
    if (models::frame_kind(names[i]) != models::FrameKind::death) {
      step = 0;
      last.clear();
      continue;
    }
    // death136 then death201 are two deaths (a hundred a death), death9 then death10 one.
    const std::string s = stem(names[i]);
    const int64_t n = frame_number(names[i]);
    const bool next = s == last && (n < 0 || last_n < 0 || n == last_n + 1);
    step = next && step < 255 ? uint8_t(step + 1) : uint8_t(1);
    last = s;
    last_n = n;
    if (std::ranges::any_of(acts, [&](const DyingAct& a) {
          return a.model == path && int(i) >= a.first && int(i) <= a.last;
        }))
      step = 0;
    out[i] = step;
  }
  return out;
}

void make_up_kind(ModelKind& k, const gr::MorphModel& mesh, const mo::Model& model,
                  std::string_view path, const std::string& kept_as, ModelMemo* memo,
                  const ge::classic::OwnFigure* own) {
  const bool player = k.player || k.figure || player_file(path);
  if (model.frames.empty() || mesh.positions.size() != model.frames.size()) return;
  std::string_view marks;
  std::span<const DyingAct> acts;
  for (const ClientModule* cm : client_modules())
    if (marks.empty() && cm->corpse_marks != nullptr) {
      marks = cm->corpse_marks(path);
      acts = cm->dying_acts;
    }
  if (marks.empty() && player) marks = kHumanMarks;
  if (marks.empty() && own == nullptr) return;
  std::vector<std::string> names;
  names.reserve(model.frames.size());
  for (const mo::Frame& fr : model.frames) names.push_back(fr.name);
  k.death_step = death_steps(names, path, acts);
  if (std::ranges::all_of(k.death_step, [](uint8_t s) { return s == 0; })) return;
  k.kin = player ? static_cast<const void*>(&kPlayerKin) : marks.data();
  if (memo != nullptr)
    if (const auto it = memo->makeups.find(kept_as); it != memo->makeups.end()) {
      k.makeup = it->second;
      return;
    }
  const auto frames = uint32_t(model.frames.size());
  ge::ragdoll::Skeleton bones;
  int32_t marked = 0;
  if (own != nullptr && own_skeleton(*own, model, bones, marked))
    k.makeup = makeup_later(mesh, frames, bones, marked);
  else if (!marks.empty())
    k.makeup = makeup_later(mesh, frames, names, marks, path);
  if (memo != nullptr) memo->makeups[kept_as] = k.makeup;
}

void fall_told(WorldModels& m, const br::Map& map, std::span<const Placed> placed,
               const FallenWorld& in, double t) {
  FallenFigures& f = m.fallen;
  if (!in.there() || !f.pool.there()) return;
  FallenWorld world = in;
  world.blows = {};
  world.gravity_m = kGravityUnits * br::kUnitM;
  f.movers.clear();
  list_movers(m, map, placed, f.movers);
  world.movers = f.movers;
  begin_told(f.bodies, t);
  f.living.clear();
  Faller faller{m, f, world, {.world = &world, .gibbed = {}, .t = t, .told = true}};
  for (const Placed& p : placed) faller.meet_told(p);
  end_told(f.bodies);
}

std::span<const Placed> fall_models(ge::gpu::Device* d, WorldModels& m, const br::Map& map,
                                    std::span<const Placed> placed, const FallIn& in) {
  FallenFigures& f = m.fallen;
  f.movers.clear();
  if (in.world != nullptr) list_movers(m, map, placed, f.movers);
  if (in.world == nullptr || !in.world->there() || !f.pool.there()) {
    clear_fallen(f.bodies);
    f.living.clear();
    return placed;
  }
  if (in.told) {
    fall_told(m, map, placed, *in.world, in.t);
    return with_bodies(d, m, placed, in);
  }
  FallenWorld world = *in.world;
  // A jump in time: who died and how each stood belong to the moment left (the effects' own clock,
  // `in.t`, runs on over it).
  if (std::exchange(f.jumps, in.jumps) != in.jumps) clear_fallen(f.bodies), f.living.clear();
  if (in.t < f.bodies.t - 1e-3) f.living.clear();
  begin_fallen(f.bodies, in.t);
  std::erase_if(f.living, [&](const auto& l) { return in.t - l.second.now.t > kForgetS; });
  world.movers = f.movers;

  Faller faller{m, f, world, in};
  {
    GE_ZONE("fallen.meet");
    for (const Placed& p : placed) faller.meet(p);
    for (const int entity : in.gibbed) faller.tear(entity);
  }
  {
    GE_ZONE("fallen.step");
    step_fallen(f.bodies, world, in.eye, in.t);
  }
  return with_bodies(d, m, placed, in);
}

bool killed_outright(const WorldModels& m, int entity, int modelindex) {
  const auto it = m.fallen.living.find(entity);
  if (it == m.fallen.living.end() || it->second.placed.modelindex == modelindex) return false;
  Worn worn;
  const std::shared_ptr<const Makeup> made =
      makeup_now(drawn_kind(m, it->second.placed, &worn).makeup);
  return made != nullptr && fallen_fits(m.fallen.pool, *made);
}

}  // namespace shooters_edge::client
