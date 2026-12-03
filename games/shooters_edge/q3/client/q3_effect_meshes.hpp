// QUAKE III ARENA'S EFFECTS IN THE CLASSIC PICTURE: what a frame's scene lists beyond its
// entities (q3_scene.hpp's `effects` and `lines`) and what a missile leaves behind it, turned
// into meshes for the things' drawer (q3_things.hpp) to hand the picture with its own.
//
// - **A burst** where a shot ended: a ball of fire (a grenade's, a rocket's, the BFG's) is a
//   picture facing the eye, sixteen units off the wall, growing from 30 units to 72 a side's
//   half while it thins from a third solid to nothing; the others are a small model turned to
//   the wall (the bullet's flash, the plasma's and the rail's ring), drawn by the burst's own
//   material on a clock that starts with it.
// - **Blood**: a picture 24 units to a side's half, turned at random.
// - **A rail**: one strip from where it ended to the muzzle, six units to each side and lying
//   lower than the shot went (twelve units at the muzzle, eight at the end), in the shooter's
//   colour, fading to nothing over its life.
// - **A flash** where a player arrived or left: the teleport's model 24 units under the place,
//   its colour falling to nothing.
// - **A line** is cut at the first wall or the first body of another player (`q3_line_cut`).
//   The lightning gun's is drawn each frame as four strips, eight units to each side, an eighth
//   of a turn apart, from the muzzle of the weapon in the shooter's hands (the things' drawer
//   says where that is; the line's own start where it does not), with a crackle sixteen units
//   short of whatever it struck. A shotgun's pellet leaves the bullet's burst on a wall and
//   blood on a body, kept here for their lives: the scene lists a pellet on one frame only.
// - **Smoke** behind a rocket (64 units, two seconds) and a grenade in flight (32 units, seven
//   tenths of a second): a puff every twentieth of a second of the frame's clock, where the
//   missile was then, growing as it thins; none under a liquid, and none drawn round an eye
//   that stands in it.
//
// A picture and a strip are turned to the eye, so a frame that also draws a view through a
// portal holds each twice, once a view. Chance (a burst's turn, a puff's) is a number made from
// the effect's own place, so a frame drawn twice is the same picture.
//
// Not here yet: the marks left on walls, a body burst apart, the score that rises over a kill.
//
// ge:summary Quake III's bursts, blood, rails, bolts, teleport flashes and smoke as meshes
// ge:keywords q3 effects q3-effect-meshes burst explosion blood rail-core lightning-bolt crackle
// ge:keywords teleport-flash smoke-puff trail pellet q3_strip q3_line_cut q3_ball_look sprite
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "brush/app/material_draw.hpp"
#include "brush/trace.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/classic/app/q3_model_meshes.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/client/q3_thing_read.hpp"

namespace shooters_edge::client {

// The way a strip between two points spreads so that it faces `eye`: unit long, square to the
// lines of sight to both its ends. Zero when the eye stands on the strip's own line.
ge::shooter::Vec3f q3_strip_side(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to,
                                 const ge::shooter::Vec3f& eye);
// `side` turned `degrees` about the strip's length.
ge::shooter::Vec3f q3_side_turned(const ge::shooter::Vec3f& side, const ge::shooter::Vec3f& from,
                                  const ge::shooter::Vec3f& to, float degrees);

// A strip's corners: `from`'s two (the one `half` along `side` first), then `to`'s two. Its
// picture runs along it once every 256 units (`s`) and once across (`t`).
struct Q3StripCorner {
  ge::shooter::Vec3f at;
  float s = 0, t = 0;
};
std::array<Q3StripCorner, 4> q3_strip(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to,
                                      const ge::shooter::Vec3f& side, float half);

// A picture's size (half its side, units) and how solid it is drawn at `age`, 0 new to 1 gone.
struct Q3PictureLook {
  float radius = 0;
  uint8_t alpha = 0;
};
Q3PictureLook q3_ball_look(float age);              // a burst's ball of fire
Q3PictureLook q3_puff_look(float age, float full);  // a puff of smoke that ends `full` large

// How far along `from` to `to` a line first meets a standing body's box about `origin` (mins
// and maxs about it), 0 to 1; 1: it passes the box by. A line that starts inside meets it at 0.
float q3_line_meets_box(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to,
                        const ge::shooter::Vec3f& origin, const float mins[3], const float maxs[3]);

// Where a line ends: at the first wall (by `world`; null: no world is asked) or the first of
// the scene's living figures that is not `owner`'s.
struct Q3LineCut {
  ge::shooter::Vec3f end;
  ge::shooter::Vec3f facing;  // off the wall it met; zero in the air or on a body
  bool wall = false, body = false;
};
Q3LineCut q3_line_cut(ge::brush::BrushTracer* world, const Q3Scene& scene, const Q3SceneLine& line);

// A picture `radius` to each side, turned `degrees` in its own plane, facing `eye`: one mesh of
// four vertices added to `list`.
void add_q3_picture(ge::classic::app::Q3MeshList& list, const ge::brush::app::SceneEye& eye,
                    const ge::shooter::Vec3f& at, float radius, float degrees,
                    ge::brush::app::PlacedMesh mesh);

class Q3EffectMeshes {
 public:
  // At the world's read: the effects' models and materials join the read's scene.
  void read(const ThingsRead& r);
  // The most a frame's effects come to.
  Q3ThingSize room() const { return room_; }

  // A frame's turn, in this order: `begin`, a `muzzle` for each weapon the things' drawer hung
  // in a figure's hands, then `add`.
  void begin(const Q3Scene& scene);
  void muzzle(int32_t client, const std::array<float, 3>& at);
  // The scene's effects and lines and the smoke kept from earlier frames, added to `list`
  // while they fit in `most`.
  void add(const ThingsFrame& f, const Q3Scene& scene, const ge::classic::app::Q3FrameEyes& eyes,
           ge::classic::app::Q3MeshList& list, const ge::brush::app::MeshRoom& most);

 private:
  // What outlives the frame that made it: a pellet's burst or blood, a puff of smoke.
  struct Kept {
    Q3SceneEffect shown;  // `age` is worked out each frame
    int32_t born_ms = 0, life_ms = 0;
    float full = 0;  // a puff's size at its end; 0: not a puff
  };
  struct Draw;
  void keep(const Kept& kept);
  void trails(const Q3Scene& scene);
  void effect(Draw& d, const Q3SceneEffect& e, int32_t born_ms);
  void puff(Draw& d, const Kept& kept);
  void line(Draw& d, const Q3SceneLine& line);

  Q3Thing bullet_, ring_, teleport_, crackle_;
  bool has_bullet_ = false, has_ring_ = false, has_teleport_ = false, has_crackle_ = false;
  struct Materials {
    int32_t bullet = -1, grenade = -1, rocket = -1, bfg = -1, plasma = -1, rail = -1;
    int32_t blood = -1, core = -1, bolt = -1, teleport = -1, smoke = -1;
  } materials_;
  Q3ThingSize model_size_, room_;
  std::unique_ptr<ge::brush::BrushTracer> world_;  // over `traced_`, the frames' own map
  const ge::brush::Map* traced_ = nullptr;
  std::vector<Kept> kept_;
  std::unordered_map<int32_t, int32_t> trail_ms_;  // a missile's entity: the clock of its last puff
  std::unordered_map<int32_t, std::array<float, 3>> muzzles_;
  int32_t now_ms_ = 0;
};

}  // namespace shooters_edge::client
