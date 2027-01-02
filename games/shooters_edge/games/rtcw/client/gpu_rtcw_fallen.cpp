// Who falls, struck by what, burst and drawn (gpu_rtcw_fallen.hpp).
//
// ge:summary Return to Castle Wolfenstein's dead: bones found, blows heard, laid down, burst, risen
// ge:keywords rtcw ragdoll fallen makeup killing-blow burst gib revive rtcw_fallen
// ge:skill shooter
// ge:test tests/rtcw_looks_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_fallen.hpp"

#include <algorithm>
#include <cmath>
#include <mutex>

#include "bsp/trace.hpp"
#include "detail/vec.hpp"
#include "prof/zones.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_corpse_marks.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_night.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
using ge::core::Vec3;
using ge::detail::length;
using ge::detail::sub;

namespace {

constexpr double kUnitM = ge::bsp::kUnitM;
constexpr double kAliveS = 0.5;    // one last seen on its feet this long ago has only now died
constexpr double kApartS = 0.1;    // the stands kept of the living are this far apart
constexpr double kLeastS = 0.04;   // the least time a limb's way is measured over
constexpr double kRisenM = 1.6;    // one alive again this near its body has got up from it
constexpr double kTornNewS = 0.1;  // a film's dead torn no longer ago than this are torn just now
constexpr float kShoulder = 40;    // units over a shooter's origin its rounds leave from
constexpr char kKin = 0;           // a match's corpse is a body of the player it was

// How its bodies are drawn.
constexpr FallenMeshRules kRules{.fog_radius = 48,
                                 .light_up = 8,
                                 .least_light = 0,
                                 .torn_vertices = 16000,
                                 .torn_indices = 72000};

Vec3 world_of(const float* at) {
  return {double(at[0]) * kUnitM, double(at[2]) * kUnitM, double(at[1]) * kUnitM};
}

void put(const Vec3& v, double (&out)[3]) { out[0] = v.x, out[1] = v.y, out[2] = v.z; }

// The bones of each figure found so far, from map to map.
struct Bones {
  std::mutex lock;
  std::map<std::string, MakeupLater, std::less<>> by_name;
};
Bones& bones() {
  static Bones all;
  return all;
}

}  // namespace

std::vector<std::string> wait_rtcw_makeups() {
  std::vector<std::pair<std::string, MakeupLater>> all;
  {
    const std::scoped_lock hold(bones().lock);
    all.assign(bones().by_name.begin(), bones().by_name.end());
  }
  std::vector<std::string> without;
  for (const auto& [name, made] : all)
    if (!made.valid() || made.get() == nullptr) without.push_back(name);
  return without;
}

RtcwFallen::RtcwFallen() : meshes_(kRules) {}

void RtcwFallen::read(const ThingsRead& r, const RtcwMaterialRows* materials) {
  materials_ = materials;
  meshes_.read(r);
}

// Room for every place's body torn at every joint. What plays over a body takes of what the others
// leave: a room of its own for each would be four times as much, all but never filled.
ge::bsp::app::MeshRoom RtcwFallen::room(const ge::bsp::app::MeshRoom& figure) {
  return FallenMeshes::room(figure, kRules);
}

void RtcwFallen::add(int32_t row, std::string_view name, const gc::RtcwFigure& figure,
                     const gc::RtcwArmour* armour) {
  if (looks_.empty()) looks_.emplace_back();
  if (names_.size() <= size_t(row)) names_.resize(size_t(row) + 1);
  names_[size_t(row)] = name;
  look_rows_[{row, 0}] = uint32_t(looks_.size());
  looks_.push_back({.row = row, .figure = &figure, .armour = armour});
  look_of(row, 0);
}

// The look of a figure with its plates so damaged, its bones asked for when it is new.
uint32_t RtcwFallen::look_of(int32_t row, int32_t damage) {
  const auto plain = look_rows_.find({row, 0});
  if (plain == look_rows_.end()) return 0;
  if (looks_[plain->second].armour == nullptr) damage = 0;
  const auto [at, fresh] = look_rows_.try_emplace({row, damage}, uint32_t(looks_.size()));
  if (fresh) {
    Look other{.row = row, .damage = damage};
    other.figure = looks_[plain->second].figure, other.armour = looks_[plain->second].armour;
    looks_.push_back(std::move(other));
  }
  const uint32_t number = at->second;
  Look& look = looks_[number];
  if (!look.parts.empty()) return number;

  // The meshes there with the hat on and not without it are the hat's.
  gc::RtcwFigurePose rest;
  rest.armour = look.armour, rest.damage = damage;
  rest.bare = true;
  gc::pose_rtcw_figure(*look.figure, rest, &posed_);
  const size_t bare = posed_.meshes.size();
  rest.bare = false;
  gc::pose_rtcw_figure(*look.figure, rest, &posed_);
  const size_t hats = posed_.meshes.size() - bare;
  size_t hat = 0;
  for (const gc::RtcwMesh& m : posed_.meshes) {
    const bool his = m.part == "tag_mouth" && hat < hats;
    hat += his ? 1 : 0;
    const auto vertices = uint32_t(m.positions.size() / 3), indices = uint32_t(m.indices.size());
    look.parts.push_back({his, vertices});
    const auto material = materials_->find(m.material);
    const bool shown =
        indices > 0 && material != materials_->end() && material->second != ge::gen3::kNoMaterial;
    FallenLookMeshes& mesh = look.mesh;
    const auto first_vertex = uint32_t(mesh.st.size() / 2);
    const auto first_index = uint32_t(mesh.surface_of.size() * 3);
    mesh.surface_of.insert(mesh.surface_of.end(), indices / 3,
                           shown ? int32_t(mesh.surfaces.size()) : -1);
    mesh.st.insert(mesh.st.end(), m.st.begin(), m.st.end());
    if (!shown) continue;
    mesh.surfaces.push_back({material->second, first_vertex, vertices, first_index, indices});
    look.hatless.push_back(his ? 1 : 0);
  }

  const std::string name = names_[size_t(row)] + " " + std::to_string(damage);
  Bones& all = bones();
  const std::scoped_lock hold(all.lock);
  const auto [kept, unknown] = all.by_name.try_emplace(name);
  if (unknown) {
    MakeupFrames m;
    const std::vector<gc::RtcwFigurePose> poses = rtcw_bending_poses(*look.figure);
    if (poses.empty()) return number;
    for (const gc::RtcwFigurePose& p : poses) {
      if (!points(look, {.pose = p}, now_)) return number;
      m.verts = uint32_t(now_.size());
      for (const Vec3& v : now_) m.at.push_back(mirrored(v));
      ++m.frames;
    }
    uint32_t first = 0;
    for (const gc::RtcwMesh& mesh : posed_.meshes) {
      for (const uint32_t v : mesh.indices) m.tris.push_back(first + v);
      first += uint32_t(mesh.positions.size() / 3);
    }
    constexpr std::array<std::string_view, 2> kJoints{"tag_torso", "tag_head"};
    const auto joints = gc::rtcw_figure_joints(*look.figure, poses[0], kJoints);
    const JointsKnown known{.waist = mirrored(world_of(joints[0].at)),
                            .nape = mirrored(world_of(joints[1].at))};
    const std::string_view model = std::string_view(name).substr(0, name.find('/'));
    kept->second = makeup_later(std::move(m), rtcw_corpse_marks(model), known, name);
  }
  look.makeup = kept->second;
  return number;
}

// The skin of `look` as it stood, world m; `posed_` holds its meshes then.
bool RtcwFallen::points(const Look& look, const Stand& stand, std::vector<Vec3>& out) {
  out.clear();
  gc::RtcwFigurePose pose = stand.pose;
  pose.blink = pose.flash = pose.bare = false;
  pose.weapon = nullptr;
  pose.armour = look.armour, pose.damage = look.damage;
  gc::pose_rtcw_figure(*look.figure, pose, &posed_);
  for (const gc::RtcwMesh& m : posed_.meshes) {
    if (rtcw_part_held(m.part)) return false;
    for (size_t v = 0; v + 2 < m.positions.size(); v += 3) {
      float at[3];
      for (size_t i = 0; i < 3; ++i) at[i] = m.positions[v + i] + stand.at[i];
      out.push_back(world_of(at));
    }
  }
  return !out.empty() && out.size() * 2 == look.mesh.st.size();
}

// What struck something on this frame, as blows; and who is blown apart.
void RtcwFallen::take_blows(const RtcwScene& scene) {
  using Kind = RtcwHitKind;
  std::erase_if(blows_, [&](const BodyBlow& b) { return b.t > t_ || t_ - b.t > kBlowKeepS; });
  std::unordered_map<int32_t, int32_t> heard;
  for (const RtcwSceneHit& hit : scene.hits) {
    heard[hit.entity] = hit.turn;
    if (const auto was = heard_.find(hit.entity); was != heard_.end() && was->second == hit.turn)
      continue;
    const Vec3 at = world_of(hit.at);
    double p[3];
    put(at, p);
    if (hit.kind <= Kind::kSmall) {
      blows_.push_back(blast_blow(p, t_));
    } else if (hit.kind == Kind::kInBody || (hit.kind == Kind::kBlade && hit.body >= 0)) {
      Vec3 way = ge::detail::mul(world_of(hit.way), -1);
      if (const auto from = living_.find(hit.shooter); from != living_.end()) {
        std::array<float, 3> gun = from->second.stood[0].at;
        gun[2] += kShoulder;
        way = sub(at, world_of(gun.data()));
      }
      const double far = length(way);
      if (far < 1e-6) continue;
      double d[3];
      put(ge::detail::mul(way, 1 / far), d);
      // A rifle's round is worth a few pellets.
      constexpr int kPellets = 3;
      const bool blade = hit.kind == Kind::kBlade;
      blows_.push_back(round_blow(blade ? effects::BloodBy::blade : effects::BloodBy::pellet,
                                  kPellets, p, d, t_));
    } else if (hit.kind == Kind::kInPieces) {
      burst_.insert(hit.body);
    }
  }
  heard_ = std::move(heard);
}

void RtcwFallen::forget() {
  clear_fallen(bodies_);
  living_.clear();
  rising_.clear();
  blows_.clear();
}

void RtcwFallen::begin(const ThingsFrame& f, const RtcwScene& scene, ge::bsp::BrushTracer& tracer) {
  burst_.clear();
  meshes_.clear();
  told_ = f.fx != nullptr && f.fx->told_deaths;
  on_ = f.picture != nullptr && f.map != nullptr &&
        (told_ || (f.picture->ce.ragdolls && !f.classic &&
                   gc::look::look_of(*f.picture) == gc::look::Look::modern));
  if (!on_) {
    if (!bodies_.bodies.empty()) clear_fallen(bodies_);
    living_.clear();
    rising_.clear();
    blows_.clear();
    return;
  }
  GE_ZONE("world.fallen");
  t_ = double(scene.time_ms) / 1000;
  if (map_ != f.map) clear_fallen(bodies_), living_.clear(), rising_.clear();
  if (t_ < bodies_.t - 1e-3) living_.clear();  // a recording wound back
  std::erase_if(rising_, [&](const auto& r) {
    return t_ < r.second.from_s || t_ >= r.second.from_s + kRtcwRiseS;
  });
  map_ = f.map;
  if (told_) {
    living_.clear(), rising_.clear(), blows_.clear();
    begin_told(bodies_, t_);
    world_ = {};
    world_.brushes = &tracer;
    world_.brush_mask = uint32_t(gc::kRtcwSolid);
    world_.gravity_m = kGravityUnits * kUnitM;  // a film's jumps fall by it too
    world_.movers = f.movers;
    return;
  }
  begin_fallen(bodies_, t_);
  std::erase_if(living_, [&](const auto& l) { return t_ - l.second.stood[0].t > kAliveS; });
  if (f.eye != nullptr) put(world_of(f.eye->eye), eye_);
  take_blows(scene);
  world_ = {};
  world_.brushes = &tracer;
  world_.brush_mask = uint32_t(gc::kRtcwSolid);
  world_.blows = blows_;
  world_.gravity_m = kGravityUnits * kUnitM * kFallenGravity;
  world_.movers = f.movers;
  const std::vector<int32_t> torn(burst_.begin(), burst_.end());
  for (const int32_t entity : torn) burst(entity);
  step_fallen(bodies_, world_, eye_, t_);
}

// The body of `entity` comes apart; one that was still on its feet falls first. Without bones the
// game's own pieces fly.
void RtcwFallen::burst(int32_t entity) {
  int32_t place = fallen_of(bodies_, entity + 1);
  if (place < 0) {
    const auto stood = living_.find(entity);
    if (stood != living_.end()) place = lay(entity, stood->second);
  }
  if (place < 0) {
    burst_.erase(entity);
    return;
  }
  living_.erase(entity);
  burst_fallen(bodies_, world_, place, t_);
}

int32_t RtcwFallen::lay(int32_t entity, const Living& living) {
  const Look& look = looks_[living.look];
  const Stand& last = living.stood[0];
  Born born;
  born.makeup = makeup_now(look.makeup);
  if (born.makeup == nullptr || !points(look, last, now_)) return -1;
  born.figure = {.entity = entity + 1, .kin = &kKin, .dead = true};
  put(world_of(last.at.data()), born.figure.at);
  born.look = living.look * 2 + (living.bare ? 1 : 0);
  born.verts = now_;
  for (size_t n = 1; n < living.stood.size() && born.dt == 0; ++n) {
    const Stand& was = living.stood[n];
    if (was.t < 0 || last.t - was.t < kLeastS || !points(look, was, before_)) continue;
    born.before = before_;
    born.dt = last.t - was.t;
  }
  born.velocity = way_of(bodies_, entity + 1);
  return lay_down(bodies_, world_, born, eye_, t_);
}

// `entity` is alive again where its body `b` lies: the skin as it lies now is kept to come out of.
// One torn is left out, as its limbs are not where a whole one's could come from.
void RtcwFallen::get_up(int32_t entity, const Fallen& b) {
  const Look& look = looks_[b.look / 2];
  FallenShape shape;
  cut_fallen(b, shape);
  if (shape.torn() || look.parts.empty()) return;
  carry_fallen(b, shape, pose_);
  RtcwRise rise{.from_s = t_};
  size_t next = 0;
  for (const Look::Part& of : look.parts) {
    RtcwLayPart& part = rise.lay.emplace_back(RtcwLayPart{.hat = of.hat});
    if (next + of.vertices > pose_.at.size()) return;
    for (uint32_t v = 0; v < of.vertices; ++v) {
      const Vec3 at = out_of_body(b, pose_.at[next++]);
      for (const double x : {at.x, at.z, at.y}) part.positions.push_back(float(x / kUnitM));
    }
  }
  rising_[entity] = std::move(rise);
}

void RtcwFallen::ease_up(const RtcwSceneFigure& told, bool bare, gc::RtcwPosedFigure& posed) {
  const auto rise = rising_.find(told.entity);
  if (rise == rising_.end()) return;
  if (told.dead ||
      !ease_rise(rise->second, told.origin, bare, rtcw_rise_left(rise->second, t_), posed))
    rising_.erase(rise);
}

bool RtcwFallen::meet(const RtcwSceneFigure& told, const gc::RtcwFigurePose& pose) {
  if (!on_ || told_) return false;
  const int32_t who = told.entity + 1;
  double at[3];
  put(world_of(told.origin), at);
  if (!told.dead) {
    const int32_t lay_at = fallen_of(bodies_, who);
    if (lay_at >= 0) {
      Fallen& b = bodies_.bodies[size_t(lay_at)];
      if (length(sub({b.entity_at[0], b.entity_at[1], b.entity_at[2]}, {at[0], at[1], at[2]})) <
          kRisenM)
        get_up(told.entity, b), b = Fallen{};
    }
    track_way(bodies_, who, at, t_);
  }
  FallenFigure figure{.entity = who, .kin = &kKin, .dead = told.dead};
  std::copy_n(at, 3, figure.at);
  if (meet_figure(bodies_, figure, t_) >= 0) return true;

  const uint32_t look = look_of(told.look, told.damage);
  const auto known = living_.find(told.entity);
  if (told.dead) {
    if (known == living_.end()) return false;
    Living last = known->second;
    living_.erase(known);
    last.bare = pose.bare;
    // As it stood when last alive, moved to where it is now.
    std::copy_n(told.origin, 3, last.stood[0].at.begin());
    return lay(told.entity, last) >= 0;
  }
  if (look == 0) return false;
  Living& l = living_[told.entity];
  // Plates broken only now have no bones yet: it falls with those it had till they are found.
  if (l.look == 0 || looks_[l.look].row != told.look)
    l = {.look = look};
  else if (makeup_now(looks_[look].makeup) != nullptr)
    l.look = look;
  if (l.stood[0].t >= 0 && l.stood[0].t - l.stood[1].t >= kApartS) {
    l.stood[2] = l.stood[1];
    l.stood[1] = l.stood[0];
  }
  l.bare = pose.bare;
  l.stood[0] = {.pose = pose, .t = t_};
  std::copy_n(told.origin, 3, l.stood[0].at.begin());
  return false;
}

std::shared_ptr<const Makeup> RtcwFallen::bones_of(int32_t row, int32_t damage) {
  const MakeupLater& made = looks_[look_of(row, damage)].makeup;
  if (!made.valid()) return nullptr;
  made.wait();
  return makeup_now(made);
}

bool RtcwFallen::meet_told(const RtcwSceneFigure& told, const gc::RtcwFigurePose& pose) {
  if (!on_ || !told_ || !told.death.body) return false;
  int32_t place = told_body(bodies_, told.entity + 1, told.death, t_);
  if (place < 0) {
    const uint32_t row = look_of(told.look, told.damage);
    if (row == 0 || !looks_[row].makeup.valid()) return false;
    const Look& look = looks_[row];
    look.makeup.wait();  // so that the picture is the same at every showing
    Stand stand{.pose = pose, .t = t_};
    std::copy_n(told.origin, 3, stand.at.begin());
    Born born;
    born.makeup = makeup_now(look.makeup);
    if (born.makeup == nullptr || !points(look, stand, now_)) return false;
    born.figure = {.entity = told.entity + 1, .kin = &kKin, .dead = true};
    put(world_of(told.origin), born.figure.at);
    born.look = row * 2 + (pose.bare ? 1 : 0);
    born.verts = now_;
    place = lay_told(bodies_, world_, born, told.death, t_);
    if (place < 0) return false;
  }
  if (told.death.gibbed && told.death.since_s < kTornNewS) burst_.insert(told.entity);
  step_told(bodies_, world_, place, t_);
  return true;
}

void RtcwFallen::draw(const Frame& at, const RtcwOvers& overs) {
  if (!on_) return;
  if (told_) end_told(bodies_);
  // The bodies' own room, after what the list holds already.
  ge::bsp::app::MeshRoom most = room(at.figure);
  const ge::bsp::app::MeshRoom had = at.list.room();
  most.meshes += had.meshes, most.vertices += had.vertices, most.indices += had.indices;
  meshes_.draw({.f = at.f,
                .bodies = bodies_,
                .list = at.list,
                .most = most,
                .eyes = at.eyes,
                .own = at.own,
                .ambient = at.night ? kRtcwNightLight : -1.0f},
               [&](const Fallen& b) {
                 const Look& look = looks_[b.look / 2];
                 FallenDress dress{.look = &look.mesh};
                 if ((b.look & 1) != 0) dress.left_out = look.hatless;
                 if (const auto over = overs.find(b.entity - 1); over != overs.end())
                   dress.over = over->second;
                 return dress;
               });
}

bool RtcwFallen::middle(int32_t entity, float (*at)[3]) const {
  const int32_t place = on_ ? fallen_of(bodies_, entity + 1) : -1;
  if (place < 0) return false;
  const Vec3 m = fallen_middle(bodies_.bodies[size_t(place)]);
  (*at)[0] = float(m.x / kUnitM), (*at)[1] = float(m.z / kUnitM), (*at)[2] = float(m.y / kUnitM);
  return true;
}

}  // namespace shooters_edge::client
