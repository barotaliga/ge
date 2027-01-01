// WHAT MOVES IN A QUAKE III ARENA FRAME, SORTED FOR WHOEVER DRAWS IT: the figures, the items lying
// about, the shots in flight and the lights things carry, each already at its place on its path at
// the frame's time. A drawer reads this and the packs; it reads no wire state.
//
// The scene rides the frame's own view (`Q3DemoView::scene`, q3_demo_play.hpp), so a recording and
// a joined match hand the same thing over. It is made by `q3_scene_add`, once an entity of the
// snapshot, and `q3_scene_own` for the player whose eyes the frame is seen through (the snapshot
// lists everyone but that player).
//
//   figures    a player or a corpse: `pose` is ready for the figure's animation
//              (games/shooters_edge/games/q3/defs/q3_figure.hpp; the drawer fills `frame_ms` and
//              keeps a `Q3FigureMemory` an `entity`), `client` picks the look off the frame's names
//              (`DemoState::figures`, `skins`), `own` marks the viewer's (drawn in a mirror or
//              from outside, never from its own eyes)
//   items      `item` is the item table's row (games/shooters_edge/games/q3/defs/q3_items.hpp); one
//   picked up
//              and waiting to come back is hidden, so it is not here
//              `origin` and `angles` are where it rests: every item listed turns and bobs,
//              which is the drawer's to add off the frame's clock
//   shots      a missile or a hook by the `weapon` that threw it, with where it heads
//   lights     a colour 0..1 and a reach in units, at whatever carries it. Every light is given
//              anew each frame as it is in that frame, a short flash with its reach already
//              faded, so a drawer keeps no clock for one
//   effects    what an event left behind and how far through its life it is (`age`, 0 at its
//              first frame to 1 at its end): a weapon's burst where a shot struck, with the
//              mark it leaves on the wall (stamped on the frame it is `fresh`), blood, a
//              rail's line from the muzzle to where it ended, a shotgun's spread, the flash
//              of a player arriving or leaving, a body burst apart, the score that rises
//              over a kill. Made by q3_effects.hpp; a burst's light is in `lights`. `born_ms`
//              is when it began on the scene's clock, for whatever a drawer seeds or times
//              by it
//   lines      a straight shot not yet cut by the world: each of a shotgun's eleven pellets on
//              the frame its spread is fresh, and the lightning of every figure firing it,
//              each frame. `to` is as far as the shot reaches; whoever holds the world cuts
//              it at the first wall or body and puts the weapon's mark or its bolt there.
//              Made by `q3_scene_lines` once the figures and the effects are in
//
// BETWEEN TWO SNAPSHOTS (`q3_scene_glide`): a picture drawn while the newest snapshot is still
// ahead of the clock shows that snapshot's scene moved back towards the one before it, so what
// moves glides at any frame rate. A figure, an item, a prop, a shot and a carried light found in
// both by its entity stands between its two places (a figure's look turned the shortest way round);
// one that is new, that was put somewhere at once (`jump_mark` flipped) or that moved farther than
// `kQ3GlideMost` is drawn where the newest has it. The clocks (`time_ms`, a figure's `now_ms`, an
// item's `back_ms`) are the drawn moment's, and the lightning is laid anew from where its
// figures are drawn. An effect stays where the newest has it and is as old as the drawn moment
// makes it (its `age` scaled back by its life so far), so a fade runs at the picture's rate.
//
// An entity marked not to be drawn is in none of the lists. A light is listed for whatever
// carries one, a door or a lift among them.
//
// ge:summary Quake III Arena's frame sorted into figures, items, props, shots, lights and effects
// ge:keywords q3 scene q3_scene_add q3_scene_own figure item missile light pose drawer seam
// ge:keywords effect burst mark rail blood plum q3_scene_lines pellets lightning-bolt
// ge:keywords q3_scene_glide between-snapshots interpolation smooth glide
// ge:keywords prop second-model mover-model placed-model
// ge:skill shooter render
// ge:test tests/shooters_edge_q3_scene_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "shooter/vec.hpp"
#include "shooters_edge/client/demos/lerp_spans.hpp"
#include "shooters_edge/client/figures/told_death.hpp"
#include "shooters_edge/games/q3/defs/q3_figure.hpp"
#include "shooters_edge/games/q3/defs/q3_state.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::client {

struct MovedBody;  // client/figures/moved_body.hpp

struct Q3SceneFigure {
  int32_t entity = 0;  // the entity's number: the key a drawer remembers a figure by
  int32_t client = 0;  // whose look it wears
  ge::shooter::Vec3f origin{};
  ge::classic::Q3FigureInput pose{};  // all but `frame_ms`
  int32_t weapon = 0;                 // held in the hands; 0 none
  int32_t powers = 0;                 // a bit a power carried (the quad's glow, a flag on the back)
  bool firing = false;
  // The entity's flags as they are: what picks the mark over its head (the connection lost,
  // talking, an award) is read from them.
  int32_t marks = 0;
  // In a team game, on the viewer's own team (the viewer's own figure too).
  bool friend_of_viewer = false;
  bool red_team = false;  // in a team game, on the red team (its quad glows red)
  // Its player's first colour, 0..255 a channel: what a railgun in its hands glows in.
  std::array<uint8_t, 3> glow = {255, 255, 255};
  // ms since a shot left the weapon; 0 in the one scene the shot is new to; -1: none known.
  int32_t fired_ms = -1;
  // The shot's own stamp (when it left the weapon on the clock it was heard by; 0 none known):
  // the scenes glided between two snapshots share the newest's `fired_ms`, so a drawer that throws
  // something once a shot keys it by this, never by the drawn moment.
  int32_t shot_stamp = 0;
  // ms since the muzzle flash began on the drawn clock (-1: none, or not yet): `fired_ms` in a
  // scene as read; between two snapshots it counts from the one the shot is new to, so the flash
  // lasts its time on the screen whatever the snapshot rate; for the viewer's own shot run ahead
  // of the server it counts from the shot on the run ahead's clock (q3_remote).
  int32_t flash_ms = -1;
  ToldDeath death{};  // a film's: how it died and how long ago (client/figures/told_death.hpp)
  // A film's: his expression and his limbs (client/figures/moved_body.hpp); null: as animated.
  std::shared_ptr<const MovedBody> moved = {};
  bool own = false;
  int32_t bob_cycle = 0;  // the viewer's own: its state's stride counter, for the weapon's sway
  // The viewer's own: its last hard landing, when on the scene's clock and how far it dips the
  // view (units, below 0; 0 none), for `q3_land_dip` (games/q3/defs/q3_held.hpp).
  int32_t landed_ms = 0;
  float land_dip = 0;
  // Flips each time the figure is put somewhere at once (a teleporter, a fresh start): a drawer
  // that sees it change stands the figure anew, trailing nothing from before.
  bool jump_mark = false;
  // ms since it used a medkit (Team Arena shows a cross rising through it for half a second);
  // -1: none known.
  int32_t medkit_ms = -1;
  // A player the server sends moving on (a kQ3TrLinearStop line): that line, for a picture drawn
  // past its frame (`q3_scene_run_on`); kind 0 none.
  ge::classic::Q3Trajectory path{};
};

struct Q3SceneItem {
  int32_t entity = 0;
  int32_t item = 0;  // the item table's row
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
  int32_t back_ms = -1;  // ms since it came back for taking; -1: it was not seen to
};

// An item taken from where it lies and coming back (`r_respawns`): where it lay and how it stood,
// and the ms left until it is back by the game's own clock from the pickup seen
// (`q3_return_seconds`).
struct Q3SceneReturning {
  int32_t entity = 0;
  int32_t item = 0;  // the item table's row
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
  int32_t left_ms = 0;
};

// A model of the level's own list standing or riding somewhere: one a map placed, or the second
// model a door, a lift or a platform carries with it (the jets under one that floats).
struct Q3SceneProp {
  int32_t entity = 0;
  int32_t model = 0;  // its place in the level's named models (`DemoState::models`, below 256)
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
  bool moves = false;  // a mover's: it casts no shadow of its own (cg_shadows 2)
};

// A team's base marker (Team Arena's): drawn as a flag's stand, Overload's obelisk or Harvester's
// skull generator by the game the match plays (`Q3Scene::game_type`).
struct Q3SceneBase {
  int32_t entity = 0;
  int32_t team = 0;      // red, blue, or free: the one in the middle
  int32_t state = 0;     // Overload's obelisk: 0 standing, 1 just hit, 2 destroyed
  int32_t health = 255;  // Overload's obelisk: what is left of it, 0..255
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
};

struct Q3SceneShot {
  int32_t entity = 0;
  int32_t weapon = 0;
  bool hook = false;  // a grapple's hook, with its line back to `owner`
  int32_t owner = -1;
  ge::shooter::Vec3f origin{};
  ge::shooter::Vec3f angles{};
  ge::shooter::Vec3f velocity{};  // units a second
  ge::shooter::Vec3f launch{};    // units a second: the way it left, kept while it arcs
  bool resting = false;           // it lies where it stopped
  int32_t team = 0;               // a mine's: the side of whoever laid it
  int32_t model = 0;  // Quake II's hook (classic remix): its numbered model, on its own cable
};

// A beam the server places (a laser): a straight line from `from` to `to`.
struct Q3SceneBeam {
  int32_t entity = 0;
  ge::shooter::Vec3f from{};
  ge::shooter::Vec3f to{};
};

struct Q3SceneLight {
  int32_t entity = 0;
  ge::shooter::Vec3f origin{};
  std::array<float, 3> colour{};  // 0..1
  float reach = 0;                // units
  // A burst's own light (`entity` -1): its effect's place in the scene's `effects`, whose age it
  // fades by (q3_effect_light_reach); -1 for any other light.
  int32_t effect = -1;
};

enum class Q3EffectKind : uint8_t {
  burst,  // a shot ended here: `weapon` says which burst, `facing` is the wall's (zero: in the air)
  blood,  // a body was struck at `at`: `owner` is whose (-1 unknown)
  rail,   // a rail's line from `at` (the muzzle) to `to`, in `owner`'s colours
  spread,    // a shotgun fired from `at` towards `to`: the pellets scatter by `number`, its seed
  flash,     // a player arrived or left at `at`
  gibs,      // a body burst apart at `at`
  plum,      // `number`, the score, rises from `at` for the one who scored
  pad_puff,  // a jump pad threw someone from `at`: a puff of smoke there
  tracer,    // a bullet's streak from `at` to `to`, `width` units to each side, one frame
  // Team Arena's: a kamikaze's blast at `at` (its waves, its sphere and its light); a shot met
  // an invulnerability sphere at `at`, turned by `angles`; a sphere's holder burst from within
  // at `at` (the sphere swells, then the body flies apart).
  kamikaze,
  shield_hit,
  juiced,
};
// What a burst leaves on the wall it struck.
enum class Q3Mark : uint8_t { none, hole, bullet, burn, energy };

struct Q3SceneEffect {
  Q3EffectKind kind = Q3EffectKind::burst;
  Q3Mark mark = Q3Mark::none;
  bool fresh = false;        // its first frame: a mark is stamped now, once
  bool ball = false;         // a burst with a ball of fire
  bool from_muzzle = false;  // a bullet's burst or blood: `to` is the muzzle it left
  int32_t weapon = 0;
  int32_t slot = 0;    // a bullet's or a cut's from another game's weapon: the slot it is worn in
  int32_t owner = -1;  // the player it is of: a rail's shooter, the one blood is struck from; or -1
  int32_t number = 0;  // a player's flash: 1 arriving, 0 leaving
  int32_t born_ms = 0;  // when it began, on the scene's clock
  // A rail in its shooter's two colours, 0..1: the core in `colour`, the ring round it and the
  // mark it leaves in `colour2`. The rail's own burst carries the pair too. White when unsaid.
  std::array<float, 3> colour = {1, 1, 1};
  std::array<float, 3> colour2 = {1, 1, 1};
  float mark_radius = 0;  // units
  float width = 0;        // a tracer's, units to each side of its line
  float age = 0;          // 0 new .. 1 gone
  float light_reach = 0;  // units at its light's brightest; 0: it casts none
  ge::shooter::Vec3f at{};
  ge::shooter::Vec3f to{};
  ge::shooter::Vec3f facing{};
  ge::shooter::Vec3f angles{};  // a sphere's hit: how it is turned (pitch, yaw, roll)
};

struct Q3SceneLine {
  int32_t weapon = 0;  // the shotgun's pellet, the lightning gun's bolt or a grapple's line
  int32_t owner = -1;  // who fired: the line passes through nobody else's body before theirs
  ge::shooter::Vec3f from{};
  ge::shooter::Vec3f to{};
  bool struck = false;  // told as cut short by what it met: a lent bolt, whose rules traced it
  bool cable = false;   // the hook's line is Quake II's cable, the shared effects' to draw
  bool fire = false;    // a lent flamethrower's stream in the lightning gun's place, not a bolt
};

struct Q3Scene {
  int32_t time_ms = 0;
  // cg_smoothClients: a player sent moving on is drawn where its line has it at `time_ms`; false:
  // where it was sent from (the line's start), as a player sent resting is.
  bool runs_on = false;
  std::vector<Q3SceneFigure> figures;
  std::vector<Q3SceneItem> items;
  std::vector<Q3SceneReturning> returning;  // taken items coming back, by the pickups seen
  std::vector<Q3SceneProp> props;
  std::vector<Q3SceneBase> bases;
  int32_t game_type = 0;        // g_gametype, which says what a base is drawn as
  int32_t obelisk_down_s = 10;  // g_obeliskrespawndelay: how long a destroyed obelisk is down
  std::vector<Q3SceneShot> shots;
  std::vector<Q3SceneBeam> beams;
  std::vector<Q3SceneLight> lights;
  std::vector<Q3SceneEffect> effects;
  std::vector<Q3SceneLine> lines;
  // Another game's weapons in the slots (the server's `sv_wear`, its system info), drawn as their
  // own (q3_worn_things.hpp); null: Quake III Arena's own.
  const server::Q3Wear* wear = nullptr;
};

// `e` of a snapshot at `scene.time_ms` put in the list its kind belongs to (none: a trigger, an
// event, anything hidden). A mover's brushes stay the shared state's (`DemoState::entities`);
// what it carries of the level's named models is a prop, one a model.
void q3_scene_add(Q3Scene& scene, const ge::classic::Q3EntityState& e);
// The viewer's own figure, off the player state (nothing while watching without a body).
void q3_scene_own(Q3Scene& scene, const ge::classic::Q3PlayerState& own);
// The scene's `lines`, from its figures and its effects as they stand. A figure's line starts
// at its standing eye (a crouched one's is drawn from there too).
void q3_scene_lines(Q3Scene& scene);
// A standing body's box about its place (units), as a line is cut by it.
inline constexpr float kQ3BodyMins[3] = {-15, -15, -24}, kQ3BodyMaxs[3] = {15, 15, 32};
// How far along `from` to `to` a line first meets a standing body's box about `origin` (mins
// and maxs about it), 0 to 1; 1: it passes the box by. A line that starts inside meets it at 0.
float q3_line_meets_box(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to,
                        const ge::shooter::Vec3f& origin, const float mins[3], const float maxs[3]);

// `scene` drawn `late_ms` past its frame: each other player sent moving on put where its line has
// it then (it stops at the line's end), and the lines laid anew; nothing moves unless `runs_on`.
void q3_scene_run_on(Q3Scene& scene, int32_t late_ms);
// The viewer's own lightning laid `truth` of the way from where the server last had it aim (its
// figure's look in the snapshot, 0) to where the view looks now (`view`, pitch yaw roll, 1), each
// angle turned the shortest way round; 0 leaves the line as it is.
void q3_scene_true_bolt(Q3Scene& scene, const ge::shooter::Vec3f& view, float truth);

// How far an effect's light reaches at its age: whole for the first half of its life, then
// falling to nothing at its end. A drawer that plays the effect at `pace` (its material's clock
// rate, br::Material::pace) ages its light as fast, so the light ends with what is drawn; pace 1
// is the effect's own life.
float q3_effect_light_reach(const Q3SceneEffect& e, float pace = 1);

inline constexpr float kQ3GlideMost = 256;  // units: a thing that moved farther is not between
// `scene` (a copy of the newer snapshot's) moved back towards `from` (the one before it): drawn
// `f` of the way from `from` to itself, 0..1.
// With `before` (the scene before `from`'s) and `next` (the one after `scene`'s) a figure runs on
// the curve through the ones it glides out of and into (demo_lerp.hpp's THE CURVE).
void q3_scene_glide(const Q3Scene& from, float f, Q3Scene& scene, const Q3Scene* before = nullptr,
                    const Q3Scene* next = nullptr, const LerpSpans& spans = {});

}  // namespace shooters_edge::client
