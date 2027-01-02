// The characters, items and furniture of a level's scene as meshes (gpu_rtcw_things.hpp).
//
// ge:summary Figures read, posed, lit and placed; models by number; the room they take at most
// ge:keywords rtcw return-to-castle-wolfenstein things figures posed lit models room
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#include "shooters_edge/games/rtcw/client/gpu_rtcw_things.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "bsp/app/grid_light.hpp"
#include "bsp/trace.hpp"
#include "core/prng.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_air.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_beams.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_fading.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_fallen.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_glows.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_held_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_left.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_lender.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_moved.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_own_things.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_shades.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_signs.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_view_fog.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_fx.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_worn_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_debris.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_demo_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_guest_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_night.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_own_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_shared_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_touches.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_figure.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_fx.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_worn_lines.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_anim_play.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_cast_table.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_armour.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_casts.hpp"

namespace shooters_edge::client {

namespace {

namespace ba = ge::bsp::app;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

// What a frame has room for: as many as a level's busiest view holds, and no more.
constexpr uint32_t kFigures = 32, kModels = 192;
constexpr uint32_t kFinds = 8;     // the most treasures that glow
constexpr float kLitOver = 31;     // a figure's light is read this far over its origin
constexpr float kFigureBall = 48;  // the ball a figure's fog is picked by
// The even light of what is its own light (a bolt, a ghost), times the small one: all of its
// picture's colours.
constexpr float kOwnLight = 8;
constexpr int32_t kFlashMs = 30;  // a shot's flame and light stay this long
// The flags of one with a glass to the eyes, a cigarette in hand and breath to be seen.
constexpr int32_t kMounted = 0x40;  // at a gun on its stand
constexpr int32_t kLooking = 0x400000, kSmoking = 0x4000000, kBreathes = 0x400;
constexpr int32_t kHatOff = 0x8000;
constexpr int32_t kFiring = 0x100;  // the flag of one whose trigger is held
constexpr int32_t kClients = 64;    // players and the campaign's characters, not bodies left
constexpr int32_t kLoperStrikes = 0x8, kLoperCharged = 0x10000;  // a loper's flags

struct Size {
  uint32_t meshes = 0, vertices = 0, indices = 0;
  void take(const Size& o) {
    meshes = std::max(meshes, o.meshes);
    vertices = std::max(vertices, o.vertices);
    indices = std::max(indices, o.indices);
  }
};

struct Model : RtcwWornModel {
  g3::ModelLook fading;  // of what comes apart
};

struct Figure {
  gc::RtcwFigure figure;
  gc::RtcwArmour armour;
  ge::morph::Feet feet;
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

// The vertices the meshes of one thing that casts are put together under: more than any it has.
constexpr uint32_t kCastBatch = 4000;

// The feet `at` tells, about `origin`, and the floor under the one whose middle is at `middle_z`,
// into `out`: the shared world rings the water at his steps by them.
void stand_on(const gc::RtcwFeetAt& at, const std::array<float, 3>& origin, float middle_z,
              ThingsCaster& out) {
  constexpr auto kUnitM = static_cast<float>(ge::bsp::kUnitM);
  out.foot_count = at.count;
  out.stands_at = (middle_z - g3::kFigureFootDrop) * kUnitM;
  for (size_t i = 0; i < static_cast<size_t>(at.count); ++i) {
    const std::array<float, 3>& p = at.foot[i].at;
    out.foot[i] = {
        {(origin[0] + p[0]) * kUnitM, (origin[2] + p[2]) * kUnitM, (origin[1] + p[1]) * kUnitM},
        at.foot[i].lift * kUnitM};
  }
}

class RtcwThings final : public WorldThings {
 public:
  void read(const ThingsRead& r);
  ba::MeshRoom room() const override {
    const ba::MeshRoom hand = hand_.room();
    const ba::MeshRoom hits = RtcwHitsDrawn::room(), air = RtcwAirDrawn::room(),
                       beams = RtcwBeamsDrawn::room(), shades = RtcwShadesDrawn::room(),
                       signs = RtcwSignsDrawn::room(), glows = RtcwGlowsDrawn::room(),
                       left = left_.room(),
                       dead = RtcwFallen::room({figure_.meshes, figure_.vertices, figure_.indices});
    const ba::MeshRoom lent = lender_.room();
    constexpr uint32_t finer = RtcwMoved::kFaces;  // heads a film moves
    return {lent.meshes + kFigures * figure_.meshes + kModels * model_.meshes + glows.meshes +
                hits.meshes + air.meshes + hand.meshes + beams.meshes + shades.meshes +
                signs.meshes + dead.meshes + left.meshes + finer,
            lent.vertices + kFigures * figure_.vertices + kModels * model_.vertices +
                glows.vertices + finer * RtcwMoved::kVertices + hits.vertices + air.vertices +
                hand.vertices + beams.vertices + shades.vertices + signs.vertices + dead.vertices +
                left.vertices,
            lent.indices + kFigures * figure_.indices + kModels * model_.indices + glows.indices +
                finer * RtcwMoved::kIndices + hits.indices + air.indices + hand.indices +
                beams.indices + shades.indices + signs.indices + dead.indices + left.indices,
            ba::kMostMovingLights, true};
  }
  ThingsDrawn frame(const ThingsFrame& f) override;
  bool stood_in() const override { return stood_in_; }
  ThingsMuzzle own_muzzle() const override { return own_muzzle_; }
  const FallenBodies* fallen() const override { return fallen_.on() ? &fallen_.bodies() : nullptr; }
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
  void learn_worn(const ThingsRead& r);
  void wear_figure(const RtcwSceneFigure& told, const gc::RtcwFigureMotion& motion,
                   const Figure& fig, const gc::RtcwFigurePose& pose, gc::RtcwPosedFigure* posed);
  bool fits(const Size& more) const;
  void pose_figure(const RtcwSceneFigure& told, int32_t now);
  // Somebody else stands in this row than when the level was read.
  bool replaced(const RtcwScene& scene, size_t row) const {
    return row < scene.people.size() && row < looks_.size() && scene.people[row] != looks_[row];
  }
  void stand_guest(const RtcwSceneFigure& told, const RtcwWornModel& model,
                   gc::RtcwFigurePose& pose, int32_t now);
  void add_guests(const ThingsFrame& f, const RtcwScene& scene);
  void add_figure(const ThingsFrame& f, const RtcwSceneFigure& told,
                  const gc::RtcwPosedFigure& posed);
  void add_light(const float (&at)[3], const float (&colour)[3], float reach, uint8_t times = 1);
  void add_model(const ThingsFrame& f, const RtcwSceneModel& told);
  void place_model(const ThingsFrame& f, const RtcwWornModel& model, const RtcwSceneModel& told,
                   float least_light = 0, int32_t material = -1,
                   RtcwFadingColour colour = {255, 255, 255, 255},
                   const g3::ModelLook* look = nullptr,
                   const std::array<float, 3>& rise = {0, 0, 1});
  void burn_piece(const ThingsFrame& f, const Model& model, const RtcwSceneModel& told,
                  const RtcwHits::Piece& piece, float strength);
  void hear_pieces(int32_t now);
  void add_spirits(const ThingsFrame& f);
  void light_items(const RtcwScene& scene, const RtcwGlowEye& eye);
  void read_pieces(const ThingsRead& r, const g3::LodFind& find, Figure& out);
  void read_brush_pictures(const ThingsRead& r);
  bool body_of(int32_t entity, RtcwHitBody* out) const;
  void add_pieces(const ThingsFrame& f, int32_t now);
  void hold(const RtcwSceneFigure& told, const gc::RtcwFigureMotion& motion, const Figure& fig,
            const gc::RtcwFigurePose& pose, RtcwWispBody& body);
  bool in_sight(const RtcwScene& scene, const float (&eye)[3], const float (&at)[3]) const;
  void trace_on(const ge::bsp::Map& map);
  void step_beams(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye);
  void find_glow(const Model& model, const RtcwSceneModel& told);
  void step_models(const RtcwScene& scene);
  void forget();
  void flash_mounted(const RtcwScene& scene, const RtcwSceneModel& gun);
  void add_glows(const RtcwGlowEye& eye, const RtcwScene& scene, bool classic);
  void step_shades(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye);
  void step_trails(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye);
  void add_skin(const RtcwSceneFigure& told, const gc::RtcwPosedFigure& posed,
                const FallenOver& skin);
  void add_skins(const RtcwSceneFigure& told, const gc::RtcwPosedFigure& posed, int32_t now);
  std::vector<FallenOver> skins_of(const RtcwSceneFigure& told, int32_t now);
  void add_fallen(const ThingsFrame& f, const RtcwScene& scene);
  std::vector<RtcwBoltTarget> targets(const RtcwScene& scene) const;
  void hold_fire(const RtcwSceneFigure& told, const Figure& fig, const gc::RtcwFigurePose& pose,
                 const RtcwSceneHeld* held);
  void own_hand(const ThingsFrame& f, const RtcwScene& scene);

  // What another game's weapon worn over `told`'s looks like; null: it holds its own.
  const RtcwWornThing* worn_of(const RtcwSceneFigure& told) const;
  void add_worn_item(const ThingsFrame& f, const RtcwWornModel& lies, const RtcwSceneModel& told);
  void add_item_caster(uint32_t first, int32_t entity);
  double thickness(const RtcwSceneModel& told, size_t first);
  void add_own_item(const ThingsFrame& f, const RtcwWornModel& ours, const RtcwSceneModel& told);
  void add_missile(const ThingsFrame& f, const RtcwWornThing& worn, const RtcwSceneModel& told);
  RtcwWornLineAsk& ask_line(const RtcwSceneFigure& told, const RtcwWornThing& worn,
                            const float (&eye)[3], const float (&angles)[3]);
  void step_lines(const RtcwScene& scene);
  void lend_lines(const RtcwScene& scene);
  void sort_hits(const RtcwScene& scene);
  ThingsDrawn joined(const ThingsDrawn& lent, bool casts);

  RtcwHeldThings hand_;                       // the viewer's own weapon
  uint32_t held_first_ = 0, held_count_ = 0;  // its meshes in the frame's list
  RtcwWornThings worn_;
  RtcwOwnThings own_;
  RtcwLeftDrawn left_;                         // by an older game's weapons, in the classic picture
  const gc::RtcwWorn* wears_ = nullptr;        // the frame's
  const RtcwWornFigure* stands_in_ = nullptr;  // who every player is drawn as, the frame's
  std::unordered_map<int32_t, RtcwWornClock> worn_clocks_;  // by entity
  RtcwWornLines lines_;
  int32_t own_shot_ = 0;  // their last shot that threw a case
  gc::RtcwRelease release_ = gc::RtcwRelease::kSingle;
  std::vector<std::string> looks_, names_;
  std::vector<Figure> figures_;                      // by the book's row
  std::vector<gc::RtcwHeldWeapon> held_, skeletal_;  // by weapon
  std::unordered_map<int32_t, Model> models_;        // by the book's number
  RtcwMaterialRows materials_;                       // a posed part's material's row
  std::vector<std::pair<std::string, Model>> piece_models_;
  std::array<Model, kRtcwDebrisModels.size()> debris_;
  RtcwFading fading_;
  std::unordered_map<int32_t, int32_t> brush_fading_;    // `brush_pictures_`, thinning out
  std::unordered_map<int32_t, int32_t> brush_pictures_;  // by brush model: what its debris wears
  std::unordered_map<int32_t, gc::RtcwFigureMotion> motions_;  // by entity
  std::unordered_map<int32_t, gc::RtcwLaid> laid_;             // the same
  std::unordered_map<int32_t, Stood> stood_;                   // by entity
  std::unordered_map<int32_t, RtcwFindFade> item_fades_;       // by entity: looked at or not
  std::unordered_map<int32_t, float> item_light_;              // by entity: the frame's even light
  std::unique_ptr<ge::bsp::BrushTracer> tracer_;               // what stands before a glow
  const ge::bsp::Map* traced_ = nullptr;                       // the map it traces
  uint32_t glow_material_ = g3::kNoMaterial;
  std::array<uint32_t, 2> alight_{}, shocked_{};  // drawn over a body: burning, struck by lightning
  RtcwHitsDrawn hits_;
  RtcwLender lender_;                        // another game's own drawer, where it lends one
  std::unordered_set<int32_t> lent_models_;  // the entities it draws this frame
  std::vector<RtcwSceneHit> struck_;         // the frame's hits that are this game's to show
  std::vector<ba::PlacedMesh> placed_;       // the frame's meshes with the lender's behind them
  RtcwFallen fallen_;
  RtcwMoved moved_;
  std::vector<RtcwMuzzle> muzzles_;
  std::vector<RtcwShooter> shooters_;           // who fired on this frame
  std::unordered_map<int32_t, int32_t> spent_;  // by entity: its shot that threw a case last
  Model glass_, cigarette_, propeller_, gun_flame_;
  std::array<Model, kRtcwSpiritKinds> spirits_;
  std::array<int32_t, kRtcwSpiritKinds> spirit_materials_{-1, -1, -1};  // -1: the model's own
  Model lamp_head_, lamp_wreck_, lamp_foot_;                            // a searchlight's
  std::vector<std::pair<const Model*, RtcwSceneModel>> in_hand_;        // the frame's
  // The older games' monsters of the frame, and how far each is between two of its frames.
  struct GuestSeen {
    const RtcwSceneFigure* told;
    const RtcwWornModel* model;
    RtcwSceneModel at;
  };
  std::vector<GuestSeen> guests_;
  RtcwGuestPaces paces_;
  std::vector<RtcwWispBody> wisp_bodies_;
  bool night_ = false;  // the frame is seen through the night scope
  struct Find {
    RtcwSceneGlow glow;
    float at[3] = {};
  };
  RtcwAirDrawn air_;         // smoke, flames, ribbons and lightning
  std::vector<Find> finds_;  // the frame's treasures, and where each lies
  std::vector<ge::render::Glow> find_glows_;
  RtcwGlowsDrawn glows_;
  RtcwBeamsDrawn beams_;
  RtcwShadesDrawn shades_;
  RtcwSignsDrawn signs_;
  RtcwEffects effects_{};                 // as of this frame
  ThingsMuzzle own_muzzle_;               // for the shared fire on the viewer's own gun
  std::vector<RtcwSceneFlight> flights_;  // those whose trails are the game's own
  RtcwBreath breath_ = RtcwBreath::kInTheCold;
  RtcwWisps wisps_;
  Size figure_, model_, used_;  // the largest, and this frame's
  gc::RtcwPosedFigure posed_;
  g3::MeshList list_;
  std::vector<ThingsCaster> casters_;
  std::vector<FigureBox> touches_;             // what flies (rtcw_touches.hpp)
  std::unordered_map<int32_t, double> thick_;  // by model, or under 0 by the weapon worn over it
  g3::FrameEyes eyes_;
  ge::core::Rng dice_ = ge::core::make_rng(1);
  std::vector<RtcwSceneHeld> weapons_;  // by weapon: what shows as it fires
  std::vector<ba::MovingLight> lights_;
  // The frame's figures as posed, `standing_` of them: every light is known before one is lit.
  std::vector<std::pair<const RtcwSceneFigure*, gc::RtcwPosedFigure>> posed_figures_;
  size_t standing_ = 0;
  std::vector<const RtcwSceneFigure*> lying_;  // and those that lie as bodies
  int32_t now_ms_ = 0;
  uint32_t jumps_ = 0;  // FxFrame::jumps as the last frame had it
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

// Every worn figure in each side's dress, alone and with each gun it may hold.
void RtcwThings::learn_worn(const ThingsRead& r) {
  const gc::RtcwFigureTold told;
  gc::RtcwFigurePose pose;
  pose.flash = true;
  std::vector<std::pair<const gc::RtcwHeldWeapon*, bool>> guns{{nullptr, false}};
  for (const gc::RtcwHeldWeapon& gun : held_) guns.emplace_back(&gun, false);
  for (const RtcwWornThing& t : worn_.all()) guns.emplace_back(&t.held, true);
  for (const RtcwWornFigure& f : worn_.figures()) {
    for (size_t side = 0; side < kRtcwWornSides; ++side) {
      for (const auto& [gun, theirs] : guns) {
        if (gun != nullptr && (gun->gun.levels.empty() || side != 0 || !f.runs.empty())) continue;
        pose.weapon = gun;
        RtcwWornClock clock;
        const RtcwWornAsk ask{
            .told = &told, .pose = &pose, .side = static_cast<int32_t>(side), .now_ms = 1};
        pose_rtcw_worn(f, ask, clock, &posed_);
        learn(r, posed_);
      }
    }
  }
}

// A gunner at a mounted gun fires that, and the campaign's characters keep their own.
const RtcwWornThing* RtcwThings::worn_of(const RtcwSceneFigure& told) const {
  return told.character == 0 && (told.flags & kMounted) == 0 ? worn_.find(wears_, told.weapon)
                                                             : nullptr;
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
  out.feet = gc::find_rtcw_feet(out.figure);
  const gc::RtcwHung& hat = out.figure.acc[static_cast<size_t>(gc::RtcwAcc::kHat)];
  if (!hat.model.levels.empty()) {
    Model& m = out.hat.emplace();
    m.lod = hat.model;
    m.look =
        g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, hat.has_skin ? &hat.skin : nullptr);
    m.fading = fading_.look_of(r, m.lod, hat.has_skin ? &hat.skin : nullptr);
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
  for (const RtcwWornThing& t : worn_.all()) {
    pose.weapon = &t.held;
    if (t.held.gun.levels.empty()) continue;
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
      m.fading = fading_.look_of(r, m.lod);
      model_.take(size_of(m.lod));
      piece_models_.emplace_back(name, std::move(m));
      at = piece_models_.end() - 1;
    }
    out.pieces.push_back(static_cast<int32_t>(at - piece_models_.begin()));
  }
}

// Each breakable's first face's picture, for the debris that wears it.
void RtcwThings::read_brush_pictures(const ThingsRead& r) {
  for (const ge::bsp::Entity& e : r.map->entities) {
    const std::string_view name = e.get("model");
    int32_t number = 0;
    if (e.get("classname") != "func_explosive" || !name.starts_with('*')) continue;
    std::from_chars(name.data() + 1, name.data() + name.size(), number);
    if (number <= 0 || static_cast<size_t>(number) >= r.map->models.size()) continue;
    const ge::bsp::Model& brush = r.map->models[static_cast<size_t>(number)];
    if (brush.surface_count == 0) continue;
    const uint32_t picture = r.map->surfaces[brush.first_surface].texture;
    const uint32_t row =
        ba::add_entity_material(*r.scene, *r.book, *r.pictures, r.map->textures[picture].name);
    if (row == g3::kNoMaterial) continue;
    brush_pictures_[number] = static_cast<int32_t>(row);
    brush_fading_[number] = static_cast<int32_t>(fading_.row_of(r, r.map->textures[picture].name));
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
      own_.arm(r, h.gun, plain);
      own_.arm(r, h.gun, skeletal);
    }
    held_.push_back(std::move(plain));
    skeletal_.push_back(std::move(skeletal));
  }
  // The multiplayer packs' first script to name the glow is broken there: the game then shows no
  // glow at all, not a missing picture's square.
  const ge::bsp::Material* glow = r.book->find("flareShader");
  if (glow == nullptr || !glow->refused())
    glow_material_ = ba::add_entity_material(*r.scene, *r.book, *r.pictures, "flareShader");
  for (size_t n = 0; n < 2; ++n) {
    constexpr const char* kAlight[2] = {"entityOnFire2", "entityOnFire1"};
    constexpr const char* kShocked[2] = {"teslaDamageEffect", "teslaAltDamageEffect"};
    alight_[n] = ba::add_entity_material(*r.scene, *r.book, *r.pictures, kAlight[n]);
    shocked_[n] = ba::add_entity_material(*r.scene, *r.book, *r.pictures, kShocked[n]);
  }
  hits_.read(r);
  const ba::PictureSource inside = [](std::string_view, ge::assets::Image* picture) {
    *picture = inside_picture();
    return true;
  };
  materials_.emplace(kRtcwInside, ba::add_entity_material(*r.scene, *r.book, inside, kRtcwInside));
  fallen_.read(r, &materials_);
  glows_.reset();
  shades_.read(r);
  signs_.read(r, release_);
  worn_.read(r);
  for (const RtcwWornThing& t : worn_.all())
    for (const RtcwWornModel* m : {&t.missile, &t.piece}) model_.take(size_of(m->lod));
  for (const auto& [name, m] : worn_.guests()) model_.take(size_of(m.lod));
  for (const auto& [number, m] : worn_.flag_things()) model_.take(size_of(m.lod));
  ThingsRead with_worn = r;
  with_worn.pictures = &worn_.pictures();
  figures_.resize(looks_.size());
  for (size_t i = 1; i < looks_.size(); ++i) {
    read_figure(with_worn, find, looks_[i], figures_[i]);
    if (!figures_[i].read) continue;
    read_pieces(r, find, figures_[i]);
    const bool plated = figures_[i].armour.set != gc::RtcwArmourSet::kNone;
    fallen_.add(static_cast<int32_t>(i), looks_[i], figures_[i].figure,
                plated ? &figures_[i].armour : nullptr);
  }
  for (size_t i = 1; i < names_.size(); ++i) {
    if (names_[i].empty()) continue;
    own_.read(r, static_cast<int32_t>(i), names_[i]);
    Model m;
    if (!g3::open_lod_model(find, names_[i], m.lod, why, {.compressed_first = true})) continue;
    m.look = g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, nullptr);
    model_.take(size_of(m.lod));
    models_.emplace(static_cast<int32_t>(i), std::move(m));
  }
  for (const auto* ours : {&own_.lying(), &own_.flying()})
    for (const auto& [number, model] : *ours) model_.take(size_of(model.lod));
  learn_worn(with_worn);
  worn_.done();
  left_.read(r);
  for (const auto& [name, m] : left_.models()) model_.take(size_of(m.lod));
  hand_.read(r);
  hand_.read(worn_);
  const RtcwMapFogs fogs = rtcw_map_fogs(*r.map, *r.book);
  std::vector<ge::shooter::Vec3f> middles;
  middles.reserve(r.map->models.size());
  for (const ge::bsp::Model& m : r.map->models)
    middles.push_back(
        {(m.mins[0] + m.maxs[0]) / 2, (m.mins[1] + m.maxs[1]) / 2, (m.mins[2] + m.maxs[2]) / 2});
  rtcw_play_map(std::make_shared<const RtcwPlayMap>(
      RtcwPlayMap{fogs.air, ba::distance_fog(fogs.sky), rtcw_sky_scene(*r.map), fogs.water,
                  rtcw_map_grounds(*r.map), middles}));
  const bool single = release_ == gc::RtcwRelease::kSingle;
  const auto in_hand = [&](const char* name, Model& m) {
    if (!g3::open_lod_model(find, name, m.lod, why, {.compressed_first = true})) return;
    m.look = g3::model_look(*r.scene, *r.book, *r.pictures, m.lod, nullptr);
    model_.take(size_of(m.lod));
  };
  in_hand(single ? "models/powerups/holdable/binocs_thirdperson.md3"
                 : "models/multiplayer/binocs/binocs.md3",
          glass_);
  if (single) {
    in_hand("models/players/infantryss/acc/cig.md3", cigarette_);
    in_hand("models/mapobjects/light/searchlight1_l.md3", lamp_head_);
    in_hand("models/mapobjects/light/searchlight_l_broke.md3", lamp_wreck_);
    in_hand("models/mapobjects/light/searchlight1_b.md3", lamp_foot_);
    beams_.read(r, release_);
    in_hand("models/mapobjects/skull/skul2t.md3", spirits_[0]);
    in_hand("models/players/beast/ghost.md3", spirits_[1]);
    in_hand("models/players/supersoldier/ssghost.md3", spirits_[2]);
    spirit_materials_[0] = static_cast<int32_t>(
        ba::add_entity_material(*r.scene, *r.book, *r.pictures, "zombieSpiritSkull"));
    spirit_materials_[1] = static_cast<int32_t>(
        ba::add_entity_material(*r.scene, *r.book, *r.pictures, "helgaSpiritGhost"));
  }
  for (size_t n = 0; n < debris_.size(); ++n) {
    in_hand(std::string(kRtcwDebrisModels[n]).c_str(), debris_[n]);
    debris_[n].fading = fading_.look_of(r, debris_[n].lod);
  }
  read_brush_pictures(r);
  in_hand("models/mapobjects/vehicles/m109_prop.md3", propeller_);
  in_hand("models/mapobjects/vehicles/gunflare.md3", gun_flame_);
  // Last, so that smoke hides the flame at a rocket's tail.
  air_.read(r, release_);
  lender_.read(r);
}

bool RtcwThings::fits(const Size& more) const {
  const ba::MeshRoom most = room();
  return used_.meshes + more.meshes <= most.meshes &&
         used_.vertices + more.vertices <= most.vertices &&
         used_.indices + more.indices <= most.indices;
}

void RtcwThings::add_light(const float (&at)[3], const float (&colour)[3], float reach,
                           uint8_t times) {
  if (lights_.size() >= ba::kMostMovingLights || colour[0] + colour[1] + colour[2] <= 0) return;
  ba::MovingLight& light = lights_.emplace_back();
  std::copy_n(at, 3, light.origin);
  std::copy_n(colour, 3, light.colour);
  light.radius = reach;
  light.times = times;
}

// The figure worn over a player's own, in `posed`; the campaign's characters are themselves.
void RtcwThings::wear_figure(const RtcwSceneFigure& told, const gc::RtcwFigureMotion& motion,
                             const Figure& fig, const gc::RtcwFigurePose& pose,
                             gc::RtcwPosedFigure* posed) {
  const auto clip = static_cast<size_t>(told.legs_anim & (gc::kRtcwAnimToggle - 1));
  const std::vector<gc::RtcwClip>& clips = fig.figure.table.clips;
  const gc::RtcwClip* legs = fig.figure.has_table && clip < clips.size() ? &clips[clip] : nullptr;
  const RtcwWornThing* worn = worn_of(told);
  gc::RtcwFigurePose as = pose;  // a gun made for this game's jointed bodies hangs another way
  const auto weapon = static_cast<size_t>(std::max(told.weapon, 0));
  const bool theirs = worn != nullptr && pose.weapon == &worn->held;
  if (pose.weapon != nullptr && !theirs) as.weapon = &held_[weapon];
  RtcwWornAsk ask{.told = &told,
                  .does = rtcw_worn_doing(told, motion, legs, now_ms_),
                  .pose = &as,
                  .gun_scale = theirs ? kRtcwWornScale : 1.0f,
                  .side = rtcw_worn_side(looks_[static_cast<size_t>(told.look)]),
                  .shot_ms = motion.shot_ms,
                  .now_ms = now_ms_};
  if (worn != nullptr)
    ask.stance = rtcw_worn_stance(worn->look->arm);
  else if (weapon < weapons_.size())
    ask.stance = rtcw_worn_stance(weapons_[weapon].gun);
  pose_rtcw_worn(*stands_in_, ask, worn_clocks_[told.entity], posed);
}

namespace {

// A film's dead in the pose it died in: its clips run up to there by a clock of their own, so they
// are as far in however late it is met. What `pose` carries stays.
void stand_as_it_died(const RtcwSceneFigure& told, const gc::RtcwFigure& figure, int32_t now,
                      gc::RtcwFigurePose& pose) {
  constexpr int32_t kStep = 50, kMost = 4000;
  const int32_t into =
      std::clamp(static_cast<int32_t>(std::lround(told.death.pose_s * 1000)), 0, kMost);
  gc::RtcwFigureMotion motion;
  ge::core::Rng dice = ge::core::make_rng(told.death.seed);
  const auto draw = [&dice] { return ge::core::int_in(dice, 0, 32767); };
  for (int32_t at = now - into; at < now; at += kStep)
    gc::step_rtcw_motion(motion, told, figure, at, draw, &pose);
  gc::step_rtcw_motion(motion, told, figure, now, draw, &pose);
}

}  // namespace

void RtcwThings::pose_figure(const RtcwSceneFigure& told, int32_t now) {
  if (told.look <= 0 || static_cast<size_t>(told.look) >= figures_.size() ||
      !figures_[static_cast<size_t>(told.look)].read) {
    stood_in_ = true;
    return;
  }
  const Figure& fig = figures_[static_cast<size_t>(told.look)];
  gc::RtcwFigurePose pose;
  gc::RtcwFigureMotion& motion = motions_[told.entity];
  motion.shuts_ms = effects_.blink_ms;
  motion.turn_rate = effects_.turn_rate;
  gc::RtcwFigureTold shown = told;
  gc::lay_rtcw_met_dead(laid_[told.entity], now, shown);
  gc::step_rtcw_motion(
      motion, shown, fig.figure, now, [this] { return ge::core::int_in(dice_, 0, 32767); }, &pose);
  const std::vector<gc::RtcwHeldWeapon>& guns = fig.figure.files.skeletal ? skeletal_ : held_;
  // A gunner at a mounted gun has both hands on it.
  if (told.weapon > 0 && static_cast<size_t>(told.weapon) < guns.size() &&
      (told.flags & (kMounted | kLooking)) == 0 &&
      !guns[static_cast<size_t>(told.weapon)].gun.levels.empty())
    pose.weapon = &guns[static_cast<size_t>(told.weapon)];
  const RtcwWornThing* worn = worn_of(told);
  if (worn != nullptr && pose.weapon != nullptr && !worn->held.gun.levels.empty())
    pose.weapon = &worn->held;
  pose.bare = (told.flags & kHatOff) != 0;
  if (fig.armour.set != gc::RtcwArmourSet::kNone) {
    pose.armour = &fig.armour;
    pose.damage = told.damage;
  }
  if (const RtcwWornModel* guest = worn_.guest(told.guest); told.guest != 0 && guest != nullptr)
    return stand_guest(told, *guest, pose, now);
  const bool other = stands_in_ != nullptr && told.character == 0;
  if (told.death.told()) {
    stand_as_it_died(told, fig.figure, now, pose);
    const bool lies = !other && fallen_.meet_told(told, pose);
    if (lies) lying_.push_back(&told);
    if (lies || told.death.gibbed) {
      stood_[told.entity] = {told, pose, now};
      return;
    }
  }
  if (!other && fallen_.meet(told, pose)) {
    stood_[told.entity] = {told, pose, now};
    lying_.push_back(&told);
    return;
  }
  const bool shot = motion.shot_ms >= 0 && now - motion.shot_ms < kFlashMs;
  // A frame may be drawn twice: a shot throws out its case once.
  if (motion.shot_ms == now && std::exchange(spent_[told.entity], now) != now && !told.own &&
      told.weapon > 0 && static_cast<size_t>(told.weapon) < weapons_.size()) {
    RtcwShooter from{.throws = weapons_[static_cast<size_t>(told.weapon)].spent,
                     .mounted = (told.flags & kMounted) != 0};
    if (worn != nullptr) from.throws = RtcwSpent::kNone;
    if (from.mounted) from.throws = RtcwSpent::kCase;
    std::copy_n(told.origin, 3, from.at);
    std::copy_n(told.angles, 3, from.angles);
    if (from.throws != RtcwSpent::kNone) shooters_.push_back(from);
  }
  const RtcwSceneHeld* fire = pose.weapon == nullptr ? nullptr
                              : worn != nullptr      ? &worn->fires
                                                     : &weapons_[static_cast<size_t>(told.weapon)];
  if (fire != nullptr && fire->flashes && shot) {
    pose.flash = true;
    pose.flash_roll = static_cast<float>(ge::core::range(dice_, -10, 10));
  }
  if (told.moved != nullptr && !other) open_mouth(fig.figure, *told.moved, pose);
  if (standing_ == posed_figures_.size()) posed_figures_.emplace_back();
  auto& [who, posed] = posed_figures_[standing_++];
  who = &told;
  if (other)
    wear_figure(told, motion, fig, pose, &posed);
  else
    pose.feet = &fig.feet, gc::pose_rtcw_figure(fig.figure, pose, &posed),
    fallen_.ease_up(told, pose.bare, posed);
  if (told.moved != nullptr && !other) {
    const auto bones = moves_body(*told.moved) ? fallen_.bones_of(told.look, told.damage) : nullptr;
    moved_.wear({told.entity, &fig.figure, bones.get()}, *told.moved, posed);
  }
  pose.feet = nullptr;  // kept below for longer than the figure's files may be
  stood_[told.entity] = {told, pose, now};
  if (pose.weapon != nullptr) {
    RtcwMuzzle& m = muzzles_.emplace_back(RtcwMuzzle{.entity = told.entity});
    for (size_t i = 0; i < 3; ++i) m.at[i] = told.origin[i] + posed.muzzle[i];
  } else {
    // No gun of its own is seen: its rounds come from before its eyes, a mounted gun's from lower.
    constexpr float kEyes = 40, kAhead = 14, kLower = 32;
    const g3::FigureAxes facing = g3::figure_axes(told.angles);
    RtcwMuzzle& m = muzzles_.emplace_back(RtcwMuzzle{.entity = told.entity});
    for (size_t i = 0; i < 3; ++i) m.at[i] = told.origin[i] + kAhead * facing[0][i];
    m.at[2] += (told.flags & kMounted) != 0 ? kEyes - kLower : kEyes;
  }
  if (worn != nullptr && !told.own && !told.dead) {
    constexpr float kEyes = 40;
    const float eye[3] = {told.origin[0], told.origin[1], told.origin[2] + kEyes};
    RtcwWornLineAsk& line = ask_line(told, *worn, eye, told.angles);
    std::ranges::copy(muzzles_.back().at, line.muzzle.begin());
    line.firing = (told.flags & kFiring) != 0;
    line.shot_ms = motion.shot_ms;
  }
  if (!told.own) {
    RtcwWispBody& body = wisp_bodies_.emplace_back(RtcwWispBody{.entity = told.entity});
    if (fire != nullptr) {
      body.barrel = fire->barrel;
      std::ranges::copy(muzzles_.back().at, body.muzzle.begin());
    }
    hold(told, motion, fig, pose, body);
    hold_fire(told, fig, pose, fire);
  }
  if (fire != nullptr && !told.own && (shot || fire->steady) && (told.flags & kFiring) != 0) {
    float at[3];
    for (size_t i = 0; i < 3; ++i) at[i] = told.origin[i] + posed.muzzle[i];
    add_light(at, fire->light, fire->reach + static_cast<float>(ge::core::int_in(dice_, 0, 31)));
  }
}

// An older game's monster in his place: what strikes him is still looked for on his own bones.
void RtcwThings::stand_guest(const RtcwSceneFigure& told, const RtcwWornModel& model,
                             gc::RtcwFigurePose& pose, int32_t now) {
  pose.bare = true;  // it has no hat to lose
  stood_[told.entity] = {told, pose, now};
  guests_.emplace_back(&told, &model, paces_.place(told, now));
  if (told.dead) return;
  constexpr float kAhead = 20, kUp = 8;
  RtcwMuzzle& m = muzzles_.emplace_back(RtcwMuzzle{.entity = told.entity});
  const RtcwSceneModel& at = guests_.back().at;
  for (size_t i = 0; i < 3; ++i) m.at[i] = at.origin[i] + kAhead * at.axes[0][i];
  m.at[2] += kUp;
}

void RtcwThings::add_guests(const ThingsFrame& f, const RtcwScene& scene) {
  for (const GuestSeen& g : guests_) {
    const auto first = static_cast<uint32_t>(list_.size());
    place_model(f, *g.model, g.at);
    const auto count = static_cast<uint32_t>(list_.size()) - first;
    if (count > 0) {
      casters_.push_back({first, count, g.told->entity});
      ge::morph::TagPose at;
      std::copy_n(g.at.origin, 3, at.origin.begin());
      at.axis = g.at.axes;
      stand_on(gc::rtcw_feet_in(g.model->feet, g.model->lod,
                                {g.at.before, g.at.frame, 1 - g.at.back}, at),
               {0, 0, 0}, g.told->origin[2], casters_.back());
    }
    for (const FallenOver& skin : skins_of(*g.told, scene.time_ms))
      place_model(f, *g.model, g.at, 1, static_cast<int32_t>(skin.material),
                  std::to_array(skin.colour), nullptr, std::to_array(skin.rise));
  }
  paces_.forget(scene.time_ms);
}

// What a body has in its hands besides its weapon, and what rises from it.
void RtcwThings::hold(const RtcwSceneFigure& told, const gc::RtcwFigureMotion& motion,
                      const Figure& fig, const gc::RtcwFigurePose& pose, RtcwWispBody& body) {
  const bool smokes = release_ == gc::RtcwRelease::kSingle && (told.flags & kSmoking) != 0;
  const bool looks = (told.flags & kLooking) != 0;
  const bool breathes =
      !told.dead && (breath_ == RtcwBreath::kAll ||
                     (breath_ == RtcwBreath::kInTheCold && (told.flags & kBreathes) != 0));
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
    where.casts = true;
  };
  if (looks && (stands_in_ == nullptr || told.character != 0)) put(joints[0], glass_);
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
  ba::EntityLight light =
      ba::entity_light(f.map->light_grid, *f.look, lit, kMapAxes, list_.lights, 0);
  const bool in_scope = night_ && told.entity < kClients;
  if (in_scope) rtcw_night_light(light);
  const auto first = static_cast<uint32_t>(list_.size());
  uint32_t cast = 0;
  const std::string* part = nullptr;
  for (const gc::RtcwMesh& m : posed.meshes) {
    // Each thing held or worn casts a shadow of its own; the body under them none.
    if (part == nullptr || *part != m.part)
      cast = list_.casts && m.part != "body" ? static_cast<uint32_t>(list_.size()) + 1 : 0;
    part = &m.part;
    const auto row = materials_.find(m.material);
    if (row == materials_.end() || row->second == g3::kNoMaterial || m.indices.empty()) continue;
    ba::PlacedMesh mesh;
    mesh.material = row->second;
    std::copy_n(told.origin, 3, mesh.place.origin);
    mesh.shown = told.own ? uint8_t{2} : uint8_t{0};
    mesh.keeps_light = in_scope;
    mesh.light = light;
    mesh.lit = true;
    mesh.least_light = 0;
    mesh.cast = cast;
    std::copy_n(light.toward, 3, mesh.light_from);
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
  const auto count = static_cast<uint32_t>(list_.size()) - first;
  add_skins(told, posed, now_ms_);
  if (told.own) return;
  casters_.push_back({first, count, told.entity});
  stand_on(posed.feet, std::to_array(told.origin), told.origin[2], casters_.back());
}

// A body drawn once more in another material, over what it is.
void RtcwThings::add_skin(const RtcwSceneFigure& told, const gc::RtcwPosedFigure& posed,
                          const FallenOver& skin) {
  const Size size = size_of(posed);
  if (!fits(size)) return;
  for (const gc::RtcwMesh& m : posed.meshes) {
    if (m.indices.empty()) continue;
    ba::PlacedMesh mesh;
    mesh.material = skin.material;
    std::copy_n(told.origin, 3, mesh.place.origin);
    std::ranges::copy(skin.colour, std::begin(mesh.colour));
    std::ranges::copy(skin.rise, std::begin(mesh.rise));
    mesh.shown = told.own ? uint8_t{2} : uint8_t{0};
    const size_t count = m.positions.size() / 3;
    const g3::MeshList::Open open =
        list_.add(mesh, static_cast<uint32_t>(count), static_cast<uint32_t>(m.indices.size()));
    for (size_t v = 0; v < count; ++v) {
      ba::SceneVertex& to = open.vertices[v];
      to = {};
      std::copy_n(&m.positions[3 * v], 3, to.pos);
      std::copy_n(&m.normals[3 * v], 3, to.nrm);
      std::copy_n(&m.st[2 * v], 2, to.st);
      std::ranges::copy(skin.colour, std::begin(to.rgba));
    }
    std::copy(m.indices.begin(), m.indices.end(), open.indices.begin());
  }
  used_.meshes += size.meshes;
  used_.vertices += size.vertices;
  used_.indices += size.indices;
}

// Flames on one alight, and the shine of lightning on one it struck.
std::vector<FallenOver> RtcwThings::skins_of(const RtcwSceneFigure& told, int32_t now) {
  std::vector<FallenOver> out;
  const auto wear = [&](uint32_t material, const std::array<uint8_t, 4>& colour) {
    if (material == g3::kNoMaterial) return;
    const float(&rise)[3] = motions_[told.entity].rise;
    FallenOver& over = out.emplace_back(FallenOver{.material = material});
    std::ranges::copy(colour, over.colour);
    std::ranges::copy(rise, over.rise);
  };
  if (told.alight > 0)
    for (const uint32_t material : alight_)
      wear(material, {255, 255, 255, static_cast<uint8_t>(255 * std::min(told.alight, 1.0f))});
  const float struck = air_.shocked(told.entity, now);
  if (struck <= 0) return out;
  const auto of = [struck](float most) { return static_cast<uint8_t>(most * struck); };
  wear(shocked_[now / 50 % (2 + now % 2) == 0 ? 1 : 0], {of(50), of(130), of(255), 255});
  return out;
}

void RtcwThings::add_skins(const RtcwSceneFigure& told, const gc::RtcwPosedFigure& posed,
                           int32_t now) {
  for (const FallenOver& skin : skins_of(told, now)) add_skin(told, posed, skin);
}

// Those who lie as bodies, and those nobody is in any more.
void RtcwThings::add_fallen(const ThingsFrame& f, const RtcwScene& scene) {
  RtcwOvers overs;
  int32_t own = -1;
  for (const RtcwSceneFigure* told : lying_) {
    if (told->own) own = told->entity;
    overs[told->entity] = skins_of(*told, scene.time_ms);
  }
  fallen_.draw({f, list_, eyes_, {figure_.meshes, figure_.vertices, figure_.indices}, own, night_},
               overs);
  for (const FallenMeshes::Drawn& d : fallen_.drawn())
    if (own < 0 || d.entity != own) casters_.push_back({d.first, d.count, d.entity});
}

void RtcwThings::add_model(const ThingsFrame& f, const RtcwSceneModel& told) {
  if (told.guest_shot != 0)
    if (const RtcwWornModel* shot = worn_.guest_shot(told.guest_shot); shot != nullptr) {
      RtcwSceneModel at = told;
      at.frame = at.before = 0;
      return place_model(f, *shot, at);
    }
  // Quake II's hook and techs. A hook of ours stands for the hook, and needs none of its files.
  const RtcwWornModel* our_hook = told.hook ? own_.flies(told.model) : nullptr;
  if (const RtcwWornModel* lent = our_hook != nullptr ? our_hook : worn_.flag_thing(told.model);
      lent != nullptr) {
    constexpr float kShows = 0.6f;  // the least light it is found by, as in its own game
    return place_model(f, *lent, told, kShows);
  }
  if (told.worn != 0)
    if (const RtcwWornThing* worn = worn_.find(wears_, told.worn);
        worn != nullptr && worn->missile.has())
      return add_missile(f, *worn, told);
  if (const RtcwWornModel* lies = worn_.item(wears_, told.lies.item); lies != nullptr)
    return add_worn_item(f, *lies, told);
  if (const RtcwWornModel* ours = told.item ? own_.lies(told.model) : nullptr)
    return add_own_item(f, *ours, told);
  if (const RtcwWornModel* ours = told.flies ? own_.flies(told.model) : nullptr)
    return place_model(f, *ours, told);
  auto at = models_.find(told.model);
  RtcwSceneModel hung = told;
  if (at == models_.end() && told.instead != 0) {
    at = models_.find(told.instead);
    hung.axes = told.instead_axes;
  }
  if (at == models_.end()) return;
  const auto stand = models_.find(told.stand.model);
  const auto lit = item_light_.find(told.entity);
  const float least = told.item && lit != item_light_.end() ? lit->second
                      : told.shone                          ? 1.0f
                                                            : 0.0f;
  if (stand == models_.end()) return place_model(f, at->second, hung, least);
  // On its stand, which itself is not seen; without the tag asked for, where the stand is.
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
  place_model(f, at->second, hung, least);
}

// One of ours on the floor there, at the size it was made and on no stand.
void RtcwThings::add_own_item(const ThingsFrame& f, const RtcwWornModel& ours,
                              const RtcwSceneModel& told) {
  RtcwSceneModel at = told;
  at.frame = at.before = 0;
  at.axes = told.upright;
  const auto lit = item_light_.find(told.entity);
  const auto first = static_cast<uint32_t>(list_.size());
  place_model(f, ours, at, lit != item_light_.end() ? lit->second : 0.0f);
  add_item_caster(first, told.entity);
}

// A borrowed item throws a shadow under the moving lights, as it does in its own game.
void RtcwThings::add_item_caster(uint32_t first, int32_t entity) {
  const uint32_t count = static_cast<uint32_t>(list_.size()) - first;
  if (count > 0) casters_.push_back({first, count, -1, entity});
}

// How thick the thing just drawn is, m (its meshes from `first`): measured the first time.
double RtcwThings::thickness(const RtcwSceneModel& told, size_t first) {
  if (!told.flies && !told.item) return 0;
  double& thick = thick_[told.worn != 0 ? -told.worn : told.model];
  if (thick > 0) return thick;
  std::array<float, 3> lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
  for (const ba::PlacedMesh& mesh : list_.placed().subspan(first))
    for (const ba::SceneVertex& v : mesh.vertices)
      for (size_t k = 0; k < 3; ++k)
        lo[k] = std::min(lo[k], v.pos[k]), hi[k] = std::max(hi[k], v.pos[k]);
  if (lo[0] > hi[0]) return 0;  // nothing was drawn
  thick = rtcw_touch_radius({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
  return thick;
}

// Another game's item where one of this game's lies: it turns and hangs as in its own game, and is
// found in this campaign's dark cellars by the even light and the brightening its own things have.
void RtcwThings::add_worn_item(const ThingsFrame& f, const RtcwWornModel& lies,
                               const RtcwSceneModel& told) {
  RtcwSceneModel at = told;
  at.frame = at.before = 0;
  const double seconds = 0.001 * static_cast<double>(now_ms_);
  const float angles[3] = {0, lies.moves.turns() ? item_turn(seconds) : told.lies.yaw, 0};
  at.axes = g3::figure_axes(angles);
  at.origin[2] += told.lies.lift;
  RtcwFadingColour colour = {255, 255, 255, 255};
  if (lies.moves.glows) {
    const float share = (1 + item_pulse(seconds)) / (1 + kItemPulse);
    const auto lit = static_cast<uint8_t>(std::lround(255 * share));
    colour[0] = colour[1] = colour[2] = lit;
  }
  const auto found = item_light_.find(told.entity);
  const auto first = static_cast<uint32_t>(list_.size());
  place_model(f, lies, at, found != item_light_.end() ? found->second : 1.0f, -1, colour);
  add_item_caster(first, told.entity);
}

// What another game's weapon sent; one that shines is as bright as its picture.
void RtcwThings::add_missile(const ThingsFrame& f, const RtcwWornThing& worn,
                             const RtcwSceneModel& told) {
  const RtcwWornLook& look = *worn.look;
  if (rtcw_shared_ball(look, effects_.shared)) return;
  RtcwSceneModel at = told;
  at.frame = at.before = 0;
  if (look.glows) {  // its square's front looks along the first axis
    at.axes = rtcw_glow_eye(*f.eye).axes;
    for (size_t i = 0; i < 3; ++i) at.axes[0][i] = -at.axes[0][i], at.axes[1][i] = -at.axes[1][i];
  }
  place_model(f, worn.missile, at, look.shines[0] + look.shines[1] + look.shines[2] > 0 ? 1.0f : 0);
}

// Its muzzle a little under the eye until the caller knows better.
RtcwWornLineAsk& RtcwThings::ask_line(const RtcwSceneFigure& told, const RtcwWornThing& worn,
                                      const float (&eye)[3], const float (&angles)[3]) {
  constexpr float kUnder = 8;
  RtcwWornLineAsk& line = lines_.asked.emplace_back(RtcwWornLineAsk{.entity = told.entity});
  std::copy_n(eye, 3, line.eye.begin());
  line.muzzle = line.eye;
  line.muzzle[2] -= kUnder;
  std::copy_n(angles, 3, line.angles);
  line.look = worn.look;
  line.reach = gc::rtcw_worn_arm(wears_, told.weapon)->reach;
  line.has_piece = worn.piece.has();
  return line;
}

// Those the lending game draws itself, each to where it ends and the wall it ends on.
void RtcwThings::lend_lines(const RtcwScene& scene) {
  if (!lender_.on()) return;
  constexpr float kPoint[3] = {0, 0, 0};
  constexpr float kBehind = 2;  // a wall this near the end is what it ended on
  const int32_t mask = gc::rtcw_mask_shot(release_ == gc::RtcwRelease::kSingle);
  const RtcwWornSweep sweep = [&](const std::array<float, 3>& from,
                                  const std::array<float, 3>& to) {
    return tracer_->trace(from.data(), to.data(), kPoint, kPoint, mask).fraction;
  };
  const auto self = std::ranges::find_if(scene.figures, [](const auto& who) { return who.own; });
  std::erase_if(lines_.asked, [&](const RtcwWornLineAsk& ask) {
    if (effects_.shared.arcs && ask.look->line == RtcwWornLine::kBeam) return true;
    const std::array<float, 3> end = rtcw_worn_line_end(ask, scene.bodies, sweep);
    const ge::shooter::Vec3f way =
        ge::shooter::angle_vectors({ask.angles[0], ask.angles[1], ask.angles[2]}).forward;
    const float past[3] = {end[0] + way.x * kBehind, end[1] + way.y * kBehind,
                           end[2] + way.z * kBehind};
    const float before[3] = {end[0] - way.x * kBehind, end[1] - way.y * kBehind,
                             end[2] - way.z * kBehind};
    const ge::bsp::Trace met = tracer_->trace(before, past, kPoint, kPoint, mask);
    std::array<float, 3> off{};
    if (met.fraction < 1 && !met.start_solid) std::copy_n(met.plane.n, 3, off.begin());
    const bool own = self != scene.figures.end() && self->entity == ask.entity;
    return lender_.line(ask, own, end, off, scene.time_ms);
  });
}

// The hits left to this game: neither the lending game's nor under the end of a beam.
void RtcwThings::sort_hits(const RtcwScene& scene) {
  struck_.clear();
  for (const RtcwSceneHit& hit : scene.hits) {
    if (lender_.strike(scene, hit, effects_.shared)) continue;
    if (rtcw_left_by_guest(scene, hit)) continue;  // Quake's and Quake II's leave their own
    const RtcwWornLook* look = rtcw_struck_by(scene, hit);
    if (look != nullptr && look->line != RtcwWornLine::kNone && hit.kind == RtcwHitKind::kRound)
      continue;
    struck_.push_back(hit);
  }
}

// The frame's meshes, lights and casters with the lending game's after them.
ThingsDrawn RtcwThings::joined(const ThingsDrawn& lent, bool casts) {
  const std::span<const ba::PlacedMesh> own = list_.placed();
  if (lent.meshes.empty())
    return {own, lights_, casters_, touches_, {}, casts, kCastBatch, held_first_, held_count_};
  placed_.assign(own.begin(), own.end());
  placed_.insert(placed_.end(), lent.meshes.begin(), lent.meshes.end());
  // What it started now counts from its own clock; the frame's materials run on another.
  for (ba::PlacedMesh& mesh : std::span(placed_).subspan(own.size()))
    if (mesh.clock_from != 0) mesh.clock_from += lender_.behind();
  for (ThingsCaster c : lent.casters) {
    c.first += static_cast<decltype(c.first)>(own.size());
    casters_.push_back(c);
  }
  // One gun is before the eyes: this game's own, or the lender's in its place.
  if (lent.held_count > 0) {
    held_first_ = static_cast<uint32_t>(own.size()) + lent.held_first;
    held_count_ = lent.held_count;
  }
  touches_.insert(touches_.end(), lent.touches.begin(), lent.touches.end());
  return {placed_, lights_, casters_, touches_, {}, casts, kCastBatch, held_first_, held_count_};
}

// The beams and streaks of the frame, to the first wall or body each meets.
void RtcwThings::step_lines(const RtcwScene& scene) {
  lend_lines(scene);
  // Quake II's rail is thrown with its other shots' marks (rtcw_worn_fx.hpp), and in the modern
  // look Quake's lightning too.
  std::erase_if(lines_.asked, [&](const RtcwWornLineAsk& ask) {
    return (ask.look->line == RtcwWornLine::kRail || effects_.shared.arcs) &&
           rtcw_worn_end(scene.worn, *ask.look) != nullptr;
  });
  rtcw_lay_guest_lines(lines_, scene.guest_lines, scene.time_ms);
  if (effects_.shared.arcs)
    std::erase_if(lines_.strands,
                  [](const auto& s) { return gc::rtcw_guest(s.guest).game == "q1"; });
  step_rtcw_worn_lines(lines_, scene.bodies, scene.time_ms, dice_,
                       [this](const std::array<float, 3>& from, const std::array<float, 3>& to) {
                         constexpr float kPoint[3] = {0, 0, 0};
                         return tracer_
                             ->trace(from.data(), to.data(), kPoint, kPoint,
                                     gc::rtcw_mask_shot(release_ == gc::RtcwRelease::kSingle))
                             .fraction;
                       });
  air_.lines = lines_.ribbons;
  for (const RtcwTrailLight& l : lines_.lights) add_light(l.at, l.colour, l.reach);
}

// An item the eye rests on brightens.
void RtcwThings::light_items(const RtcwScene& scene, const RtcwGlowEye& eye) {
  item_light_.clear();
  const int32_t finds = rtcw_own_view().finds;
  for (const RtcwSceneModel& told : scene.models) {
    if (!told.item) continue;
    const bool seen = finds > 1 || (finds > 0 && rtcw_looks_at(eye, told.origin) &&
                                    in_sight(scene, eye.at, told.origin));
    item_light_[told.entity] = step_rtcw_find(item_fades_[told.entity], seen, scene.time_ms);
  }
}

void RtcwThings::place_model(const ThingsFrame& f, const RtcwWornModel& model,
                             const RtcwSceneModel& told, float least_light, int32_t material,
                             RtcwFadingColour colour, const g3::ModelLook* look,
                             const std::array<float, 3>& rise) {
  Size size = size_of(model.lod);
  size.meshes *= 2, size.vertices *= 2, size.indices *= 2;  // a view through a mirror has its own
  if (!fits(size)) return;
  g3::ModelOnFrame on;
  on.model = &model.lod;
  on.look = look != nullptr ? look : &model.look;
  on.frame = told.frame;
  on.before = told.before;
  on.back = told.back;
  std::copy_n(told.origin, 3, on.place.origin.begin());
  on.place.axis = told.axes;
  on.lit_at = on.place.origin;
  on.least_light = least_light;
  on.keeps_light = least_light >= kOwnLight;
  on.material = material;
  on.rise = rise;
  std::ranges::copy(colour, std::begin(on.colour));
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
  out->guest = was.told.guest;
  out->own = was.told.own;
  out->large = was.told.large;
  out->alight = was.told.alight > 0, out->for_good = was.told.fire_until_ms == 0;
  out->fire_from_ms = was.told.fire_from_ms, out->fire_until_ms = was.told.fire_until_ms;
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
  out->torn = fallen_.burst_now(entity);
  if (float at[3]; fallen_.middle(entity, &at))
    for (auto* to : {&out->origin, &out->torso, &out->head, &out->mouth}) std::copy_n(at, 3, *to);
  return true;
}

// A piece still alight, once more in each of the flames' two materials.
void RtcwThings::burn_piece(const ThingsFrame& f, const Model& model, const RtcwSceneModel& told,
                            const RtcwHits::Piece& piece, float strength) {
  for (const uint32_t flames : alight_)
    if (flames != g3::kNoMaterial)
      place_model(f, model, told, 0, static_cast<int32_t>(flames),
                  {255, 255, 255, static_cast<uint8_t>(255 * strength)}, nullptr, piece.rise);
}

void RtcwThings::hear_pieces(int32_t now) {
  for (const RtcwHits::Piece& p : hits_.pieces())
    if (const float strength = rtcw_piece_fire(p, now); strength > 0)
      air_.burning_pieces.push_back({.number = p.number,
                                     .at = {p.at[0], p.at[1], p.at[2]},
                                     .strength = strength,
                                     .flies = p.path.kind != g3::PathKind::still});
}

void RtcwThings::add_pieces(const ThingsFrame& f, int32_t now) {
  for (const RtcwHits::Piece& p : hits_.pieces()) {
    rtcw_piece_touches(p, now, touches_);
    if (p.guest != 0) {
      const RtcwWornModel* piece = worn_.guest_piece(p.guest, p.piece);
      if (piece == nullptr) continue;
      RtcwSceneModel lies;
      std::copy_n(p.at, 3, lies.origin);
      lies.axes = g3::figure_axes(p.turned);
      place_model(f, *piece, lies);
      continue;
    }
    const Figure& fig = figures_[static_cast<size_t>(p.look)];
    const Model* model = nullptr;
    if (p.model >= 0)
      model = &debris_[static_cast<size_t>(p.model)];
    else if (p.piece == kRtcwHatPiece)
      model = fig.hat ? &*fig.hat : nullptr;
    else if (const auto n = static_cast<size_t>(p.piece); n < fig.pieces.size())
      model = &piece_models_[static_cast<size_t>(fig.pieces[n])].second;
    if (model == nullptr || model->lod.levels.empty()) continue;
    RtcwSceneModel told;
    std::copy_n(p.at, 3, told.origin);
    told.axes = g3::figure_axes(p.turned);
    for (auto& axis : told.axes)
      for (float& c : axis) c *= p.size;
    const auto worn = brush_pictures_.find(p.wears);
    const bool wears = worn != brush_pictures_.end();
    if (const float strength = rtcw_piece_fire(p, now); strength > 0)
      burn_piece(f, *model, told, p, strength);
    const double left = rtcw_piece_left(p, now);
    if (left >= 1) {
      place_model(f, *model, told, 0, wears ? worn->second : -1);
      continue;
    }
    const auto thin = wears ? brush_fading_.find(p.wears) : brush_fading_.end();
    place_model(f, *model, told, 0, thin == brush_fading_.end() ? -1 : thin->second,
                rtcw_fading_colour(ge::detail::thin_shares(p.thins, left)), &model->fading);
  }
}

void RtcwThings::add_spirits(const ThingsFrame& f) {
  for (const RtcwSpirits::Shown& s : air_.spirits()) {
    const auto kind = static_cast<size_t>(s.kind);
    if (spirits_[kind].lod.levels.empty()) continue;
    RtcwSceneModel told;
    std::copy_n(s.at, 3, told.origin);
    told.axes = s.axes;
    // Skulls and ghosts wear the light of no place; a warrior's ghost stands in the level's.
    const float even = spirit_materials_[kind] < 0 ? 1 : kOwnLight;
    place_model(f, spirits_[kind], told, even, spirit_materials_[kind],
                {255, 255, 255, static_cast<uint8_t>(std::clamp(s.strength, 0.0f, 1.0f) * 255)});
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
void RtcwThings::trace_on(const ge::bsp::Map& map) {
  if (traced_ == &map) return;
  tracer_ = std::make_unique<ge::bsp::BrushTracer>(map);
  traced_ = &map;
}

void RtcwThings::step_shades(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye) {
  shades_.begin();
  RtcwShadeEye from;
  std::copy_n(eye.at, 3, from.at.begin());
  std::copy_n(eye.axes[0].begin(), 3, from.ahead.begin());
  for (const RtcwSceneFigure& told : scene.figures)
    if (told.own) from.looking = (told.flags & kLooking) != 0;
  for (size_t n = 0; n < standing_; ++n) {
    const RtcwSceneFigure& told = *posed_figures_[n].first;
    if (effects_.shadows != 0) shades_.wade(told.entity, std::to_array(told.origin));
    if (effects_.shadows != 1) continue;
    RtcwShadeBody body{.release = release_,
                       .girth = told.girth,
                       .dead = told.dead,
                       .looking = (told.flags & kLooking) != 0,
                       .own = told.own};
    std::copy_n(told.origin, 3, body.at.begin());
    static constexpr std::array<std::string_view, 3> kJoints{"tag_footleft", "tag_footright",
                                                             "tag_torso"};
    const std::vector<gc::RtcwJointAt> joints = gc::rtcw_figure_joints(
        figures_[static_cast<size_t>(told.look)].figure, stood_.at(told.entity).pose, kJoints);
    for (size_t k = 0; k < joints.size(); ++k) {
      if (!joints[k].has) continue;
      std::optional<RtcwShadeJoint>& to = k < 2 ? body.feet[k] : body.middle;
      to.emplace().axes = joints[k].axes;
      for (size_t i = 0; i < 3; ++i) to->at[i] = told.origin[i] + joints[k].at[i];
    }
    shades_.shade(body);
  }
  for (const RtcwSceneFigure* told : lying_) {
    float at[3];
    if (effects_.shadows != 1 || !fallen_.middle(told->entity, &at)) continue;
    RtcwShadeBody body{.release = release_, .girth = told->girth, .dead = true, .own = told->own};
    std::copy_n(at, 3, body.at.begin());
    shades_.shade(body);
  }
  shades_.lay(*tracer_, *f.map, from, scene.time_ms);
}

void RtcwThings::step_trails(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye) {
  const auto wet = [this](const float(&at)[3]) {
    return (tracer_->contents(at) & gc::kRtcwMaskWater) != 0;
  };
  rtcw_own_flights(scene.flights, scene.worn, effects_.shared, &flights_);
  step_rtcw_trails(air_.trails, flights_, scene.time_ms, dice_, wet);
  for (RtcwWispBody& body : wisp_bodies_) {
    if (!body.mouth) continue;
    float at[3];
    std::ranges::copy(*body.mouth, at);
    if (wet(at)) body.mouth.reset();
  }
  step_rtcw_wisps(wisps_, wisp_bodies_, air_.trails, scene.time_ms, dice_);
  sort_hits(scene);
  hits_.step(
      scene, struck_, *f.map, *tracer_, muzzles_,
      [this](int32_t entity, RtcwHitBody* out) { return body_of(entity, out); }, air_.trails, dice_,
      eye);
  hits_.spend(shooters_, *tracer_, air_.trails, scene.time_ms, dice_);
  constexpr int32_t kForgotten = 500;
  std::erase_if(stood_, [&](const auto& kept) {
    return scene.time_ms < kept.second.at_ms || scene.time_ms - kept.second.at_ms > kForgotten;
  });
  for (const RtcwTrailLight& l : air_.trails.lights) add_light(l.at, l.colour, l.reach);
  for (const RtcwSceneLamp& l : scene.lamps) add_light(l.origin, l.colour, l.reach);
}

// Whom lightning may strike, and the dead, whom it still lights.
std::vector<RtcwBoltTarget> RtcwThings::targets(const RtcwScene& scene) const {
  std::vector<RtcwBoltTarget> out;
  for (const RtcwSceneFigure& f : scene.figures) {
    RtcwBoltTarget& t = out.emplace_back(
        RtcwBoltTarget{.entity = f.entity, .team = f.team, .viewer = f.own, .dead = f.dead});
    std::copy_n(f.origin, 3, t.at.begin());
  }
  return out;
}

// The fire and lightning a body throws from its gun, or breathes from its mouth, or has on it.
void RtcwThings::hold_fire(const RtcwSceneFigure& told, const Figure& fig,
                           const gc::RtcwFigurePose& pose, const RtcwSceneHeld* held) {
  if (told.alight > 0) {
    RtcwBurning& body =
        air_.burning.emplace_back(RtcwBurning{.entity = told.entity,
                                              .upright = std::fabs(motions_[told.entity].rise[2]),
                                              .viewer = told.own});
    std::copy_n(told.origin, 3, body.at.begin());
  }
  if (told.dead) return;
  const g3::FigureAxes looks = g3::figure_axes(told.angles);
  RtcwNozzle n{.entity = told.entity, .way = looks[0], .facing = looks[0]};
  if (held != nullptr && held->burns) {
    n.burns = (told.flags & kFiring) != 0;
    std::ranges::copy(muzzles_.back().at, n.at.begin());
    air_.nozzles.push_back(n);
  }
  RtcwBoltSource bolts{.entity = told.entity, .angles = {}, .team = told.team};
  std::copy_n(told.origin, 3, bolts.body.begin());
  if (held != nullptr && held->bolts && (told.flags & kFiring) != 0) {
    std::ranges::copy(muzzles_.back().at, bolts.at.begin());
    std::copy_n(told.angles, 3, bolts.angles.begin());
    if (told.character == static_cast<int32_t>(gc::RtcwCastCharacter::kSuperSoldier))
      bolts.reach = kRtcwGiantsBoltReach;
    air_.sources.push_back(bolts);
  }
  if (told.character == static_cast<int32_t>(gc::RtcwCastCharacter::kLoper)) {
    constexpr std::array<std::string_view, 1> kSpinner{"tag_spinner"};
    const gc::RtcwJointAt hub = gc::rtcw_figure_joints(fig.figure, pose, kSpinner)[0];
    bolts.kind = RtcwBoltKind::kLoper;
    for (size_t i = 0; i < 3; ++i) bolts.at[i] = told.origin[i] + (hub.has ? hub.at[i] : 0);
    bolts.strikes = (told.flags & kLoperStrikes) != 0;
    bolts.charged = (told.flags & kLoperCharged) != 0;
    bolts.stands = told.stands;
    air_.sources.push_back(bolts);
  }
  if (told.fire <= 0) return;
  constexpr std::array<std::string_view, 1> kMouth{"tag_mouth"};
  const gc::RtcwJointAt lips = gc::rtcw_figure_joints(fig.figure, pose, kMouth)[0];
  if (!lips.has) return;
  for (size_t i = 0; i < 3; ++i) n.at[i] = told.origin[i] + lips.at[i];
  n.burns = told.burning;
  n.force = told.fire;
  air_.nozzles.push_back(n);
}

// What the viewer's own gun does to the world: its case, its light, its smoke, fire and lightning
// leave the gun as it stands before the eye.
void RtcwThings::own_hand(const ThingsFrame& f, const RtcwScene& scene) {
  constexpr int32_t kJustNow = 200;
  const RtcwHeldTold& told = scene.hand;
  const auto self = std::ranges::find_if(scene.figures, [](const auto& who) { return who.own; });
  const RtcwWornThing* worn = self == scene.figures.end() ? nullptr : worn_of(*self);
  // The shared fire and smoke, about its own flash.
  // One of ours is the window's own hand's to draw (rtcw_own_gun.hpp), with its flash and its
  // cases: here is only what this game's rules send from its muzzle.
  const bool ours = self != scene.figures.end() && worn == nullptr && own_.armed() &&
                    rtcw_own_held(release_, self->weapon) >= 0;
  const RtcwShared& shared = effects_.shared;
  const bool arcs = worn != nullptr && shared.arcs && worn->look->line == RtcwWornLine::kBeam;
  const int32_t fire = worn == nullptr ? told.weapon : rtcw_worn_fire(*worn->look);
  const bool burns = worn != nullptr ? fire >= 0 && (shared.lent_fires || arcs)
                                     : !ours && shared.muzzles && rtcw_shared_muzzle(fire);
  RtcwHeldTold stepped = told;
  const bool lent = worn != nullptr && lender_.hold(told, *worn->look, scene.time_ms);
  stepped.shown = told.shown && !ours && !lent;
  const bool drawn = hand_.step(stepped, f, scene.time_ms, worn, burns) ||
                     (ours && told.shown && f.fx != nullptr && f.fx->hand_tip_drawn);
  if (self == scene.figures.end() || self->dead || told.weapon <= 0 || self->weapon <= 0 ||
      static_cast<size_t>(self->weapon) >= weapons_.size())
    return;
  // The figure's weapon is by the release's own number, as `weapons_` are; the hand's is not.
  const RtcwSceneHeld& gun =
      worn != nullptr ? worn->fires : weapons_[static_cast<size_t>(self->weapon)];
  const float angles[3] = {f.eye->pitch, f.eye->yaw, f.eye->roll};
  ge::morph::TagPose muzzle = hand_.pose().muzzle;
  if (ours && drawn) {
    muzzle.origin = {f.fx->hand_tip.x, f.fx->hand_tip.y, f.fx->hand_tip.z};
    muzzle.axis = g3::figure_axes(angles);
  }
  const int32_t since = told.shot_at_ms > 0 ? scene.time_ms - told.shot_at_ms : -1;
  const bool mounted = (self->flags & kMounted) != 0;
  if (since >= 0 && since < kJustNow &&
      std::exchange(own_shot_, told.shot_at_ms) != told.shot_at_ms &&
      ((drawn && !ours) || mounted)) {
    RtcwShooter from{.throws = mounted ? RtcwSpent::kCase : gun.spent, .mounted = mounted};
    std::copy_n(self->origin, 3, from.at);
    std::copy_n(self->angles, 3, from.angles);
    if (drawn) std::ranges::copy(hand_.pose().brass.origin, from.breech.emplace().begin());
    if (from.throws != RtcwSpent::kNone) shooters_.push_back(from);
  }
  if (worn != nullptr) {
    RtcwWornLineAsk& line = ask_line(*self, *worn, f.eye->eye, angles);
    if (drawn) std::ranges::copy(muzzle.origin, line.muzzle.begin());
    line.firing = told.firing;
    line.shot_ms = since < 0 ? -1 : told.shot_at_ms;
  }
  const bool flashes =
      told.firing && (gun.steady || !ours) && (gun.steady || (since >= 0 && since < kFlashMs));
  if (lent && flashes) {  // its muzzle is the lender's to place: about where a gun is held
    constexpr float kAhead = 30, kUnder = 6;
    const ge::shooter::Vec3f ahead = ge::shooter::angle_vectors({angles[0], angles[1], 0}).forward;
    const float at[3] = {f.eye->eye[0] + ahead.x * kAhead, f.eye->eye[1] + ahead.y * kAhead,
                         f.eye->eye[2] + ahead.z * kAhead - kUnder};
    add_light(at, gun.light, gun.reach + static_cast<float>(ge::core::int_in(dice_, 0, 31)));
  }
  if (!drawn) return;
  own_muzzle_.end_drawn = true;  // of any weapon: a grapple's cable leaves there
  std::ranges::copy(muzzle.origin, std::begin(own_muzzle_.end));
  if (burns) {
    own_muzzle_.held = true;
    own_muzzle_.weapon = fire;
    own_muzzle_.shot = told.shot_at_ms;
    own_muzzle_.fired_ms = since;
    std::ranges::copy(muzzle.origin, std::begin(own_muzzle_.at));
    std::ranges::copy(muzzle.axis[0], std::begin(own_muzzle_.dir));
    std::ranges::copy(muzzle.axis[2], std::begin(own_muzzle_.up));
  }
  std::array<float, 3> at{};
  std::ranges::copy(muzzle.origin, at.begin());
  std::erase_if(muzzles_, [&](const RtcwMuzzle& m) { return m.entity == self->entity; });
  RtcwMuzzle& mouth = muzzles_.emplace_back(RtcwMuzzle{.entity = self->entity});
  std::ranges::copy(at, std::begin(mouth.at));
  wisp_bodies_.push_back({.entity = self->entity,
                          .barrel = gun.barrel,
                          .muzzle = at,
                          .shot_ms = since < 0 ? -1 : told.shot_at_ms,
                          .hot_ms = motions_[self->entity].hot_ms});
  if (flashes)
    add_light(mouth.at, gun.light, gun.reach + static_cast<float>(ge::core::int_in(dice_, 0, 31)));
  const g3::FigureAxes looks = g3::figure_axes(angles);
  if (gun.burns && (told.firing || !ours))  // ours has a wick with a small flame of its own
    air_.nozzles.push_back({.entity = self->entity,
                            .burns = told.firing,
                            .at = at,
                            .way = told.firing ? looks[0] : muzzle.axis[0],
                            .facing = looks[0]});
  if (gun.bolts && told.firing) {
    RtcwBoltSource bolts{.entity = self->entity, .at = at, .angles = {}, .team = self->team};
    std::copy_n(self->origin, 3, bolts.body.begin());
    std::copy_n(angles, 3, bolts.angles.begin());
    air_.sources.push_back(bolts);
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

// A match's mounted gun flames at its mouth as whoever is at it fires.
void RtcwThings::flash_mounted(const RtcwScene& scene, const RtcwSceneModel& gun) {
  const auto who = std::ranges::find(scene.figures, gun.gunner, &RtcwSceneFigure::entity);
  if (who == scene.figures.end() || (who->flags & kMounted) == 0) return;
  const auto motion = motions_.find(gun.gunner);
  int32_t shot_ms = motion != motions_.end() ? motion->second.shot_ms : -1;
  if (who->own && scene.hand.shot_at_ms > 0) shot_ms = scene.hand.shot_at_ms;
  if (shot_ms < 0 || scene.time_ms < shot_ms || scene.time_ms - shot_ms >= kFlashMs) return;
  constexpr float kMouth = 40;
  RtcwSceneModel& flame =
      in_hand_.emplace_back(&debris_[kRtcwMortarFlash], RtcwSceneModel{}).second;
  flame.axes = g3::figure_axes(who->angles);
  for (size_t i = 0; i < 3; ++i) flame.origin[i] = gun.origin[i] + kMouth * flame.axes[0][i];
}

// What the frame's models have about them: a treasure's glow, steam, a plane's propeller and guns.
void RtcwThings::step_models(const RtcwScene& scene) {
  for (const RtcwSceneFume& fume : scene.fumes) {
    RtcwWispBody& body = wisp_bodies_.emplace_back(RtcwWispBody{.entity = fume.entity});
    auto& spot = fume.black ? body.charred : body.broken;
    std::ranges::copy(fume.origin, spot.emplace().begin());
  }
  for (const RtcwSceneModel& told : scene.models) {
    const auto at = models_.find(told.model);
    if (at == models_.end()) continue;
    if (told.treasure) find_glow(at->second, told);
    if (told.steams) {
      std::array<float, 3> spot{};
      std::ranges::copy(told.origin, spot.begin());
      wisp_bodies_.emplace_back(RtcwWispBody{.entity = told.entity}).steam = spot;
    }
    if (told.gunner >= 0) flash_mounted(scene, told);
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

void RtcwThings::add_glows(const RtcwGlowEye& eye, const RtcwScene& scene, bool classic) {
  struct Asked {
    const RtcwThings& things;
    const RtcwScene& scene;
  };
  const Asked asked{*this, scene};
  const RtcwSight sight{.ctx = &asked,
                        .clear = [](const void* ctx, const float(&from)[3], const float(&to)[3]) {
                          const auto& a = *static_cast<const Asked*>(ctx);
                          return a.things.in_sight(a.scene, from, to);
                        }};
  glows_.lamps(scene, eye, effects_, classic, sight);
  glows_.beams(beams_.glares(), scene.time_ms, eye, sight);
  // A treasure is looked at where it lies, not where its glow hangs.
  find_glows_.clear();
  for (const Find& find : finds_)
    find_glows_.emplace_back(rtcw_lamp_glow(find.glow)).hidden =
        !rtcw_looks_at(eye, find.at) || !in_sight(scene, eye.at, find.at);
  glows_.finds(find_glows_, scene.time_ms, eye);
  glows_.add(list_, eye, glow_material_, beams_.glare_material());
}

// The searchlights: their lamps stand with the other models, a head on a foot.
void RtcwThings::step_beams(const ThingsFrame& f, const RtcwScene& scene, const RtcwGlowEye& eye) {
  beams_.step(scene, *f.map, *tracer_, eye);
  for (const RtcwTrailLight& l : beams_.lights()) add_light(l.at, l.colour, l.reach);
  for (const RtcwBeamsDrawn::Lamp& lamp : beams_.lamps())
    for (const bool foot : {false, true}) {
      const Model& model = foot ? lamp_foot_ : lamp.broken ? lamp_wreck_ : lamp_head_;
      if (model.lod.levels.empty()) continue;
      RtcwSceneModel& part = in_hand_.emplace_back(&model, RtcwSceneModel{}).second;
      std::ranges::copy(lamp.origin, std::begin(part.origin));
      part.casts = true;
      part.axes = foot ? lamp.foot : lamp.head;
    }
}

// A recording was sought: clips begun, bodies fallen and smoke and pieces in the air belong to the
// moment left. A jump of a few seconds forward looks to each of them like time that merely passed.
void RtcwThings::forget() {
  motions_.clear();
  laid_.clear();
  worn_clocks_.clear();
  stood_.clear();
  paces_ = {};
  fallen_.forget();
  hits_.forget();
  air_.trails = {};
  wisps_ = {};
}

ThingsDrawn RtcwThings::frame(const ThingsFrame& f) {
  list_.clear();
  casters_.clear();
  touches_.clear();
  used_ = {};
  stood_in_ = false;
  const auto* scene = f.fx != nullptr ? dynamic_cast<const RtcwScene*>(f.fx->scene) : nullptr;
  if (scene == nullptr || f.map == nullptr || f.look == nullptr || f.eye == nullptr) return {};
  list_.fogs = f.map->fogs;
  eyes_.eye = ba::eye_of(*f.eye);
  eyes_.fov_y = f.eye->fov_y;
  eyes_.through = f.through;
  lights_.clear();
  lender_.begin(*scene);
  muzzles_.clear();
  shooters_.clear();
  in_hand_.clear();
  guests_.clear();
  air_.begin();
  finds_.clear();
  wisp_bodies_.clear();
  night_ = scene->night;
  wears_ = scene->worn;
  stands_in_ = f.picture != nullptr ? worn_.figure(f.picture->all_figures) : nullptr;
  standing_ = 0;
  lying_.clear();
  now_ms_ = scene->time_ms;
  if (std::exchange(jumps_, f.fx->jumps) != f.fx->jumps) forget();
  breath_ = scene->breath;
  const bool classic = f.classic || f.picture == nullptr || f.picture->classic;
  own_muzzle_ = {};
  // Kept with the settings too: what is told to the shared effects asks for it there.
  rtcw_effects().blood = f.picture == nullptr || f.picture->q3fx.blood;
  effects_ = rtcw_effects();
  effects_.shared = rtcw_shared_fx(f.picture, classic, scene->worn != nullptr);
  // Where the lights throw a figure's own shadow the soft one is left out: his ripples stay.
  if (effects_.shadows == 1 && !classic && gc::look::figures_cast(*f.picture)) effects_.shadows = 3;
  hits_.set(effects_);
  trace_on(*f.map);
  fallen_.begin(f, *scene, *tracer_);
  // A look that joined after the level was read is asked for at once: whoever has it is not drawn
  // until it is read, so waiting until they are met would leave their place empty.
  for (size_t row = 1; row < static_cast<size_t>(scene->looks); ++row)
    stood_in_ = stood_in_ || row >= looks_.size() || looks_[row].empty() || replaced(*scene, row);
  std::vector<RtcwMoved::Near> faces;
  for (const RtcwSceneFigure& told : scene->figures) {
    if (told.moved == nullptr || ge::face::still(told.moved->face)) continue;
    const RtcwGlowEye eye = rtcw_glow_eye(*f.eye);
    float away = 0;
    for (size_t a = 0; a < 3; ++a)
      away += (told.origin[a] - eye.at[a]) * (told.origin[a] - eye.at[a]);
    faces.push_back({away, told.entity});
  }
  moved_.begin(std::move(faces));
  for (const RtcwSceneFigure& told : scene->figures)
    if (told.look <= 0 || !replaced(*scene, static_cast<size_t>(told.look)))
      pose_figure(told, scene->time_ms);
  own_hand(f, *scene);
  step_models(*scene);
  step_lines(*scene);
  const RtcwGlowEye eye = rtcw_glow_eye(*f.eye);
  step_shades(f, *scene, eye);
  step_trails(f, *scene, eye);
  step_beams(f, *scene, eye);
  light_items(*scene, eye);
  hear_pieces(scene->time_ms);
  air_.step(*scene, *tracer_, targets(*scene), eye, classic, dice_);
  for (const RtcwTrailLight& l : air_.lights()) add_light(l.at, l.colour, l.reach, l.times);
  for (const RtcwSpirits::Gloom& g : air_.glooms()) {
    if (lights_.size() >= ba::kMostMovingLights) break;
    ba::MovingLight& dark = lights_.emplace_back();
    std::copy_n(g.at, 3, dark.origin);
    dark.radius = g.reach;
    std::fill_n(dark.colour, 3, g.depth);
    dark.darkens = true;
  }
  for (const RtcwBolts::Scorch& s : air_.scorches()) {
    RtcwMarkAsked mark{.kind = RtcwMarkKind::kShock, .half = 4};
    std::ranges::copy(s.at, std::begin(mark.at));
    std::ranges::copy(s.way, std::begin(mark.way));
    mark.turn = static_cast<float>(ge::core::range(dice_, 0, 360));
    hits_.press(mark, *f.map, scene->time_ms);
  }
  left_.step(*f.fx, static_cast<int>(names_.size()), scene->time_ms, eye, classic);
  for (const ba::MovingLight& l : left_.lights()) add_light(l.origin, l.colour, l.radius, 1);
  // Its lights light this game's things too, so what it draws is told apart first.
  lent_models_.clear();
  for (const RtcwSceneModel& told : scene->models)
    if (told.guest_shot == 0 && lender_.take(told)) lent_models_.insert(told.entity);
  const ThingsDrawn& lent = lender_.draw(f, scene->time_ms);
  const ThingsMuzzle muzzle = lender_.muzzle();
  if (muzzle.end_drawn) {
    own_muzzle_.end_drawn = true;
    std::copy_n(muzzle.end, 3, own_muzzle_.end);
  }
  if (muzzle.held && !classic) {
    // The same place, its fire by this game's list of them.
    const ThingsMuzzle ends = own_muzzle_;
    own_muzzle_ = muzzle;
    own_muzzle_.end_drawn = ends.end_drawn;
    std::copy_n(ends.end, 3, own_muzzle_.end);
    own_muzzle_.weapon = 0;
    for (const RtcwSceneFigure& who : scene->figures)
      if (const RtcwWornThing* worn = who.own ? worn_of(who) : nullptr; worn != nullptr)
        own_muzzle_.weapon =
            std::max(0, rtcw_worn_fire(*worn->look, rtcw_worn_lent_fire(*worn->look).fire));
  }
  for (const ba::MovingLight& l : lent.lights)
    if (lights_.size() < ba::kMostMovingLights) lights_.push_back(l);
  list_.lights = lights_;
  const bool casts = effects_.shadows == 2;
  list_.casts = casts;
  for (size_t i = 0; i < standing_; ++i)
    add_figure(f, *posed_figures_[i].first, posed_figures_[i].second);
  add_guests(f, *scene);
  add_fallen(f, *scene);
  for (const RtcwSceneModel& told : scene->models) {
    list_.casts = casts && told.casts;
    if (lent_models_.contains(told.entity) && (told.worn != 0 || told.item)) continue;
    const size_t first = list_.size();
    if (effects_.scenery || !told.scenery) add_model(f, told);
    const RtcwWornThing* sent = told.worn != 0 ? worn_.find(wears_, told.worn) : nullptr;
    rtcw_thing_touches(told, sent != nullptr && sent->look->glows, thickness(told, first),
                       touches_);
  }
  for (const auto& [model, where] : in_hand_) {
    list_.casts = casts && where.casts;
    place_model(f, *model, where);
  }
  list_.casts = false;
  for (const RtcwWornPiece& p : lines_.pieces) {
    RtcwSceneModel where;
    std::ranges::copy(p.at, std::begin(where.origin));
    where.axes = p.axes;
    if (p.strand != 0) {
      const bool lightning = gc::rtcw_guest(p.strand).game == "q1";  // a tongue is lit as a body is
      if (const RtcwWornModel* strand = worn_.guest_strand(p.strand); strand != nullptr)
        place_model(f, *strand, where, lightning ? kOwnLight : 0);
      continue;
    }
    const auto of = std::ranges::find(worn_.all(), p.look, &RtcwWornThing::look);
    if (of == worn_.all().end()) continue;
    place_model(f, of->piece, where, kOwnLight);
  }
  for (const RtcwLeftModel& m : left_.standing())
    place_model(f, *m.model, m.at, 1, m.model->look.rows[0][0], m.colour);
  list_.casts = casts;
  add_pieces(f, scene->time_ms);
  list_.casts = false;
  add_spirits(f);
  held_first_ = static_cast<uint32_t>(list_.size());
  hand_.add(scene->hand, f, list_);
  held_count_ = static_cast<uint32_t>(list_.size()) - held_first_;
  hits_.add_marks(list_, scene->time_ms);
  shades_.add(list_);
  beams_.add_discs(list_);
  air_.add(list_, eye, scene->time_ms, effects_);
  left_.add(list_, eye);
  hits_.add_flying(list_, eye, scene->time_ms);
  beams_.add(list_, eye);
  signs_.add(list_, *scene, eye);
  add_glows(eye, *scene, classic);
  if (motions_.size() > size_t{4} * kFigures)
    std::erase_if(motions_, [&](const auto& kept) {
      return scene->time_ms - kept.second.seen_ms > 10000 || kept.second.seen_ms > scene->time_ms;
    });
  if (laid_.size() > size_t{4} * kFigures)
    std::erase_if(laid_, [&](const auto& kept) { return !motions_.contains(kept.first); });
  if (worn_clocks_.size() > size_t{4} * kFigures)
    std::erase_if(worn_clocks_, [&](const auto& kept) { return !motions_.contains(kept.first); });
  return joined(lent, casts);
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
