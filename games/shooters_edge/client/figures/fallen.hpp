// THE FALLEN (v_ragdoll): a monster or a player that dies is a body of bones, joints and flesh
// (engine/ragdoll/corpse.hpp) from that moment on, instead of its death animation. The body takes
// the pose, the limbs' motion, the place and the speed the figure had, the blows that killed it,
// and falls in the map's world under the game's gravity. This is its simulation, the same for every
// game; the drawing of each is its own (fallen_draw.hpp, and Quake III Arena's things).
//
// - WHO FALLS: a figure made up (fallen_makeup.hpp) that its drawer lays down (`lay_down`) in the
//   first frames of its death, from the pose it then stands in. One first seen dead lies as the
//   game has it.
// - NO DEATH WITHOUT A BODY. There are kFallenPlaces places, and when all are taken the one least
//   missed gives way (engine/ragdoll/crowd.hpp). Until then a body lies where it fell whatever its
//   entity does: gone out of the player's sight, taken away by the server, alive again (the body is
//   then nobody's, `entity` 0) or turned a head (it lies there in its pieces). The corpse a game
//   puts where a player who respawned lay is that player's body (`meet_figure`).
// - TORN APART (`burst_fallen`): a body its game gibs, or one that has taken
//   FallenWorld::burst_damage since its death, comes apart at its joints by the blow that did it.
//   Its pieces are its own limbs, still jointed and still in its one place, so none is ever
//   missing.
// - THE WORLD: the map's point hull (Quake's family) or its brushes (Quake II's and Quake III
//   Arena's, with each game's mask), a ball the size of each limb swept through it. One that died
//   on something that moves (a lift, a bridge: FallenWorld::movers) lies on a level ground at its
//   feet's height and rides it.
// - A DEATH A FILM TELLS (`lay_told`, `step_told`; told_death.hpp) is worked out from what is told
//   alone: every step since it, whatever pictures were drawn, and drawn between two of them, so
//   slow motion is smooth. Nobody else falls in such a scene, and no blow reaches the body.
// - WHAT IS HEARD AND SEEN of it (`FallenEvent`): a joint torn or opened, a part that struck
//   something, a weapon let go. Blood and marks hang on those (world_fx_corpses.cpp).
//
// ge:summary The dead as jointed bodies: laid down from their last pose, struck, stepped, torn
// ge:keywords ragdoll fallen corpse v_ragdoll lay_down step_fallen burst_fallen meet_figure gib
// ge:keywords fallen-bodies fallen-world fallen-event mover lift hand-over respawn crowd places
// ge:skill shooter assets
// ge:test tests/shooters_edge_fallen_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include "ragdoll/corpse.hpp"
#include "ragdoll/crowd.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/client/figures/fallen_blows.hpp"
#include "shooters_edge/client/figures/fallen_makeup.hpp"
#include "shooters_edge/client/figures/told_death.hpp"

namespace ge::bsp {
class BrushTracer;
}  // namespace ge::bsp

namespace shooters_edge::client {

// The classic games' gravity, units/s^2 (their sv_gravity's default), and the share of it a dead
// body falls under: their worlds are drawn a little large for it.
inline constexpr double kGravityUnits = 800;
inline constexpr double kFallenGravity = 0.75;

// The contents of Quake II's brushes a limb cannot pass: solid and windows.
inline constexpr uint32_t kLimbBrushMask = ge::shooter::kSqSolid | ge::shooter::kSqWindow;

// A brush that moves (a lift, a door, a bridge), as it stands this frame: its box, world m, and
// its entity (a body that died on it rides it by this).
struct FallenMover {
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  int entity = 0;
};

struct FallenWorld {
  // What the limbs sweep through, one of the two (null both: no map, and nothing falls).
  const ge::shooter::Hull* hull = nullptr;
  ge::bsp::BrushTracer* brushes = nullptr;
  uint32_t brush_mask = kLimbBrushMask;  // the brushes' contents a limb cannot pass
  std::span<const BodyBlow> blows;
  double gravity_m = 20 * kFallenGravity;  // m/s^2
  // The map's moving brushes this frame (the map's hull and brushes hold none of them).
  std::span<const FallenMover> movers;
  // The damage since its death that tears a body apart (kBurstDamage); 0: never by our own count (a
  // game whose rules gib their own dead says when).
  double burst_damage = 0;
  bool there() const { return hull != nullptr || brushes != nullptr; }
};

// A told death's body: which death, and the two steps its moment is between.
struct ToldBody {
  uint32_t seed = 0;
  ge::ragdoll::Corpse was, now;
};

// One body.
struct Fallen {
  bool used = false;
  uint32_t serial = 0;        // which body this is: never the same for two
  int entity = 0;             // who it is; 0: nobody any more
  int modelindex = 0;         // what that wore when it fell
  uint32_t look = 0;          // the drawer's own word for what it is drawn in
  const void* kin = nullptr;  // figures of one kind share it (FallenFigure::kin)
  std::shared_ptr<const Makeup> makeup;
  ge::ragdoll::Corpse corpse;
  ge::ragdoll::Pelt pelt;
  // Its place in the world (m), which its own frame is about, and its size.
  double place[3] = {0, 0, 0};
  double scale = 1;
  double born_t = 0, blows_t = 0;
  double left_t = -1;  // when its entity left it (alive again)
  int64_t steps = 0;
  double taken = 0;  // the damage since its death
  BodyBlow last_blow;
  double last_t = -1;
  bool burst = false;  // torn apart once
  // Lies on a level ground at this height (the body's frame), riding `mover` (0: none).
  bool ground = false;
  double ground_y = 0;
  int mover = 0;
  double mover_at[3] = {0, 0, 0};
  double entity_at[3] = {0, 0, 0};  // where its entity stood, as last drawn
  uint64_t seen = 0;                // the frame its entity was last drawn dead
  uint32_t moved = 1;               // counts up each time its pose changes
  uint32_t cut = 0;  // which joints are torn, and which hang: changes when its triangles do
  uint32_t hangs = 0;
  std::unique_ptr<ToldBody> told;  // `corpse` is then the moment between its steps; null: no film's
};

struct FallenEvent {
  uint64_t serial = 0;  // counts up from 1
  ge::ragdoll::Event::Kind kind = ge::ragdoll::Event::tore;
  int32_t place = 0;
  int entity = 0;
  uint32_t body = 0;  // Fallen::serial
  int32_t part = 0;
  bool flesh = true;  // the part bleeds
  double t = 0;
  double at[3] = {0, 0, 0}, normal[3] = {0, 1, 0};  // world m
  double way[3] = {0, 0, 0};                        // the part's own, m/s
  double speed = 0;                                 // m/s
};
inline constexpr double kEventKeepS = 0.5;

// A figure's way while it lives, measured over a few frames: the speed its body starts with.
struct FigureWay {
  double at[3] = {0, 0, 0};
  double t = 0;
  ge::core::Vec3 velocity{0, 0, 0};  // m/s, the world's
  uint64_t seen = 0;
};

struct FallenBodies {
  std::vector<Fallen> bodies;       // kFallenPlaces of them once the first has fallen
  std::vector<FallenEvent> events;  // the last kEventKeepS's, oldest first
  std::unordered_map<int, FigureWay> ways;
  uint64_t frame = 0, event_serial = 0;
  uint32_t serial = 0;
  double t = 0;
  // Scratch.
  std::vector<ge::core::Vec3> verts;
};

// A new frame at `t`. A clock gone back or far on (a new map, a recording wound) clears them all.
void begin_fallen(FallenBodies& f, double t);
void clear_fallen(FallenBodies& f);

// `entity` stands at `at` (world m) this frame: its way measured on.
void track_way(FallenBodies& f, int entity, const double at[3], double t);
ge::core::Vec3 way_of(const FallenBodies& f, int entity);

// A figure that can fall, as its drawer has it this frame.
struct FallenFigure {
  int entity = 0, modelindex = 0;
  const void* kin = nullptr;  // figures drawn on one set of bones: a body is only taken over by kin
  bool dead = false;          // in its death frames
  double at[3] = {0, 0, 0};   // world m
};
// The place of `figure`'s body, -1 when it has none. One alive again leaves its body; a corpse new
// where a player lay takes his.
int32_t meet_figure(FallenBodies& f, const FallenFigure& figure, double t);
// The place of the body `entity` is now, or -1.
int32_t fallen_of(const FallenBodies& f, int entity);

// A body to lay down.
struct Born {
  FallenFigure figure;
  std::shared_ptr<const Makeup> makeup;
  uint32_t look = 0;
  double scale = 1;
  std::span<const ge::core::Vec3> verts;   // its mesh as it stands now, world m
  std::span<const ge::core::Vec3> before;  // and as it stood `dt` s ago; empty: not known
  double dt = 0;
  ge::core::Vec3 velocity{0, 0, 0};  // m/s
  bool blows = true;  // the last moments' blows push it (not when `velocity` holds them already)
  uint32_t seed = 0;  // what its chances are drawn from; 0: its own number
};
// Laid down at `t`: its place. -1 when it cannot be (no map, a mesh its makeup does not fit).
int32_t lay_down(FallenBodies& f, const FallenWorld& world, const Born& born, const double eye[3],
                 double t);

// `place`'s body torn apart now by the blow that last reached it (a blast or a round of the last
// half second), else straight up.
void burst_fallen(FallenBodies& f, const FallenWorld& world, int32_t place, double t);

// Every body taken on to `t`: its new blows, its steps, what it tears into, its events.
void step_fallen(FallenBodies& f, const FallenWorld& world, const double eye[3], double t);

// THE DEATHS A FILM TELLS, in a frame of their own: `begin_told`, a `told_body` for each told dead
// (and `lay_told` when it has no body yet), each brought to `t` by `step_told`, then `end_told`.
void begin_told(FallenBodies& f, double t);
// The place of the body `entity` left in the death `d`; -1: to be laid down.
int32_t told_body(FallenBodies& f, int entity, const ToldDeath& d, double t);
// `born` (its speed is the death's own) laid down as it fell, so long before `t`, and torn apart
// when it was gibbed.
int32_t lay_told(FallenBodies& f, const FallenWorld& world, Born born, const ToldDeath& d,
                 double t);
void step_told(FallenBodies& f, const FallenWorld& world, int32_t place, double t);
// One not asked for since `begin_told` is gone.
void end_told(FallenBodies& f);

// The world as drawn (m) in a body's own frame, and back.
ge::core::Vec3 into_body(const Fallen& b, const ge::core::Vec3& world);
ge::core::Vec3 out_of_body(const Fallen& b, const ge::core::Vec3& own);
// A way or a normal: turned, not moved or scaled.
inline ge::core::Vec3 way_out(const ge::core::Vec3& own) { return mirrored(own); }

// The middle of its trunk (or of its largest piece), world m; and its feet's and top's height.
ge::core::Vec3 fallen_middle(const Fallen& b);
// Its head: its middle and turn as the world is drawn (`turn` carries the model's own axes to the
// world's). False for a figure without one.
bool fallen_head(const Fallen& b, ge::core::Vec3& at, ge::core::Quat& turn);
// The most any part of it moves, m/s: 0 once it lies still.
double fallen_speed(const Fallen& b);

}  // namespace shooters_edge::client
