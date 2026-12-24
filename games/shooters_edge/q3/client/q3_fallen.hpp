// QUAKE III ARENA'S DEAD AS THEY FALL (v_ragdoll): its players' bodies on the shared bones and
// flesh (client/fallen.hpp), and those bodies as meshes of its own drawer. Off, or in the classic
// picture, its death animations and its own thrown pieces are kept.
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
// - DRAWN (`draw`): the figure's own surfaces in their materials, first as they were with the
//   triangles a cut goes through folded away, so what is pinned to the skin (q3_wounds.hpp) stays
//   where it is, then the cut triangles, then what is inside, laid bare. The meshes of one that
//   lies still are kept and only lit again.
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

#include "brush/app/grid_light.hpp"
#include "brush/trace.hpp"
#include "morph/blend.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/client/fallen.hpp"
#include "shooters_edge/client/fallen_shape.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"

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
  void read(const ThingsRead& r);
  // A look's bones worked out from now on; the answer is its row. `files` and `look` outlive this;
  // `model` and `head` name its body's and head's models.
  uint32_t add_look(const ge::classic::content::Q3FigureFiles& files,
                    const ge::classic::app::Q3FigureLook& look, std::string_view model,
                    std::string_view head);
  // What the bodies may add to a frame, `figure` being the largest figure's.
  static Q3ThingSize room(const Q3ThingSize& figure);

  // A frame's turn: `begin`, a `meet` for each figure drawn, then `draw`.
  void begin(const ThingsFrame& f, const Q3Scene& scene);
  bool on() const { return on_; }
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

  struct Drawn {
    uint32_t first = 0, count = 0;  // its meshes in the list, the figure's own surfaces first
    int32_t entity = -1;            // the game's number of whose it is; -1: nobody's any more
    uint32_t serial = 0;
  };
  // Every body `eyes` may see, as it lies now, into `list`. `own`: the viewer's entity, whose body
  // is seen only through a portal or a mirror unless `own_shown`.
  void draw(const ThingsFrame& f, ge::classic::app::Q3MeshList& list,
            const ge::brush::app::MeshRoom& most, const ge::classic::app::Q3FrameEyes& eyes,
            int32_t own, bool own_shown);
  std::span<const Drawn> drawn() const { return drawn_; }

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
  struct Surface {
    uint32_t material = 0;
    uint32_t first_vertex = 0, vertices = 0, first_index = 0, indices = 0;
  };
  struct Look {
    const ge::classic::content::Q3FigureFiles* files = nullptr;
    std::vector<Surface> surfaces;    // the drawn ones, in the joined mesh
    std::vector<int32_t> surface_of;  // each of its triangles' row above, -1: not drawn
    std::vector<float> st;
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
  // One body's meshes as last built.
  struct Kept {
    FallenShape shape;
    uint32_t moved = 0;
    struct Part {
      uint32_t material = 0;
      uint32_t first_vertex = 0, vertices = 0, first_index = 0, indices = 0;
    };
    std::vector<Part> parts;
    std::vector<uint32_t> of;  // each skin vertex drawn: the shape's; the stumps' follow
    std::vector<ge::brush::app::SceneVertex> vertices;
    std::vector<uint32_t> indices;
    ge::brush::app::EntityLight light;
  };

  void note_blows(const Q3Scene& scene);
  void burst(const ge::shooter::Vec3f& at);
  void bleed(double from_t);
  int32_t lay(int32_t entity, const Stand& now, const Stand* before, bool blows);
  bool points(const Stand& s, std::vector<ge::core::Vec3>& out);
  void build(const Fallen& b, const Look& look, Kept& k) const;
  void place(const Fallen& b, Kept& k);

  bool on_ = false;
  double t_ = 0;
  double eye_[3] = {0, 0, 0};
  int32_t flesh_ = -1;  // the material of what is inside
  std::vector<Look> looks_;
  std::unique_ptr<ge::brush::BrushTracer> tracer_;
  const ge::brush::Map* map_ = nullptr;
  FallenBodies bodies_;
  FallenWorld world_;
  std::vector<BodyBlow> blows_;
  std::unordered_map<int32_t, Living> living_;  // by entity
  std::vector<Kept> kept_;                      // by place
  std::vector<ge::shooter::Vec3f> torn_, drips_;
  std::vector<Drawn> drawn_;
  std::vector<Laid> laid_;
  // Scratch.
  ge::morph::Blended blended_;
  std::vector<float> positions_;
  std::vector<uint32_t> tris_;
  std::vector<uint8_t> sight_, sight_through_;  // a bit a cluster: what the frame's views see
  std::vector<ge::core::Vec3> now_, before_;
  FallenPose pose_;
};

}  // namespace shooters_edge::client
