// The characters, items and furniture of a level's scene as meshes (gpu_rtcw_things.hpp).
//
// ge:summary Figures read, posed, lit and placed; models by number; the room they take at most
// ge:keywords rtcw return-to-castle-wolfenstein things figures posed lit models room
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#include "shooters_edge/rtcw/client/gpu_rtcw_things.hpp"

#include <algorithm>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "brush/app/grid_light.hpp"
#include "brush/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/prng.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/rtcw/client/gpu_rtcw_hits.hpp"
#include "shooters_edge/rtcw/client/rtcw_figure_motion.hpp"
#include "shooters_edge/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/rtcw/client/rtcw_puff.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_armour.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::brush::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

// What a frame has room for: as many as a level's busiest view holds, and no more.
constexpr uint32_t kFigures = 32, kModels = 192;
// The most glows a frame weighs: the first told of those the eye looks towards, seen or not.
// Past it none is drawn, so a hall of lamps shows the lights its maker saw.
static constexpr uint32_t kGlows = 32, kFinds = 8;  // and the most treasures that glow
constexpr uint32_t kPuffs = kRtcwMostPuffs;
constexpr float kLitOver = 31;            // a figure's light is read this far over its origin
constexpr float kFigureBall = 48;         // the ball a figure's fog is picked by
constexpr uint32_t kRibbonPieces = 2048;  // lengths of grenades', chips' and sparks' ribbons
constexpr int32_t kFlashMs = 30;          // a shot's flame and light stay this long
// The flags of one with a glass to the eyes, a cigarette in hand and breath to be seen.
constexpr int32_t kLooking = 0x400000, kSmoking = 0x4000000, kBreathes = 0x400;
constexpr int32_t kHatOff = 0x8000;
constexpr int32_t kFiring = 0x100;  // the flag of one whose trigger is held
constexpr float kLeastLight = 32;   // the light the kit adds to everything, of 255

struct Size {
  uint32_t meshes = 0, vertices = 0, indices = 0;
  void take(const Size& o) {
    meshes = std::max(meshes, o.meshes);
    vertices = std::max(vertices, o.vertices);
    indices = std::max(indices, o.indices);
  }
};

struct Model {
  g3::LodModel lod;
  g3::ModelLook look;
};

struct Figure {
  gc::RtcwFigure figure;
  gc::RtcwArmour armour;
  bool read = false;
  std::vector<int32_t> pieces;  // rows of `piece_models_`: what it comes apart into
  std::optional<Model> hat;
};

// A character as it was last posed, for what is made of it later.
struct Stood {
  RtcwSceneFigure told;
  gc::RtcwFigurePose pose;
  int32_t at_ms = 0;
};

gc::RtcwArmourSet armour_of(std::string_view model) {
  if (model == "protosoldier") return gc::RtcwArmourSet::kProto;
  if (model == "supersoldier") return gc::RtcwArmourSet::kSuper;
  if (model == "heinrich") return gc::RtcwArmourSet::kHeinrich;
  return gc::RtcwArmourSet::kNone;
}

class RtcwThings final : public WorldThings {
 public:
  void read(const ThingsRead& r);
  ba::MeshRoom room() const override {
    const ba::MeshRoom hits = RtcwHitsDrawn::room();
    return {kFigures * figure_.meshes + kModels * model_.meshes + kGlows + kFinds +
                static_cast<uint32_t>(puff_materials_.size() + ribbon_materials_.size()) +
                hits.meshes,
            kFigures * figure_.vertices + kModels * model_.vertices +
                (kGlows + kFinds + kPuffs + kRibbonPieces) * 4 + hits.vertices,
            kFigures * figure_.indices + kModels * model_.indices +
                (kGlows + kFinds + kPuffs + kRibbonPieces) * 6 + hits.indices,
            ba::kMostMovingLights};
  }
  ThingsDrawn frame(const ThingsFrame& f) override;
  bool stood_in() const override { return stood_in_; }
  void list_models(std::vector<ThingRow>& out) const override {
    for (const auto& [n, model] : models_)
      out.push_back({names_[static_cast<size_t>(n)], 0, "model"});
  }
  void list_skins(std::vector<ThingRow>& out) const override {
    for (size_t i = 1; i < figures_.size(); ++i)
      out.push_back({looks_[i], 0, figures_[i].read ? "figure" : "not read"});
  }

 private:
  void read_figure(const ThingsRead& r, const g3::LodFind& find, std::string_view line,
                   Figure& out);
  void learn(const ThingsRead& r, const gc::RtcwPosedFigure& posed);
  bool fits(const Size& more) const;
  void pose_figure(const RtcwSceneFigure& told, int32_t now);
  void add_figure(const ThingsFrame& f, const RtcwSceneFigure& told,
                  const gc::RtcwPosedFigure& posed);
  void add_light(const float (&at)[3], const float (&colour)[3], float reach);
  void add_model(const ThingsFrame& f, const RtcwSceneModel& told);
  void place_model(const ThingsFrame& f, const Model& model, const RtcwSceneModel& told);
  void read_pieces(const ThingsRead& r, const g3::LodFind& find, Figure& out);
  bool body_of(int32_t entity, RtcwHitBody* out) const;
  void add_pieces(const ThingsFrame& f);
  void hold(const RtcwSceneFigure& told, const RtcwFigureMotion& motion, const Figure& fig,
            const gc::RtcwFigurePose& pose, RtcwWispBody& body);
  bool in_sight(const RtcwScene& scene, const float (&eye)[3], const float (&at)[3]) const;
  void trace_on(const ge::brush::Map& map);
  void add_glow(const RtcwSceneGlow& glow, bool seen, const RtcwGlowEye& eye, int32_t now);
  void find_glow(const Model& model, const RtcwSceneModel& told);
  void step_models(const RtcwScene& scene);
  void add_glows(const RtcwGlowEye& eye, const RtcwScene& scene);
  void step_trails(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye);
  void add_puffs(const RtcwGlowEye& eye, int32_t now);
  void add_ribbons(const RtcwGlowEye& eye, int32_t now);

  gc::RtcwRelease release_ = gc::RtcwRelease::kSingle;
  std::vector<std::string> looks_, names_;
  std::vector<Figure> figures_;                             // by the book's row
  std::vector<gc::RtcwHeldWeapon> held_, skeletal_;         // by weapon
  std::unordered_map<int32_t, Model> models_;               // by the book's number
  std::map<std::string, uint32_t, std::less<>> materials_;  // a posed part's material's row
  std::vector<std::pair<std::string, Model>> piece_models_;
  std::unordered_map<int32_t, RtcwFigureMotion> motions_;  // by entity
  std::unordered_map<int32_t, Stood> stood_;               // by entity
  std::unordered_map<int32_t, RtcwGlowFade> glow_fades_;   // by entity
  std::unique_ptr<ge::brush::BrushTracer> tracer_;         // what stands before a glow
  const ge::brush::Map* traced_ = nullptr;                 // the map it traces
  uint32_t glow_material_ = g3::kNoMaterial;
  std::array<uint32_t, kRtcwRibbonLooks> ribbon_materials_{};  // by RtcwRibbonLook
  RtcwTrails trails_;
  RtcwHitsDrawn hits_;
  std::vector<RtcwMuzzle> muzzles_;
  Model glass_, cigarette_, propeller_, gun_flame_;
  std::vector<std::pair<const Model*, RtcwSceneModel>> in_hand_;  // the frame's
  std::vector<RtcwWispBody> wisp_bodies_;
  struct Find {
    RtcwSceneGlow glow;
    float at[3] = {};
  };
  std::vector<Find> finds_;  // the frame's treasures, and where each lies
  RtcwWisps wisps_;
  std::vector<uint32_t> puff_materials_;  // by `rtcw_puff_pictures`
  std::vector<RtcwPuffLook> puffs_;       // the frame's, by picture
  std::vector<RtcwRibbonPiece> pieces_;
  Size figure_, model_, used_;  // the largest, and this frame's
  gc::RtcwPosedFigure posed_;
  g3::MeshList list_;
  std::vector<ThingsCaster> casters_;
  g3::FrameEyes eyes_;
  ge::core::Rng dice_ = ge::core::make_rng(1);
  std::vector<RtcwSceneHeld> weapons_;  // by weapon: what shows as it fires
  std::vector<ba::MovingLight> lights_;
  // The frame's figures as posed, `standing_` of them: every light is known before one is lit.
  std::vector<std::pair<const RtcwSceneFigure*, gc::RtcwPosedFigure>> posed_figures_;
  size_t standing_ = 0;
  bool stood_in_ = false;
};

Size size_of(const g3::LodModel& lod) {
  Size s;
  for (const ge::morph::Model& m : lod.levels)
    s.take({static_cast<uint32_t>(m.surfaces.size()), m.vertex_count(),
            static_cast<uint32_t>(m.indices.size())});
  return s;
}

Size size_of(const gc::RtcwPosedFigure& posed) {
  Size s;
  for (const gc::RtcwMesh& m : posed.meshes) {
    ++s.meshes;
    s.vertices += static_cast<uint32_t>(m.positions.size() / 3);
    s.indices += static_cast<uint32_t>(m.indices.size());
  }
  return s;
}

// The materials of a posed figure's parts join the scene, and its size the largest.
void RtcwThings::learn(const ThingsRead& r, const gc::RtcwPosedFigure& posed) {
  for (const gc::RtcwMesh& m : posed.meshes)
    if (!materials_.contains(m.material))
      materials_.emplace(m.material,
                         ba::add_entity_material(*r.scene, *r.book, *r.pictures, m.material));
  figure_.take(size_of(posed));
}

void RtcwThings::read_figure(const ThingsRead& r, const g3::LodFind& find, std::string_view line,
                             Figure& out) {
  const size_t one = line.find('/'), two = line.rfind('/');
  if (one == std::string_view::npos || two == one) return;
  const std::string_view model = line.substr(0, one);
  std::string why;
  out.read = gc::load_rtcw_figure(
      find, model, line.substr(one + 1, two - one - 1), line.substr(two + 1),
      release_ == gc::RtcwRelease::kSingle ? gc::RtcwFigureFallback::kSinglePlayer
                                           : gc::RtcwFigureFallback::kTeam,
      release_, &out.figure, &why);
  if (!out.read) return;
  const gc::RtcwHung& hat = out.figure.acc[static_cast<size_t>(gc::RtcwAcc::kHat)];
  if (!hat.model.levels.empty()) {
    Model& m = out.hat.emplace();
    m.lod = hat.model;
    m.look =
        g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, hat.has_skin ? &hat.skin : nullptr);
    model_.take(size_of(m.lod));
  }
  gc::RtcwFigurePose pose;
  pose.timed = pose.blink = pose.flash = true;
  if (const gc::RtcwArmourSet set = armour_of(model); set != gc::RtcwArmourSet::kNone) {
    gc::load_rtcw_armour(find, set, model, &out.armour);
    pose.armour = &out.armour;
    // Every plate cracked, then every plate broken: with the whole ones below, all it can wear.
    for (const int32_t damage : {-1, 0xffff}) {
      pose.damage = damage;
      gc::pose_rtcw_figure(out.figure, pose, &posed_);
      learn(r, posed_);
    }
    pose.damage = 0;
  }
  // With each weapon it may hold: their materials, and the largest it comes to.
  const std::vector<gc::RtcwHeldWeapon>& guns = out.figure.files.skeletal ? skeletal_ : held_;
  for (const gc::RtcwHeldWeapon& gun : guns) {
    pose.weapon = gun.gun.levels.empty() ? nullptr : &gun;
    if (pose.weapon == nullptr && &gun != guns.data()) continue;
    gc::pose_rtcw_figure(out.figure, pose, &posed_);
    learn(r, posed_);
  }
}

// The models a figure comes apart into, up to the first that does not read.
void RtcwThings::read_pieces(const ThingsRead& r, const g3::LodFind& find, Figure& out) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> list = find(out.figure.files.gibs, store);
  if (list.empty()) return;
  const std::string_view text(reinterpret_cast<const char*>(list.data()), list.size());
  for (const std::string& name : gc::rtcw_gib_models(text)) {
    auto at = std::ranges::find_if(piece_models_, [&](const auto& m) { return m.first == name; });
    if (at == piece_models_.end()) {
      Model m;
      std::string why;
      if (!g3::open_lod_model(find, name, m.lod, why, {.compressed_first = true})) return;
      m.look = g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, nullptr);
      model_.take(size_of(m.lod));
      piece_models_.emplace_back(name, std::move(m));
      at = piece_models_.end() - 1;
    }
    out.pieces.push_back(static_cast<int32_t>(at - piece_models_.begin()));
  }
}

void RtcwThings::read(const ThingsRead& r) {
  const g3::LodFind find = [&r](const std::string& name, std::vector<uint8_t>& store) {
    return ge::classic::content::find_file(*r.files, name, store);
  };
  looks_.assign(r.figures.begin(), r.figures.end());
  names_.assign(r.models.begin(), r.models.end());
  if (!looks_.empty() && looks_[0] == "multi") release_ = gc::RtcwRelease::kMulti;
  std::string why;
  weapons_ = rtcw_scene_held(release_);
  for (const RtcwSceneHeld& h : weapons_) {
    const gc::RtcwWeaponNames names{
        .third_person = h.gun, .skeletal = h.skeletal, .spun_barrel = h.spun_barrel};
    gc::RtcwHeldWeapon plain, skeletal;
    if (!h.gun.empty()) {
      gc::load_rtcw_weapon(find, names, false, &plain, &why);
      gc::load_rtcw_weapon(find, names, true, &skeletal, &why);
    }
    held_.push_back(std::move(plain));
    skeletal_.push_back(std::move(skeletal));
  }
  glow_material_ = ba::add_entity_material(*r.scene, *r.book, *r.pictures, "flareShader");
  ribbon_materials_ = {ba::add_entity_material(*r.scene, *r.book, *r.pictures, "smokeTrail"),
                       ba::add_entity_material(*r.scene, *r.book, *r.pictures, "sparkParticle"),
                       ba::add_entity_material(*r.scene, *r.book, *r.pictures, "bloodTrail")};
  hits_.read(r);
  figures_.resize(looks_.size());
  for (size_t i = 1; i < looks_.size(); ++i) {
    read_figure(r, find, looks_[i], figures_[i]);
    if (figures_[i].read) read_pieces(r, find, figures_[i]);
  }
  for (size_t i = 1; i < names_.size(); ++i) {
    if (names_[i].empty()) continue;
    Model m;
    if (!g3::open_lod_model(find, names_[i], m.lod, why, {.compressed_first = true})) continue;
    m.look = g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, nullptr);
    model_.take(size_of(m.lod));
    models_.emplace(static_cast<int32_t>(i), std::move(m));
  }
  const bool single = release_ == gc::RtcwRelease::kSingle;
  const auto in_hand = [&](const char* name, Model& m) {
    if (!g3::open_lod_model(find, name, m.lod, why, {.compressed_first = true})) return;
    m.look = g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, nullptr);
    model_.take(size_of(m.lod));
  };
  in_hand(single ? "models/powerups/holdable/binocs_thirdperson.md3"
                 : "models/multiplayer/binocs/binocs.md3",
          glass_);
  if (single) in_hand("models/players/infantryss/acc/cig.md3", cigarette_);
  in_hand("models/mapobjects/vehicles/m109_prop.md3", propeller_);
  in_hand("models/mapobjects/vehicles/gunflare.md3", gun_flame_);
  // Last, so that smoke hides the flame at a rocket's tail.
  for (const std::string& name : rtcw_puff_pictures())
    puff_materials_.push_back(ba::add_entity_material(*r.scene, *r.book, *r.pictures, name));
}

bool RtcwThings::fits(const Size& more) const {
  const ba::MeshRoom most = room();
  return used_.meshes + more.meshes <= most.meshes &&
         used_.vertices + more.vertices <= most.vertices &&
         used_.indices + more.indices <= most.indices;
}

void RtcwThings::add_light(const float (&at)[3], const float (&colour)[3], float reach) {
  if (lights_.size() >= ba::kMostMovingLights || colour[0] + colour[1] + colour[2] <= 0) return;
  ba::MovingLight& light = lights_.emplace_back();
  std::copy_n(at, 3, light.origin);
  std::copy_n(colour, 3, light.colour);
  light.radius = reach;
}

void RtcwThings::pose_figure(const RtcwSceneFigure& told, int32_t now) {
  if (told.look <= 0 || static_cast<size_t>(told.look) >= figures_.size() ||
      !figures_[static_cast<size_t>(told.look)].read) {
    stood_in_ = true;
    return;
  }
  const Figure& fig = figures_[static_cast<size_t>(told.look)];
  gc::RtcwFigurePose pose;
  RtcwFigureMotion& motion = motions_[told.entity];
  step_rtcw_motion(
      motion, told, fig.figure, now, [this] { return ge::core::int_in(dice_, 0, 32767); }, &pose);
  const std::vector<gc::RtcwHeldWeapon>& guns = fig.figure.files.skeletal ? skeletal_ : held_;
  // A gunner at a mounted gun has both hands on it.
  if (told.weapon > 0 && static_cast<size_t>(told.weapon) < guns.size() &&
      (told.flags & (0x40 | kLooking)) == 0 &&
      !guns[static_cast<size_t>(told.weapon)].gun.levels.empty())
    pose.weapon = &guns[static_cast<size_t>(told.weapon)];
  pose.bare = (told.flags & kHatOff) != 0;
  if (fig.armour.set != gc::RtcwArmourSet::kNone) {
    pose.armour = &fig.armour;
    pose.damage = told.damage;
  }
  const bool shot = motion.shot_ms >= 0 && now - motion.shot_ms < kFlashMs;
  const RtcwSceneHeld* fire =
      pose.weapon != nullptr ? &weapons_[static_cast<size_t>(told.weapon)] : nullptr;
  if (fire != nullptr && fire->flashes && shot) {
    pose.flash = true;
    pose.flash_roll = static_cast<float>(ge::core::range(dice_, -10, 10));
  }
  if (standing_ == posed_figures_.size()) posed_figures_.emplace_back();
  auto& [who, posed] = posed_figures_[standing_++];
  who = &told;
  gc::pose_rtcw_figure(fig.figure, pose, &posed);
  stood_[told.entity] = {told, pose, now};
  if (pose.weapon != nullptr) {
    RtcwMuzzle& m = muzzles_.emplace_back(RtcwMuzzle{.entity = told.entity});
    for (size_t i = 0; i < 3; ++i) m.at[i] = told.origin[i] + posed.muzzle[i];
  }
  if (!told.own) {
    RtcwWispBody& body = wisp_bodies_.emplace_back(RtcwWispBody{.entity = told.entity});
    if (fire != nullptr) {
      body.barrel = fire->barrel;
      std::ranges::copy(muzzles_.back().at, body.muzzle.begin());
    }
    hold(told, motion, fig, pose, body);
  }
  if (fire != nullptr && !told.own && (shot || fire->steady) && (told.flags & kFiring) != 0) {
    float at[3];
    for (size_t i = 0; i < 3; ++i) at[i] = told.origin[i] + posed.muzzle[i];
    add_light(at, fire->light, static_cast<float>(200 + ge::core::int_in(dice_, 0, 31)));
  }
}

// What a body has in its hands besides its weapon, and what rises from it.
void RtcwThings::hold(const RtcwSceneFigure& told, const RtcwFigureMotion& motion,
                      const Figure& fig, const gc::RtcwFigurePose& pose, RtcwWispBody& body) {
  const bool smokes = release_ == gc::RtcwRelease::kSingle && (told.flags & kSmoking) != 0;
  const bool looks = (told.flags & kLooking) != 0;
  const bool breathes = (told.flags & kBreathes) != 0 && !told.dead;
  body.shot_ms = motion.shot_ms, body.hot_ms = motion.hot_ms;
  if (!smokes && !looks && !breathes) return;
  static constexpr std::array<std::string_view, 3> kJoints{"tag_weapon", "tag_weapon2",
                                                           "tag_mouth"};
  const auto joints = gc::rtcw_figure_joints(fig.figure, pose, kJoints);
  const auto place = [&told](const gc::RtcwJointAt& joint) {
    std::array<float, 3> at{};
    for (size_t i = 0; i < 3; ++i) at[i] = told.origin[i] + joint.at[i];
    return at;
  };
  const auto put = [&](const gc::RtcwJointAt& joint, const Model& model) {
    if (!joint.has || model.lod.levels.empty()) return;
    auto& [what, where] = in_hand_.emplace_back(&model, RtcwSceneModel{});
    std::ranges::copy(place(joint), std::begin(where.origin));
    where.axes = joint.axes;
  };
  if (looks) put(joints[0], glass_);
  if (smokes) {
    put(joints[1], cigarette_);
    if (joints[1].has) body.cigarette = place(joints[1]);
  }
  if (breathes && joints[2].has) {
    const gc::RtcwJointAt& lips = joints[2];
    constexpr float kOut = 4, kUp = 8, kAhead = 5;
    body.mouth = place(lips);
    for (size_t i = 0; i < 3; ++i) {
      (*body.mouth)[i] += kOut * lips.axes[0][i];
      body.breath[i] = kUp * lips.axes[2][i] + kAhead * lips.axes[0][i];
    }
  }
}

void RtcwThings::add_figure(const ThingsFrame& f, const RtcwSceneFigure& told,
                            const gc::RtcwPosedFigure& posed) {
  const Size size = size_of(posed);
  if (!fits(size)) return;

  const float lit[3] = {told.origin[0], told.origin[1], told.origin[2] + kLitOver};
  constexpr float kMapAxes[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  ba::EntityLight light = ba::entity_light(f.map->light_grid, *f.look, lit, kMapAxes, list_.lights);
  // Only items keep the light the kit adds all round.
  for (size_t i = 0; i < 3; ++i) {
    light.ambient[i] = std::max(0.0f, light.ambient[i] - f.look->light_scale * kLeastLight);
    light.ambient_bytes[i] = static_cast<uint8_t>(light.ambient[i]);
  }
  const auto first = static_cast<uint32_t>(list_.size());
  for (const gc::RtcwMesh& m : posed.meshes) {
    const auto row = materials_.find(m.material);
    if (row == materials_.end() || row->second == g3::kNoMaterial || m.indices.empty()) continue;
    ba::PlacedMesh mesh;
    mesh.material = row->second;
    std::copy_n(told.origin, 3, mesh.place.origin);
    mesh.shown = told.own ? uint8_t{2} : uint8_t{0};
    if (!list_.fogs.empty()) mesh.fog = ba::fog_around(list_.fogs, lit, kFigureBall);
    const size_t count = m.positions.size() / 3;
    const g3::MeshList::Open open =
        list_.add(mesh, static_cast<uint32_t>(count), static_cast<uint32_t>(m.indices.size()));
    for (size_t v = 0; v < count; ++v) {
      ba::SceneVertex& to = open.vertices[v];
      to = {};
      std::copy_n(&m.positions[3 * v], 3, to.pos);
      std::copy_n(&m.normals[3 * v], 3, to.nrm);
      std::copy_n(&m.st[2 * v], 2, to.st);
      ba::lit_colour(light, to.nrm, to.rgba);
    }
    std::copy(m.indices.begin(), m.indices.end(), open.indices.begin());
  }
  used_.meshes += size.meshes;
  used_.vertices += size.vertices;
  used_.indices += size.indices;
  if (!told.own)
    casters_.push_back({first, static_cast<uint32_t>(list_.size()) - first, told.entity});
}

void RtcwThings::add_model(const ThingsFrame& f, const RtcwSceneModel& told) {
  const auto at = models_.find(told.model);
  if (at == models_.end()) return;
  const auto stand = models_.find(told.stand.model);
  if (stand == models_.end()) return place_model(f, at->second, told);
  // On its stand, which itself is not seen; without the tag asked for, where the stand is.
  RtcwSceneModel hung = told;
  hung.axes = told.stand.axes;
  std::string tag = "tag_stand";
  if (told.stand.word != 0) tag += std::to_string(told.stand.word);
  ge::morph::TagPose on;
  if (ge::morph::tag_between(stand->second.lod.levels[0], tag, 0, 0, 0, &on)) {
    ge::morph::TagPose place{.axis = told.stand.axes};
    std::ranges::copy(told.origin, place.origin.begin());
    place = ge::morph::hung_on(place, on);
    std::ranges::copy(place.origin, std::begin(hung.origin));
    hung.axes = place.axis;
  }
  place_model(f, at->second, hung);
}

void RtcwThings::place_model(const ThingsFrame& f, const Model& model, const RtcwSceneModel& told) {
  Size size = size_of(model.lod);
  size.meshes *= 2, size.vertices *= 2, size.indices *= 2;  // a view through a mirror has its own
  if (!fits(size)) return;
  g3::ModelOnFrame on;
  on.model = &model.lod;
  on.look = &model.look;
  on.frame = told.frame;
  on.before = told.before;
  on.back = told.back;
  std::copy_n(told.origin, 3, on.place.origin.begin());
  on.place.axis = told.axes;
  on.lit_at = on.place.origin;
  g3::add_model_by_eye(list_, f.map->light_grid, *f.look, on, eyes_);
  used_.meshes += size.meshes;
  used_.vertices += size.vertices;
  used_.indices += size.indices;
}

bool RtcwThings::body_of(int32_t entity, RtcwHitBody* out) const {
  const auto found = stood_.find(entity);
  if (found == stood_.end()) return false;
  const Stood& was = found->second;
  const Figure& fig = figures_[static_cast<size_t>(was.told.look)];
  out->look = was.told.look;
  out->character = was.told.character;
  out->own = was.told.own;
  out->large = was.told.large;
  out->hat = fig.hat.has_value(), out->bare = was.pose.bare;
  std::copy_n(was.told.origin, 3, out->origin);
  const std::vector<gc::RtcwJointAt> joints =
      gc::rtcw_figure_joints(fig.figure, was.pose, kRtcwPieceJoints);
  const auto place = [&](const gc::RtcwJointAt& joint, float(&to)[3]) {
    for (size_t i = 0; i < 3; ++i) to[i] = was.told.origin[i] + (joint.has ? joint.at[i] : 0);
  };
  constexpr size_t kWaist = 4;
  place(joints[kWaist], out->torso);
  place(joints.back(), out->head);
  constexpr std::array<std::string_view, 1> kMouth{"tag_mouth"};
  if (out->hat) place(gc::rtcw_figure_joints(fig.figure, was.pose, kMouth)[0], out->mouth);
  for (size_t n = 0; n < std::min(joints.size(), fig.pieces.size()) && joints[n].has; ++n) {
    RtcwHitBody::Part& part = out->parts.emplace_back();
    place(joints[n], part.at);
    part.axes = joints[n].axes;
  }
  return true;
}

void RtcwThings::add_pieces(const ThingsFrame& f) {
  for (const RtcwHits::Piece& p : hits_.pieces()) {
    const Figure& fig = figures_[static_cast<size_t>(p.look)];
    const Model* model = nullptr;
    if (p.piece == kRtcwHatPiece)
      model = fig.hat ? &*fig.hat : nullptr;
    else if (const auto n = static_cast<size_t>(p.piece); n < fig.pieces.size())
      model = &piece_models_[static_cast<size_t>(fig.pieces[n])].second;
    if (model == nullptr) continue;
    RtcwSceneModel told;
    std::copy_n(p.at, 3, told.origin);
    told.axes = g3::figure_axes(p.turned);
    for (auto& axis : told.axes)
      for (float& c : axis) c *= p.size;
    place_model(f, *model, told);
  }
}

// Whether nothing solid of the map, its doors included, stands between.
bool RtcwThings::in_sight(const RtcwScene& scene, const float (&eye)[3],
                          const float (&at)[3]) const {
  constexpr float kPoint[3] = {0, 0, 0};
  constexpr int32_t kSolid = gc::kRtcwSolid;
  if (tracer_->trace(eye, at, kPoint, kPoint, kSolid).fraction < 1) return false;
  for (const auto* solids : {&scene.brushes, &scene.standins})
    for (const RtcwSceneBrush& b : *solids) {
      const g3::FigureAxes axes = g3::figure_axes(b.angles);
      float from[3] = {}, to[3] = {};
      for (size_t i = 0; i < 3; ++i)
        for (size_t k = 0; k < 3; ++k) {
          from[i] += (eye[k] - b.origin[k]) * axes[i][k];
          to[i] += (at[k] - b.origin[k]) * axes[i][k];
        }
      if (tracer_->trace(from, to, kPoint, kPoint, kSolid, static_cast<uint32_t>(b.brush))
              .fraction < 1)
        return false;
    }
  return true;
}

// The frame's map, not the read's: that one is gone by now.
void RtcwThings::trace_on(const ge::brush::Map& map) {
  if (traced_ == &map) return;
  tracer_ = std::make_unique<ge::brush::BrushTracer>(map);
  traced_ = &map;
}

RtcwGlowEye glow_eye(const ba::MaterialView& view) {
  RtcwGlowEye eye;
  std::copy_n(view.eye, 3, eye.at);
  const float angles[3] = {view.pitch, view.yaw, view.roll};
  eye.axes = g3::figure_axes(angles);
  const double half = static_cast<double>(view.fov_x) * (3.14159265358979323846 / 360.0);
  eye.across = static_cast<float>(ge::core::libm::sin(half) / ge::core::libm::cos(half));
  return eye;
}

constexpr uint32_t kFlatFaces[6] = {0, 1, 2, 0, 2, 3};
constexpr float kFlatSt[4][2] = {{0, 0}, {0, 1}, {1, 1}, {1, 0}};

// The four corners of a flat picture turned to the eye, from vertex `at` of an open mesh.
void put_flat(const g3::MeshList::Open& open, size_t at, const float (&corners)[4][3],
              const RtcwGlowEye& eye) {
  for (size_t v = 0; v < 4; ++v) {
    ba::SceneVertex& to = open.vertices[at + v];
    to = {};
    std::copy_n(corners[v], 3, to.pos);
    std::copy_n(kFlatSt[v], 2, to.st);
    for (size_t i = 0; i < 3; ++i) to.nrm[i] = -eye.axes[0][i];
  }
  for (size_t i = 0; i < 6; ++i)
    open.indices[at / 4 * 6 + i] = static_cast<uint32_t>(at) + kFlatFaces[i];
}

void RtcwThings::step_trails(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye) {
  const auto wet = [this](const float(&at)[3]) {
    return (tracer_->contents(at) & gc::kRtcwMaskWater) != 0;
  };
  step_rtcw_trails(trails_, scene.flights, scene.time_ms, dice_, wet);
  for (RtcwWispBody& body : wisp_bodies_) {
    if (!body.mouth) continue;
    float at[3];
    std::ranges::copy(*body.mouth, at);
    if (wet(at)) body.mouth.reset();
  }
  step_rtcw_wisps(wisps_, wisp_bodies_, trails_, scene.time_ms, dice_);
  hits_.step(
      scene, *f.map, *tracer_, muzzles_,
      [this](int32_t entity, RtcwHitBody* out) { return body_of(entity, out); }, trails_, dice_,
      eye);
  constexpr int32_t kForgotten = 500;
  std::erase_if(stood_, [&](const auto& kept) {
    return scene.time_ms < kept.second.at_ms || scene.time_ms - kept.second.at_ms > kForgotten;
  });
  for (const RtcwTrailLight& l : trails_.lights) add_light(l.at, l.colour, l.reach);
  for (const RtcwSceneLamp& l : scene.lamps) add_light(l.origin, l.colour, l.reach);
}

// Every puff of one picture is one mesh.
void RtcwThings::add_puffs(const RtcwGlowEye& eye, int32_t now) {
  puffs_.clear();
  RtcwPuffLook look;
  for (const RtcwPuff& p : trails_.puffs)
    if (rtcw_puff_look(p, eye, now, &look)) puffs_.push_back(look);
  std::stable_sort(puffs_.begin(), puffs_.end(), [](const RtcwPuffLook& a, const RtcwPuffLook& b) {
    return a.picture < b.picture;
  });
  for (size_t first = 0, next = 0; first < puffs_.size(); first = next) {
    const size_t picture = puffs_[first].picture;
    while (next < puffs_.size() && puffs_[next].picture == picture) ++next;
    ba::PlacedMesh mesh;
    mesh.material = puff_materials_[picture];
    if (mesh.material == g3::kNoMaterial) continue;
    mesh.shown = 1;
    const auto count = static_cast<uint32_t>(next - first);
    const g3::MeshList::Open open = list_.add(mesh, count * 4, count * 6);
    for (size_t n = 0; n < count; ++n) {
      const RtcwPuffLook& p = puffs_[first + n];
      put_flat(open, n * 4, p.corners, eye);
      for (size_t v = 0; v < 4; ++v) std::copy_n(p.colour, 4, open.vertices[n * 4 + v].rgba);
    }
  }
}

void RtcwThings::add_ribbons(const RtcwGlowEye& eye, int32_t now) {
  pieces_.clear();
  for (const RtcwRibbon& r : trails_.ribbons) rtcw_ribbon_strip(r, eye, now, &pieces_);
  if (pieces_.size() > kRibbonPieces) pieces_.resize(kRibbonPieces);
  std::ranges::stable_sort(pieces_, {}, &RtcwRibbonPiece::look);
  for (size_t first = 0, next = 0; first < pieces_.size(); first = next) {
    const RtcwRibbonLook look = pieces_[first].look;
    while (next < pieces_.size() && pieces_[next].look == look) ++next;
    ba::PlacedMesh mesh;
    mesh.material = ribbon_materials_[static_cast<size_t>(look)];
    if (mesh.material == g3::kNoMaterial) continue;
    mesh.shown = 1;
    const auto count = static_cast<uint32_t>(next - first);
    const g3::MeshList::Open open = list_.add(mesh, count * 4, count * 6);
    for (size_t n = 0; n < count; ++n) {
      const RtcwRibbonPiece& p = pieces_[first + n];
      put_flat(open, n * 4, p.corners, eye);
      for (size_t v = 0; v < 4; ++v) {
        ba::SceneVertex& to = open.vertices[n * 4 + v];
        const size_t end = v < 2 ? 0 : 1;
        to.st[0] = p.along[end];
        to.st[1] = v == 0 || v == 3 ? 1.0f : 0.0f;
        to.rgba[3] = p.strength[end];
        if (look == RtcwRibbonLook::kBlood) std::fill_n(to.rgba, 3, uint8_t{255});
        if (look != RtcwRibbonLook::kSpark) continue;
        // White hot, and yellower as it dies.
        const auto hot = static_cast<float>(p.strength[end]) / 255;
        to.rgba[0] = 255;
        to.rgba[1] = static_cast<uint8_t>((0.8f + 0.2f * hot) * 255);
        to.rgba[2] = static_cast<uint8_t>((0.4f + 0.4f * hot) * 255);
      }
    }
  }
}

void RtcwThings::add_glow(const RtcwSceneGlow& glow, bool seen, const RtcwGlowEye& eye,
                          int32_t now) {
  const float shown = step_rtcw_glow(glow_fades_[glow.entity], seen, now);
  float corners[4][3];
  if (shown <= 0 || !rtcw_glow_corners(glow, eye, corners)) return;
  ba::PlacedMesh mesh;
  mesh.material = glow_material_;
  mesh.shown = 1;
  const g3::MeshList::Open open = list_.add(mesh, 4, 6);
  put_flat(open, 0, corners, eye);
  for (size_t v = 0; v < 4; ++v) {
    ba::SceneVertex& to = open.vertices[v];
    std::copy_n(glow.colour, 3, to.rgba);
    to.rgba[3] = static_cast<uint8_t>(shown * 255);
  }
}

// A treasure's glow hangs in the middle of its model.
void RtcwThings::find_glow(const Model& model, const RtcwSceneModel& told) {
  if (finds_.size() == kFinds || model.lod.levels.empty() || model.lod.levels[0].frames.empty())
    return;
  const ge::morph::Frame& frame = model.lod.levels[0].frames[0];
  Find& find = finds_.emplace_back(
      Find{.glow = {.entity = told.entity, .colour = {255, 217, 128}, .size = 2}});
  for (size_t i = 0; i < 3; ++i) {
    find.at[i] = find.glow.origin[i] = told.origin[i];
    for (size_t k = 0; k < 3; ++k)
      find.glow.origin[i] += (frame.min[k] + frame.max[k]) * 0.5f * told.axes[k][i];
  }
}

// What the frame's models have about them: a treasure's glow, steam, a plane's propeller and guns.
void RtcwThings::step_models(const RtcwScene& scene) {
  for (const RtcwSceneModel& told : scene.models) {
    const auto at = models_.find(told.model);
    if (at == models_.end()) continue;
    if (told.treasure) find_glow(at->second, told);
    if (told.steams) {
      std::array<float, 3> spot{};
      std::ranges::copy(told.origin, spot.begin());
      wisp_bodies_.emplace_back(RtcwWispBody{.entity = told.entity}).steam = spot;
    }
    if (told.plane == RtcwPlane::kNone || at->second.lod.levels.empty()) continue;
    ge::morph::TagPose plane{.axis = told.axes};
    std::ranges::copy(told.origin, plane.origin.begin());
    const auto hang = [&](std::string_view tag, const Model& model,
                          const float(&turned)[3]) -> const float(*)[3] {
      ge::morph::TagPose on;
      if (!ge::morph::tag_between(at->second.lod.levels[0], tag, told.frame, told.frame, 0, &on))
        return nullptr;
      const ge::morph::TagPose where =
          ge::morph::hung_on(plane, on, {.axis = g3::figure_axes(turned)});
      RtcwSceneModel& part = in_hand_.emplace_back(&model, RtcwSceneModel{}).second;
      std::ranges::copy(where.origin, std::begin(part.origin));
      part.axes = where.axis;
      return &part.origin;
    };
    hang("tag_prop", propeller_, {static_cast<float>(scene.time_ms % 16), 0, 0});
    if (told.plane != RtcwPlane::kFires) continue;
    constexpr float kFlame[3] = {1, 0.6f, 0.23f};
    for (const std::string_view gun : {"tag_gun1", "tag_gun02"})
      if (const auto* muzzle =
              hang(gun, gun_flame_, {0, 90, static_cast<float>(ge::core::range(dice_, 0, 90))}))
        add_light(*muzzle, kFlame, static_cast<float>(200 + ge::core::int_in(dice_, 0, 31)));
  }
}

void RtcwThings::add_glows(const RtcwGlowEye& eye, const RtcwScene& scene) {
  if (glow_material_ == g3::kNoMaterial) return;
  uint32_t weighed = 0;
  for (const RtcwSceneGlow& glow : scene.glows) {
    if (weighed == kGlows) break;
    const bool towards = rtcw_glow_in_view(glow, eye);
    if (towards) ++weighed;
    const bool seen = towards && in_sight(scene, eye.at, glow.origin);
    add_glow(glow, seen, eye, scene.time_ms);
  }
  for (const Find& find : finds_)
    add_glow(find.glow, rtcw_looks_at(eye, find.at) && in_sight(scene, eye.at, find.at), eye,
             scene.time_ms);
}

ThingsDrawn RtcwThings::frame(const ThingsFrame& f) {
  list_.clear();
  casters_.clear();
  used_ = {};
  stood_in_ = false;
  const auto* scene = f.fx != nullptr ? dynamic_cast<const RtcwScene*>(f.fx->scene) : nullptr;
  if (scene == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
  list_.fogs = f.map->fogs;
  eyes_.eye = ba::eye_of(*f.eye);
  eyes_.fov_y = f.eye->fov_y;
  eyes_.through = f.through;
  lights_.clear();
  muzzles_.clear();
  in_hand_.clear();
  finds_.clear();
  wisp_bodies_.clear();
  standing_ = 0;
  for (const RtcwSceneFigure& told : scene->figures) pose_figure(told, scene->time_ms);
  step_models(*scene);
  trace_on(*f.map);
  const RtcwGlowEye eye = glow_eye(*f.eye);
  step_trails(f, *scene, eye);
  list_.lights = lights_;
  for (size_t i = 0; i < standing_; ++i)
    add_figure(f, *posed_figures_[i].first, posed_figures_[i].second);
  for (const RtcwSceneModel& told : scene->models) add_model(f, told);
  for (const auto& [model, where] : in_hand_) place_model(f, *model, where);
  add_pieces(f);
  hits_.add_marks(list_, scene->time_ms);
  add_ribbons(eye, scene->time_ms);
  add_puffs(eye, scene->time_ms);
  hits_.add_flying(list_, eye, scene->time_ms);
  add_glows(eye, *scene);
  if (motions_.size() > size_t{4} * kFigures)
    std::erase_if(motions_, [&](const auto& kept) {
      return scene->time_ms - kept.second.seen_ms > 10000 || kept.second.seen_ms > scene->time_ms;
    });
  return {list_.placed(), lights_, casters_};
}

}  // namespace

std::unique_ptr<WorldThings> make_rtcw_things(const ThingsRead& read) {
  if (read.files == nullptr || read.scene == nullptr || read.book == nullptr ||
      read.pictures == nullptr || read.map == nullptr)
    return nullptr;
  auto things = std::make_unique<RtcwThings>();
  things->read(read);
  return things;
}

}  // namespace shooters_edge::client
