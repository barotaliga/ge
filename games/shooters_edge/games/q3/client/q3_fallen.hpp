// QUAKE III ARENA'S DEAD AS THEY FALL (v_ragdoll): its players' bodies on the shared bones and
// flesh (client/figures/fallen.hpp), and those bodies as meshes of its own drawer. Off, or in the
// classic picture, its death animations and its own thrown pieces are kept.
//
// - A FIGURE IS THREE MODELS hung on each other's tags. One body is made of all three as they stand
//   (`q3_figure_points`' order: legs, trunk, head), its waist and nape where the tags are
//   (`add_look`, once a look, on a thread of its own).
// - WHO FALLS: a player whose death began this moment (`meet`), from the pose and with the speed
// the
//   game gave him. That speed holds the killing blow's push already: the part of it along the blow
//   is given to his body where the blow struck instead, so he turns with it.
// - TORN APART: a body the game bursts (its `gibs` effect) comes apart where it lies; one it burst
//   in the act of killing does from the pose he was last drawn standing in (`begin`). The game's
//   own pieces are then not thrown (`torn`).
// - DRAWN (`draw`): in the figure's own materials, by the drawer every such game shares
//   (client/figures/fallen_meshes.hpp).
//
// ge:summary Quake III Arena's dead players as falling, tearing bodies in its own drawer's meshes
// ge:keywords ragdoll fallen q3 q3-figure q3-fallen v_ragdoll gib burst corpse stump killing-blow
// ge:skill render shooter
// ge:test tests/shooters_edge_q3_things_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "bsp/trace.hpp"
#include "morph/blend.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/figures/fallen.hpp"
#include "shooters_edge/client/figures/fallen_meshes.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

// The map's units and axes (z up) as the world is drawn (metres, y up), and back.
ge::core::Vec3 q3_to_world(const ge::shooter::Vec3f& v);
ge::shooter::Vec3f q3_to_map(const ge::core::Vec3& w);

// Every look's bones asked for so far, waited for (a lab, a test: a figure without them yet dies as
// animated).
void wait_q3_makeups();

class Q3Fallen {
 public:
  // The picture of flesh joined to the read's scene.
  void read(const ThingsRead& r) { meshes_.read(r); }
  // A look's bones worked out from now on; the answer is its row. `files` and `look` outlive this;
  // `model` and `head` name its body's and head's models.
  uint32_t add_look(const ge::classic::content::Q3FigureFiles& files,
                    const ge::classic::app::Q3FigureLook& look, std::string_view model,
                    std::string_view head);
  // A look's bones, waited for (a film's figure: the same at every showing); null: none.
  const Makeup* bones(uint32_t look) const;
  // What the bodies may add to a frame, `figure` being the largest figure's.
  static Q3ThingSize room(const Q3ThingSize& figure);

  // A frame's turn: `begin`, a `meet` for each figure drawn, then `draw`.
  void begin(const ThingsFrame& f, const Q3Scene& scene);
  bool on() const { return on_; }
  // Every body and every pose kept let go: a jump in time.
  void forget();
  // A burst of this frame whose body is torn from the player's own figure.
  std::span<const ge::shooter::Vec3f> torn() const { return torn_; }
  // Where the torn pieces in flight let a drip of blood fall this frame, map units: the game's own
  // pieces' moments (q3_gib_drips).
  std::span<const ge::shooter::Vec3f> drips() const { return drips_; }

  struct Figure {
    int32_t entity = 0;  // the game's number
    uint32_t look = 0;   // add_look's row
    const ge::classic::Q3FigurePose* pose = nullptr;
    ge::shooter::Vec3f origin{};
    std::array<float, 3> velocity{};
    bool dead = false;
    bool dying = false;  // its death began within the last moments
  };
  // The place of the body `figure` is now, which is drawn in its stead; -1: drawn as animated.
  int32_t meet(const Figure& figure);
  // The same of one a film says is dead (Q3SceneFigure::death), in the pose it died in.
  int32_t meet_told(const Q3SceneFigure& figure, uint32_t look,
                    const ge::classic::Q3FigurePose& pose);

  // Every body `eyes` may see, as it lies now, into `list`. `own`: the viewer's entity, whose body
  // is seen only through a portal or a mirror unless `own_shown`.
  void draw(const ThingsFrame& f, ge::classic::app::Q3MeshList& list,
            const ge::bsp::app::MeshRoom& most, const ge::classic::app::Q3FrameEyes& eyes,
            int32_t own, bool own_shown);
  std::span<const FallenMeshes::Drawn> drawn() const { return meshes_.drawn(); }

  // Bodies laid down this frame: whose, and Fallen::serial (its wounds are the body's now).
  struct Laid {
    int32_t entity = 0;
    uint32_t serial = 0;
  };
  std::span<const Laid> laid() const { return laid_; }

  const FallenBodies& bodies() const { return bodies_; }
  // The middle of the body in `place`, map units.
  ge::shooter::Vec3f middle(int32_t place) const;

 private:
  struct Look {
    const ge::classic::content::Q3FigureFiles* files = nullptr;
    FallenLookMeshes mesh;  // the three models joined
    MakeupLater makeup;
  };
  // How a figure stood in a frame.
  struct Stand {
    uint32_t look = ~0u;
    ge::classic::Q3FigurePose pose;
    ge::shooter::Vec3f origin{};
    std::array<float, 3> velocity{};
    double t = -1;
  };
  struct Living {
    Stand now, before, long_before;
  };
  struct Rail {
    ge::core::Vec3 from, to;
  };

  void note_blows(const Q3Scene& scene);
  void burst(const ge::shooter::Vec3f& at);
  void bleed(double from_t);
  int32_t lay(int32_t entity, const Stand& now, const Stand* before, bool blows);
  bool points(const Stand& s, std::vector<ge::core::Vec3>& out);

  bool on_ = false, told_ = false;  // `told_`: a film's own scene, whose dead alone fall
  double t_ = 0;
  double eye_[3] = {0, 0, 0};
  std::vector<Look> looks_;
  std::unique_ptr<ge::bsp::BrushTracer> tracer_;
  const ge::bsp::Map* map_ = nullptr;
  FallenBodies bodies_;
  FallenMeshes meshes_;
  FallenWorld world_;
  std::vector<BodyBlow> blows_;
  std::unordered_map<int32_t, Living> living_;  // by entity
  std::vector<ge::shooter::Vec3f> torn_, drips_;
  std::vector<Laid> laid_;
  // Scratch.
  ge::morph::Blended blended_;
  std::vector<float> positions_;
  std::vector<uint32_t> tris_;
  std::vector<ge::core::Vec3> now_, before_;
};

}  // namespace shooters_edge::client
