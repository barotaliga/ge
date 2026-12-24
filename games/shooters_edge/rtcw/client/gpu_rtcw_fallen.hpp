// WHO DIES IN A RETURN TO CASTLE WOLFENSTEIN LEVEL FALLS AS A BODY (v_ragdoll): a player or a
// character of the campaign, on the shared bones and flesh (client/fallen.hpp). Off, or in the
// classic picture, its death clips and its thrown pieces are the game's own.
//
//   fallen.read(r, &materials);                     // with the world
//   fallen.add(row, name, figure);                  // each figure it may show
//   fallen.begin(f, scene, tracer);                 // each frame: struck, burst, stepped on
//   if (fallen.meet(told, figure, pose)) ...        // each body met: true, it lies as `draw` shows
//   fallen.draw(f, list, ...);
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
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "brush/app/grid_light.hpp"
#include "gen3/app/model_meshes.hpp"
#include "shooters_edge/client/fallen.hpp"
#include "shooters_edge/client/fallen_shape.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/rtcw/client/rtcw_getting_up.hpp"
#include "shooters_edge/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/rtcw/defs/rtcw_figure_pose.hpp"

namespace shooters_edge::client {

// A posed part's material by its name.
using RtcwMaterialRows = std::map<std::string, uint32_t, std::less<>>;

// Every figure's bones asked for so far, waited for (a lab, a test): the names of those that have
// none, who keep the game's own death.
std::vector<std::string> wait_rtcw_makeups();

// Another material over a body that lies: flames, or lightning.
struct RtcwFallenSkin {
  int32_t entity = 0;
  uint32_t material = 0;
  std::array<uint8_t, 4> colour{};
  std::array<float, 3> rise{0, 0, 1};
};

class RtcwFallen {
 public:
  void read(const ThingsRead& r, const RtcwMaterialRows* materials);
  // The bones of the book's figure `row`, named "model/skin/head", worked out from now on;
  // `figure` and `armour` outlive this.
  void add(int32_t row, std::string_view name, const ge::classic::RtcwFigure& figure,
           const ge::classic::RtcwArmour* armour);
  // The most the bodies add to a frame, `figure` being the largest figure's.
  static ge::brush::app::MeshRoom room(const ge::brush::app::MeshRoom& figure);

  void begin(const ThingsFrame& f, const RtcwScene& scene, ge::brush::BrushTracer& tracer);
  bool on() const { return on_; }
  // True: `told` lies as a body, which `draw` shows.
  bool meet(const RtcwSceneFigure& told, const ge::classic::RtcwFigurePose& pose);
  // `posed`, one `meet` did not take: moved out of the body it is getting up from.
  void ease_up(const RtcwSceneFigure& told, bool bare, ge::classic::RtcwPosedFigure& posed);
  // Whether `entity`'s body came apart just now, so nothing more is thrown for it.
  bool burst_now(int32_t entity) const { return burst_.contains(entity); }
  // The middle of `entity`'s body, map units; false: it has none.
  bool middle(int32_t entity, float (*at)[3]) const;

  struct Drawn {
    uint32_t first = 0, count = 0;  // its meshes in the list
    int32_t entity = -1;            // whose; -1: nobody's any more
  };
  // Every body a view may see. `own`: the viewer's entity, seen only in mirrors; `night`: through
  // the night scope.
  void draw(const ThingsFrame& f, ge::gen3::MeshList& list, const ge::gen3::FrameEyes& eyes,
            const ge::brush::app::MeshRoom& most, int32_t own, bool night,
            std::span<const RtcwFallenSkin> skins);
  std::span<const Drawn> drawn() const { return drawn_; }
  const FallenBodies& bodies() const { return bodies_; }

 private:
  // A figure with the damage its plates show; its hat is one of its surfaces.
  struct Look {
    int32_t row = 0, damage = 0;
    const ge::classic::RtcwFigure* figure = nullptr;
    const ge::classic::RtcwArmour* armour = nullptr;
    struct Surface {
      std::string material;
      bool hat = false;
      uint32_t vertices = 0;
    };
    std::vector<Surface> surfaces = {};
    std::vector<uint16_t> surface_of = {};  // each triangle's
    std::vector<float> st = {};             // two a vertex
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
  struct Mesh {
    uint32_t material = 0, first_vertex = 0, vertices = 0, first_index = 0, indices = 0;
  };
  struct Kept {
    FallenShape shape;
    uint32_t moved = 0;
    std::vector<Mesh> meshes;
    std::vector<uint32_t> of;  // the skin's vertices drawn, by the shape's; the stumps' follow
    std::vector<ge::brush::app::SceneVertex> vertices;
    std::vector<uint32_t> indices;
  };

  uint32_t look_of(int32_t row, int32_t damage);
  bool points(const Look& look, const Stand& stand, std::vector<ge::core::Vec3>& out);
  void take_blows(const RtcwScene& scene);
  void burst(int32_t entity);
  int32_t lay(int32_t entity, const Living& living);
  void get_up(int32_t entity, const Fallen& b);
  void build(const Fallen& b, Kept& k) const;
  void place(const Fallen& b, Kept& k);

  bool on_ = false;
  double t_ = 0;
  double eye_[3] = {0, 0, 0};
  uint32_t flesh_ = 0;  // the material of what is inside
  const RtcwMaterialRows* materials_ = nullptr;
  std::vector<std::string> names_;                             // by the book's row
  std::vector<Look> looks_;                                    // [0] none
  std::map<std::pair<int32_t, int32_t>, uint32_t> look_rows_;  // by row and damage
  const ge::brush::Map* map_ = nullptr;
  FallenBodies bodies_;
  FallenWorld world_;
  std::vector<BodyBlow> blows_;
  std::unordered_map<int32_t, int32_t> heard_;    // by who told of a hit: the turn last told
  std::unordered_map<int32_t, Living> living_;    // by entity
  std::unordered_map<int32_t, RtcwRise> rising_;  // by entity
  std::unordered_set<int32_t> burst_;
  std::vector<Kept> kept_;  // by place
  std::vector<Drawn> drawn_;
  // Scratch.
  ge::classic::RtcwPosedFigure posed_;
  std::vector<uint8_t> sight_, through_;
  std::vector<ge::core::Vec3> now_, before_;
  FallenPose pose_;
};

}  // namespace shooters_edge::client
