// THE DEAD FALL LIMP (v_ragdoll): a monster or a player that starts to die is drawn as a limp body
// (engine/ragdoll) instead of its death animation. The body takes the pose, place and speed the
// figure had on the frame its death began, the blows that killed it (a round's way and weight, a
// blast's push from where it went off), and falls in the map's world under the game's gravity.
//
// - WHO FALLS: a model of the table (`ragdoll_shape_of`: each figure's shape by its file) whose
//   frame reaches the step of its death run v_ragdoll_start names (`limp_step`: the run's start
//   played first; app/figure_frames.hpp's kinds) or one of the two after it. A figure first seen
//   further into its death, or past the bodies a model keeps
//   (`kRagdollBodies`), dies as the game animates it. A body is dropped when its entity is gone,
//   wears another model (gibbed) or leaves its death frames (a player respawned).
// - THE BLOWS (`LimpBlow`): every round that drew blood and every explosion of the last second,
// kept by
//   the effects (world_fx.hpp). At its death a body takes those near it; while it lies, each new
//   one near it, so a corpse shot again moves again. Under v_ragdoll_gibs a body whose blows since
//   its death have done `RagdollWorld::burst_damage` bursts (`Ragdolls::bursts`): the effects
//   throw its pieces (app/corpse_burst.hpp) and it is drawn no more.
// - THE WORLD: the map's point hull (Quake's family) or its brushes (Quake II's and Quake III
//   Arena's, with each game's mask), a ball the size of each bone swept through it; one that died
//   on something that moves (a lift, a bridge: one of `RagdollWorld::movers` under its feet) lies
//   on a level ground at its feet's height and rides it as it moves (the lift goes down, the body
//   with it); one that died in the air (a scrag, a leap) falls.
// - DRAWN: each model that can fall carries spare frames after its own (`kRagdollFrames`, two a
//   body: this frame's pose and the last frame's, for the motion the temporal resolve reads), its
//   vertices written each frame the body moves, posed in the world about the place it died. A
//   figure worked out on the CPU each frame (Quake III Arena's three parts) gives its vertices
//   instead (`ragdoll_points`) and is drawn from the ones the body gives back.
//
// ge:summary Shooter's Edge's limp bodies at death (v_ragdoll): who falls, the blows, the drawing
// ge:keywords ragdoll ragdolls v_ragdoll limp-body corpse death blow knockback spare-frames
// ge:keywords ragdoll_shape_of death_steps ragdoll_pose limp-blow ragdoll_points limp-points q3
// ge:keywords v_ragdoll_gibs ragdoll-burst corpse-burst burst_damage
// ge:skill shooter morph
// ge:test tests/shooters_edge_ragdolls_test.cpp
#pragma once

#include <bitset>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "gpu/device.hpp"
#include "ragdoll/body.hpp"
#include "ragdoll/derive.hpp"
#include "ragdoll/shapes.hpp"
#include "ragdoll/skin.hpp"
#include "render/morph.hpp"
#include "shooter/brush_contents.hpp"
#include "shooter/hull.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/ragdoll_held.hpp"

namespace ge::brush {
class BrushTracer;
}  // namespace ge::brush

namespace shooters_edge::client {

// A blow the world took: a round into a body or an explosion, world m.
struct LimpBlow {
  double at[3] = {0, 0, 0};
  double dir[3] = {0, 0, 0};  // unit, the round's way; a blast's: none (pushes away from `at`)
  double speed = 0;           // m/s it gives a whole body it strikes full on
  double reach = 0;           // m: a body further than this from `at` takes none
  double t = 0;               // when, the effects' clock
  bool blast = false;         // falls off with distance, pushes away and up
  bool beam = false;          // a beam's (the lightning gun's arc): r_gore slices along it
  // The game's raw damage it does (app/corpse_burst.hpp): a round's own, a blast's at its heart
  // (less further out), whatever the body's health; what a limp body takes toward bursting.
  double damage = 0;
};
inline constexpr double kBlowKeepS = 1;  // how long the effects keep a blow
// The classic games' gravity, units/s^2 (their sv_gravity's default), the bodies' own.
inline constexpr double kGravityUnits = 800;

// The blow a round of kind `by` (`count` pellets or drops) gives, at `at` along `dir` (world).
LimpBlow round_blow(effects::BloodBy by, int count, const double at[3], const double dir[3],
                    double t);
// An explosion's blow at `at` (world m).
LimpBlow blast_blow(const double at[3], double t);
// A slug gun's line (Quake II's rail), world m, and when it was fired: the round's blow on its
// line is a beam's (`mark_slug_blows`).
struct SlugLine {
  double from[3] = {0, 0, 0}, to[3] = {0, 0, 0};
  double t = 0;
};
inline constexpr double kSlugReachM = 0.4;  // a blow this near a slug's line was its
inline constexpr double kSlugSameS = 0.15;  // and struck this near the time it was fired
inline constexpr double kSlugDamage = 100;  // a slug's least damage (a match's rail)
// Each round's blow in `blows` that lies on one of `slugs` turned a beam's along it (r_gore slices
// the body on its plane), its damage the slug's at least.
void mark_slug_blows(std::span<LimpBlow> blows, std::span<const SlugLine> slugs);

// The shape a figure falls as, by its model's file; null: it keeps its death animation.
const ge::ragdoll::Shape* ragdoll_shape_of(std::string_view path);
// For each frame (by its name), its place in a run of death frames: 1 the first, 2 the second...;
// 0 not a death frame.
std::vector<uint8_t> death_steps(std::span<const std::string> names);
// For each frame, the length of the run of death frames it is in; 0 not a death frame.
std::vector<uint8_t> death_lengths(std::span<const std::string> names);
// The step of a death run of `length` frames a body goes limp at under v_ragdoll_start `share`
// (0: its first frame; 1: its last): the animation's start played first, then the fall.
uint8_t limp_step(double share, uint8_t length);

inline constexpr uint32_t kRagdollBodies = 8;  // falling at once, a model
inline constexpr uint32_t kRagdollFrames = 2 * kRagdollBodies;

// One figure this frame, as the model drawing knows it.
struct RagdollIn {
  int entity = 0, modelindex = 0;
  uint32_t model = 0;  // the morph model drawn (a skin of the kind)
  uint32_t spare = 0;  // that model's first spare frame
  uint8_t step = 0;    // the death step of the frame it is going to (death_steps)
  // The step it goes limp at (limp_step: v_ragdoll_start); before it the death animation plays.
  // A body first seen more than two steps past it dies as the game animates it.
  uint8_t start = 1;
  const ge::ragdoll::Shape* shape = nullptr;
  // Its bones derived from its frames (ragdoll_rigs.hpp), or null: `shape` the table's. When set,
  // `shape` is the rig's own.
  const ge::ragdoll::Rig* rig = nullptr;
  // With `rig`: the piece each vertex is in (ModelKind::pieces), 0 the body; empty: all body.
  std::span<const uint8_t> pieces;
  // The CPU copy of the morph model's frames (what shadows and wounds read): its spare frame is
  // written with the GPU's.
  ge::render::MorphModel* mesh = nullptr;
  uint64_t base = 0;                            // the model's first vertex in the morph buffer
  const ge::render::MorphPose* pose = nullptr;  // as the animation draws it this frame
  // Set to the morph model the body is drawn in (a corpse that took over another model's body).
  uint32_t* drawn = nullptr;
};

// The contents of Quake II's brushes a limb cannot pass: solid and windows.
inline constexpr uint32_t kLimpBrushMask = ge::shooter::kSqSolid | ge::shooter::kSqWindow;

// A brush that moves (a lift, a door, a bridge), as it stands this frame: its box, world m, and
// its entity (a body that died on it rides it by this).
struct LimpMover {
  double lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
  int entity = 0;
};

struct RagdollWorld {
  // What the limbs sweep through, one of the two (null both: no map, no ragdolls): the map's point
  // hull (Quake's family), or its brushes (Quake II's family).
  const ge::shooter::Hull* hull = nullptr;
  ge::brush::BrushTracer* brushes = nullptr;
  uint32_t brush_mask = kLimpBrushMask;  // the brushes' contents a limb cannot pass
  std::span<const LimpBlow> blows;
  double gravity_m = 20;  // m/s^2 (kGravityUnits in metres)
  // The map's moving brushes this frame: a figure dying with one under its feet lies on it (the
  // map's hull and brushes hold none of them). Any other figure with no map under its feet (a
  // scrag in the air, a player mid-jump) falls.
  std::span<const LimpMover> movers;
  // v_ragdoll_gibs: a limp body bursts into pieces once the blows after its death have done this
  // much damage (app/corpse_burst.hpp's kCorpseBurstDamage); 0: never (a game whose rules gib
  // their own dead).
  double burst_damage = 0;
  // v_ragdoll_gibs in a game whose rules gib their own dead: the bodies its server burst this
  // frame (their entities), burst now by the blows that last reached them.
  std::span<const int> burst_now;
  // r_gore: the figures killed outright this frame (their entities: a gib kill, the entity turned
  // its head), torn at once from the pose they were last drawn alive in.
  std::span<const int> gore_kills;
  // r_gore under v_ragdoll_gibs: a body that bursts is torn from its own model where the blow
  // struck (ragdoll_gore.hpp) rather than thrown as the game's pieces.
  bool gore = false;
  // v_ragdoll_start: how far into its death animation a body plays before it goes limp, a share
  // of the run (limp_step).
  double start_share = 0;
};

// r_gore: a figure of a kind that falls as it was last drawn alive (its pose and look), for the
// gib kill that turns it into a head in the next frame (RagdollWorld::gore_kills).
struct RagdollAlive {
  RagdollIn in;  // `pose` points at `pose` below; `drawn` unset
  ge::render::MorphPose pose;
  ge::render::MorphDraw look;
  uint64_t frame = 0;
  bool has_look = false;
};

struct Ragdoll {
  // The shape it was fitted as, and the morph model it is drawn in: its CPU copy, its first spare
  // frame (`spare`) and first vertex in the morph buffer (a corpse that takes it over draws in
  // these).
  const ge::ragdoll::Shape* shape = nullptr;
  ge::render::MorphModel* mesh = nullptr;
  uint64_t base = 0;
  ge::ragdoll::Body body;
  ge::ragdoll::Skin skin;
  std::vector<HeldPiece> held;  // what it held at death (ragdoll_held.hpp)
  double place[3] = {0, 0, 0};  // the world point the frames are written about
  double born_t = 0, blows_t = 0;
  int64_t steps = 0;
  double ground_s = 0;  // how long it has lain on the ground, s of its steps
  double rest_s = 0;    // how long it has been nearly still there
  // Died on something that moves (no map under its feet): it lies on a level ground at this height
  // (`ground`).
  double ground_y = 0;
  // Died on one of `RagdollWorld::movers` (a lift going down, a bridge): its entity (0: none) and
  // where its box's low corner stood when last stepped; the body rides each move it makes.
  int mover = 0;
  double mover_at[3] = {0, 0, 0};
  uint64_t seen = 0;
  double taken = 0;    // the damage of the blows since its death (v_ragdoll_gibs)
  LimpBlow last_blow;  // the hardest blow of the last that reached it, its damage and when
  double last_damage = 0, last_t = -1;
  // Where its entity stood, as last drawn (world m): a corpse the game hands to a new entity on
  // the player's respawn stands there, and takes this body over (`handed_over`).
  double entity_at[3] = {0, 0, 0};
  // Left by its entity (the player lives again) at this time: kept kHandOverS for the corpse the
  // game leaves in its place; its entity is 0 meanwhile.
  double left_t = -1;
  // Torn (r_gore, ragdoll_gore.hpp, `gore`): a piece of a body cut from its own model, drawn by the
  // gore pass whatever its entity does, kept kGoreKeepS from `torn_t`. Its caps' vertices (bound to
  // its body, five triangles a cap edge) are drawn in the cap model's frames of `cap_slot`.
  double torn_t = -1;
  std::vector<ge::ragdoll::Bound> cap_bound;
  std::vector<uint32_t> cap_tris;
  // How it was last drawn (light, tint, skin): what its pieces are drawn with (`has_look`).
  ge::render::MorphDraw look;
  ge::render::MorphPose last_drawn;
  uint64_t gore_ran = 0;  // the frame the gore pass last stepped it
  uint64_t piece = 0;     // a torn piece's number, from 1, never reused (`Ragdolls::pieces`)
  // A torn piece: the entity of the body it was torn from, and whether it carries the head (the
  // death camera rides it: client/death_view.hpp).
  int torn_from = 0;
  bool head_piece = false;
  // A torn piece's own points (its bones' ends, fins and skin balls), a bit each; none: every
  // point.
  std::bitset<ge::ragdoll::kMaxPoints> own_points;
  int entity = 0, modelindex = 0;
  uint32_t model = 0, slot = 0;
  uint32_t spare = 0;
  uint32_t flip = 0;      // the spare frame written last, 0 or 1
  uint32_t written = 0;   // frames written since it last moved (asleep: none past two)
  float normal_sign = 1;  // the triangles' winding toward the outside
  uint32_t cap_slot = ~0u;
  bool ground = false;
  bool burst = false;  // burst into pieces: drawn no more
  bool gore = false;
  bool has_look = false;
};

// A limp body burst into pieces this moment (v_ragdoll_gibs): its points as they were (world m,
// x y z a point) and their ways (m/s), the blow that burst it (its damage, its way or its heart).
struct RagdollBurst {
  uint64_t serial = 0;  // counts up from 1, the effects' marker of what they have thrown
  int entity = 0, modelindex = 0;
  double t = 0, damage = 0;
  double dir[3] = {0, 0, 1};
  bool blast = false;
  double centre[3] = {0, 0, 0};
  std::vector<double> at, vel;
  bool gore = false;  // torn from its own model (r_gore): the effects throw its blood alone
};
inline constexpr double kBurstKeepS = 1;   // how long a burst is kept for the effects to read
inline constexpr double kHandOverS = 0.5;  // a body its entity left waits this long for a corpse

// A figure's way while it lives, measured over a few frames: the speed its body starts with.
struct FigureWay {
  double at[3] = {0, 0, 0};  // where it was when last measured
  double t = 0;
  ge::core::Vec3 velocity{0, 0, 0};  // m/s
  uint64_t seen = 0;
};

struct Ragdolls {
  std::vector<Ragdoll> bodies;
  std::unordered_map<int, FigureWay> ways;      // every figure of a kind that falls, by entity
  std::unordered_map<uint32_t, uint32_t> used;  // a morph model's slots taken, a bit each
  uint64_t frame = 0;
  double t = 0, dt = 0;              // this frame's clock and the step from the last
  std::vector<RagdollBurst> bursts;  // the last kBurstKeepS's, oldest first
  uint64_t burst_serial = 0;
  uint64_t pieces = 0;  // torn pieces made so far: the last piece's number
  // The cap model (ragdoll_gore.hpp): its index, first vertex in the morph buffer, CPU copy, and
  // its slots taken (a bit each); no cap model: ~0.
  uint32_t cap_model = ~0u;
  uint64_t cap_base = 0;
  ge::render::MorphModel* cap_mesh = nullptr;
  uint32_t caps_used = 0;
  uint32_t seed = 1;
  std::unordered_map<int, RagdollAlive> alive;  // r_gore: as last drawn alive, by entity
  // Scratch.
  std::vector<ge::core::Vec3> verts, normals;
  std::vector<uint32_t> packed;
};

// A new frame: the bodies not drawn last frame are dropped (a body its entity left after
// kHandOverS with no corpse to take it over).
void begin_ragdolls(Ragdolls& r, double t);
// Whether `entity` lies as a limp body (as of the last frame drawn).
// v_ragdoll_gibs: the bodies `world.burst_now` names burst at `t` (a game's server gibbed them),
// thrown by the blows that last reached them (a blast or a round within kBurstBlowS), else as a
// burst of kCorpseBurstDamage straight up.
void burst_ragdolls_now(Ragdolls& r, const RagdollWorld& world, double t);
bool ragdoll_falling(const Ragdolls& r, int entity);
// r_gore: whether `entity`, drawn now in `modelindex`, was drawn alive as a figure that falls in
// another model the frame before (a gib kill: its entity turned its head).
bool ragdoll_killed_outright(const Ragdolls& r, int entity, int modelindex);
// Every body dropped (a new map, ragdolls off).
void clear_ragdolls(Ragdolls& r);
// The figure `in` this frame: falling, its body stepped to `t`, its pose written into one of its
// spare frames of `morph`, and `pose` set to draw it (that frame, about the place it died). False:
// drawn as the game animates it.
bool ragdoll_pose(ge::gpu::Device* device, const ge::render::Morph* morph, Ragdolls& r,
                  const RagdollWorld& world, const RagdollIn& in, double t,
                  ge::render::MorphPose& pose);
// How `entity`'s body was drawn this frame (its light, tint and skin), kept for its torn pieces.
void note_ragdoll_look(Ragdolls& r, int entity, const ge::render::MorphDraw& look);
// r_gore: every torn piece (ragdoll_gore.hpp) stepped to `t`, its pose and caps written, and drawn
// into `draws` with the look of the body it was torn from.
void step_gore(ge::gpu::Device* device, const ge::render::Morph* morph, Ragdolls& r,
               const RagdollWorld& world, double t, std::vector<ge::render::MorphDraw>& draws);

// A figure whose mesh is worked out on the CPU each frame (Quake III's legs, torso and head
// together), as it stands this frame.
struct LimpPoints {
  int entity = 0;
  uint32_t key = 0;  // what it wears: a body is dropped when this changes
  uint8_t step = 0;  // as RagdollIn's: 1 or 2 its death has just begun, 0 alive
  const ge::ragdoll::Shape* shape = nullptr;
  std::span<const ge::core::Vec3> verts;  // world m, as the animation stands it
  std::span<const uint32_t> tris;         // into `verts`
  ge::core::Vec3 origin{0, 0, 0}, up{0, 1, 0}, forward{1, 0, 0};  // world m, unit
  // The game's own speed of the figure (the killing blow's push in it, so the blows before its
  // death are not given again), m/s; else measured.
  bool has_velocity = false;
  ge::core::Vec3 velocity{0, 0, 0};
};

// The directions of `verts`' skin over `tris` (unit; `sign` turns the winding outward).
void ragdoll_normals(std::span<const ge::core::Vec3> verts, std::span<const uint32_t> tris,
                     float sign, std::vector<ge::core::Vec3>& normals);
// The points `b` is made of, into `own`, and how many: a torn piece keeps the whole body's points,
// but only its own bones' are the piece (the rest lie wherever they fell and say nothing of how it
// lies or whether it is still); every point of a whole body.
size_t ragdoll_own_points(const Ragdoll& b, std::array<int32_t, ge::ragdoll::kMaxPoints>& own);

// r_gore: every torn piece drawn from its points (`gore_points`) stepped to `t`, once a frame;
// no more than `most` of them: the oldest past that are dropped, so a piece torn now shows now.
void step_gore_points(Ragdolls& r, const RagdollWorld& world, double t, size_t most);

// The figure `in` this frame: falling, its body stepped to `t`, and `verts` and `normals` (world
// m, `in.verts`' order) set to draw it. False: drawn as the game animates it.
bool ragdoll_points(Ragdolls& r, const RagdollWorld& world, const LimpPoints& in, double t,
                    std::vector<ge::core::Vec3>& verts, std::vector<ge::core::Vec3>& normals);

}  // namespace shooters_edge::client
