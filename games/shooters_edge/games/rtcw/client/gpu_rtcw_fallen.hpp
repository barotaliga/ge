// WHO DIES IN A RETURN TO CASTLE WOLFENSTEIN LEVEL FALLS AS A BODY (v_ragdoll): a player or a
// character of the campaign, on the shared bones and flesh (client/figures/fallen.hpp). Off, or in
// the classic picture, its death clips and its thrown pieces are the game's own.
//
//   fallen.read(r, &materials);                     // with the world
//   fallen.add(row, name, figure);                  // each figure it may show
//   fallen.begin(f, scene, tracer);                 // each frame: struck, burst, stepped on
//   if (fallen.meet(told, figure, pose)) ...        // each body met: true, it lies as `draw` shows
//   fallen.draw({f, list, eyes, room, own, night}, overs);
//
// - **What a body is made of**: everything the figure wears but its weapon: a body, a head, its
//   belt, its pack and its hat (left out while the hat is off), a giant's plates as they are when
//   he is first seen with that damage. Its bones are found once a figure, off the frame, from how
//   its clips bend it (`rtcw_corpse_marks` for those not built like a person).
// - **Who falls**: one seen alive within the last half second. The dead a level starts with, and
//   those met later, lie as the game has them.
// - **How**: from the pose and at the speed it had, struck by the round or the blast that killed it
//   and by every one after. A round's way is from whoever fired it.
// - **Burst**: where the game blows a body apart, ours comes apart at its joints, its limbs still
//   its own, and the game's pieces are not thrown (`burst_now`).
// - **Up again**: a player a medic brings back, or a zombie, gets up from where the body lay
//   (`ease_up`, rtcw_getting_up.hpp), which is gone; one who comes back elsewhere leaves it, and
//   the corpse the game leaves for him is that body.
// - **A death a film tells** (`RtcwSceneFigure::death`): in a film's own scene only those fall, as
//   they are told and whatever v_ragdoll says; the body waits for its bones and is the same at
//   every showing.
// - **Drawn** by the drawer every such game shares (client/figures/fallen_meshes.hpp), under this
// game's
//   numbers.
//
// ge:summary Return to Castle Wolfenstein's dead as jointed bodies: met, struck, burst and drawn
// ge:keywords rtcw return-to-castle-wolfenstein ragdoll fallen v_ragdoll corpse gib revive medic
// ge:keywords burst killing-blow stump rtcw_fallen
// ge:skill render shooter assets
// ge:test tests/rtcw_looks_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/figures/fallen.hpp"
#include "shooters_edge/client/figures/fallen_meshes.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_getting_up.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::client {

// A posed part's material by its name.
using RtcwMaterialRows = std::map<std::string, uint32_t, std::less<>>;

// Every figure's bones asked for so far, waited for (a lab, a test): the names of those that have
// none, who keep the game's own death.
std::vector<std::string> wait_rtcw_makeups();

// What is drawn over each who lies, by entity: flames, or lightning.
using RtcwOvers = std::unordered_map<int32_t, std::vector<FallenOver>>;

class RtcwFallen {
 public:
  RtcwFallen();
  void read(const ThingsRead& r, const RtcwMaterialRows* materials);
  // The bones of the book's figure `row`, named "model/skin/head", worked out from now on;
  // `figure` and `armour` outlive this.
  void add(int32_t row, std::string_view name, const ge::classic::RtcwFigure& figure,
           const ge::classic::RtcwArmour* armour);
  // The most the bodies add to a frame, `figure` being the largest figure's.
  static ge::bsp::app::MeshRoom room(const ge::bsp::app::MeshRoom& figure);

  void begin(const ThingsFrame& f, const RtcwScene& scene, ge::bsp::BrushTracer& tracer);
  bool on() const { return on_; }
  // Every body, and how each of the living last stood, let go: the clock jumped.
  void forget();
  // True: `told` lies as a body, which `draw` shows.
  bool meet(const RtcwSceneFigure& told, const ge::classic::RtcwFigurePose& pose);
  // `posed`, one `meet` did not take: moved out of the body it is getting up from.
  void ease_up(const RtcwSceneFigure& told, bool bare, ge::classic::RtcwPosedFigure& posed);
  // `told`, dead as a film tells it, standing in `pose` when it died: true, it lies as a body.
  bool meet_told(const RtcwSceneFigure& told, const ge::classic::RtcwFigurePose& pose);
  // The bones of the book's figure `row` with its plates so damaged, waited for, so that a film is
  // the same at every showing; null: it has none.
  std::shared_ptr<const Makeup> bones_of(int32_t row, int32_t damage);
  // Whether `entity`'s body came apart just now, so nothing more is thrown for it.
  bool burst_now(int32_t entity) const { return burst_.contains(entity); }
  // The middle of `entity`'s body, map units; false: it has none.
  bool middle(int32_t entity, float (*at)[3]) const;

  struct Frame {
    const ThingsFrame& f;
    ge::gen3::MeshList& list;
    const ge::gen3::FrameEyes& eyes;
    const ge::bsp::app::MeshRoom& figure;  // as `room` was asked with
    int32_t own = -1;                      // the viewer's entity, seen only in mirrors
    bool night = false;                    // through the night scope
  };
  // Every body a view may see.
  void draw(const Frame& at, const RtcwOvers& overs);
  std::span<const FallenMeshes::Drawn> drawn() const { return meshes_.drawn(); }
  const FallenBodies& bodies() const { return bodies_; }

 private:
  // A figure with the damage its plates show; its hat is one of its parts.
  struct Look {
    int32_t row = 0, damage = 0;
    const ge::classic::RtcwFigure* figure = nullptr;
    const ge::classic::RtcwArmour* armour = nullptr;
    struct Part {
      bool hat = false;
      uint32_t vertices = 0;
    };
    std::vector<Part> parts = {};
    FallenLookMeshes mesh = {};
    std::vector<uint8_t> hatless = {};  // FallenDress::left_out with its hat off
    MakeupLater makeup = {};
  };
  struct Stand {
    ge::classic::RtcwFigurePose pose;
    std::array<float, 3> at{};
    double t = -1;
  };
  struct Living {
    uint32_t look = 0;
    bool bare = false;
    std::array<Stand, 3> stood = {};  // now, and two of a while before
  };

  uint32_t look_of(int32_t row, int32_t damage);
  bool points(const Look& look, const Stand& stand, std::vector<ge::core::Vec3>& out);
  void take_blows(const RtcwScene& scene);
  void burst(int32_t entity);
  int32_t lay(int32_t entity, const Living& living);
  void get_up(int32_t entity, const Fallen& b);

  bool on_ = false, told_ = false;  // `told_`: a film's own scene, whose dead alone fall
  double t_ = 0;
  double eye_[3] = {0, 0, 0};
  const RtcwMaterialRows* materials_ = nullptr;
  std::vector<std::string> names_;                             // by the book's row
  std::vector<Look> looks_;                                    // [0] none
  std::map<std::pair<int32_t, int32_t>, uint32_t> look_rows_;  // by row and damage
  const ge::bsp::Map* map_ = nullptr;
  FallenBodies bodies_;
  FallenMeshes meshes_;
  FallenWorld world_;
  std::vector<BodyBlow> blows_;
  std::unordered_map<int32_t, int32_t> heard_;    // by who told of a hit: the turn last told
  std::unordered_map<int32_t, Living> living_;    // by entity
  std::unordered_map<int32_t, RtcwRise> rising_;  // by entity
  std::unordered_set<int32_t> burst_;
  // Scratch.
  ge::classic::RtcwPosedFigure posed_;
  std::vector<ge::core::Vec3> now_, before_;
  FallenPose pose_;
};

}  // namespace shooters_edge::client
