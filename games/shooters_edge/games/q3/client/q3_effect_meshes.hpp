// QUAKE III ARENA'S EFFECTS IN THE CLASSIC PICTURE: what a frame's scene lists beyond its
// entities (q3_scene.hpp's `effects` and `lines`) and what a missile leaves behind it, turned
// into meshes for the things' drawer (q3_things.hpp) to hand the picture with its own.
//
// - **A burst** where a shot ended: a ball of fire (a grenade's, a rocket's, the BFG's) is a
//   picture facing the eye, sixteen units off the wall, growing from 30 units to 72 a side's
//   half while it thins from a third solid to nothing; the others are a small model turned to
//   the wall (the bullet's flash, the plasma's and the rail's ring), drawn by the burst's own
//   material on a clock that starts with it.
// - **Blood**: a picture 24 units to a side's half, turned at random. The viewer's own (the
//   scene's `owner` is the figure marked `own`) is seen through a mirror or a portal alone.
// - **A rail**: one strip from where it ended to the muzzle, six units to each side and lying
//   lower than the shot went (twelve units at the muzzle, eight at the end), in the scene's
//   `colour` for it (its shooter's first), fading to nothing over its life.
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
// - **Marks and shadows** (q3_marks.hpp): a burst stamps its mark on the wall on its first
//   frame in the effect's `colour2` (a rail's hole in its shooter's second colour; white for
//   every other), a pellet a bullet's dent where it met a wall, and a shadow lies under every
//   figure the things' drawer says stands in the frame.
//
// - **A body burst apart** (q3_gibs.hpp): ten pieces thrown on the frame the scene lists the
//   burst as fresh, each a model stepped through the map every frame of its five to eight
//   seconds; in clear flight it drips blood (a picture every 150 ms that grows from 16 units to
//   36, sinks 40 and clears over two seconds), and the first surface it strikes takes a stain 16
//   to 47 units to a side's half. In the modern look a drip's rim rests on the ground under it:
//   sunk through it, the ground cuts the picture along a straight line.
// - **The score over a kill** (q3_plum.hpp): kept from the frame the scene lists it as fresh
//   for its four seconds, a picture a digit; one scored within 20 units of the height of the
//   one before starts 20 lower, so two at once do not cover each other.
//
// AN EFFECT BEGINS ONCE. A scene lists an effect as fresh in every picture drawn from the
// snapshot that brought it: one picture, several between two snapshots, or the same one again
// while a demo is held still. What an effect starts here (its mark, the pieces of a body, a
// score, a pellet's burst) starts in the first picture that lists it fresh and in no later one:
// a fresh effect the picture before listed too, told by what it is, whose, when it was born
// and where, has begun already. A burst's material runs on a clock from when the effect was
// born (never ahead of the picture's own moment). A clock that ran back drops the pieces in
// flight.
//
// A picture and a strip are turned to the eye, so a frame that also draws a view through a
// portal holds each twice, once a view. Chance (a burst's turn, a puff's) is a number made from
// the effect's own place, so a frame drawn twice is the same picture.
//
// ge:summary Quake III's bursts, blood, rails, bolts, teleport flashes and smoke as meshes
// ge:keywords q3 effects q3-effect-meshes burst explosion blood rail-core lightning-bolt crackle
// ge:keywords teleport-flash smoke-puff trail pellet q3_strip q3_line_cut q3_ball_look sprite
// ge:keywords gibs blood-drip q3_drip_look score-plum
// ge:skill render shooter classic
// ge:test tests/shooters_edge_q3_effect_meshes_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>

#include "bsp/app/material_draw.hpp"
#include "bsp/trace.hpp"
#include "shooter/vec.hpp"
#include "shooters_edge/app/gib_blood.hpp"
#include "shooters_edge/classic/app/q3_fx_switches.hpp"
#include "shooters_edge/client/world/world_things.hpp"
#include "shooters_edge/games/q3/client/q3_demo_fx.hpp"
#include "shooters_edge/games/q3/client/q3_gibs.hpp"
#include "shooters_edge/games/q3/client/q3_marks.hpp"
#include "shooters_edge/games/q3/client/q3_model_meshes.hpp"
#include "shooters_edge/games/q3/client/q3_plum.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/client/q3_thing_read.hpp"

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
// A shotgun's smoke: one size, thinning; far smaller and fainter in the modern look.
Q3PictureLook q3_muzzle_smoke_look(float age, bool modern);
// Where a shotgun's smoke born at `from` hangs `age_ms` later: it rises.
ge::shooter::Vec3f q3_muzzle_smoke_at(const ge::shooter::Vec3f& from, int32_t age_ms);
Q3PictureLook q3_drip_look(float age);  // blood dripped from a piece of a body

// A mote that drifts as it thins, a bubble risen from what passed under water or a ring wound
// round a rail: where it starts, how it drifts (units a second) and how long it lasts.
struct Q3Mote {
  ge::shooter::Vec3f at, drift;
  int32_t life_ms = 0;
};
// The bubbles along `from` to `to`, one every `spacing` units from a start the `seed` picks
// within the first space; each drifts a little and rises.
std::vector<Q3Mote> q3_bubbles_along(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to,
                                     float spacing, uint32_t seed);
Q3PictureLook q3_bubble_look(float age);  // one size, thinning
// The rings wound round a rail from `from` (its muzzle) to `to` with `cg_oldRail` 0: one every
// other step of 5 units from 20 out, each turned a tenth of a turn on from the last round the
// line, 4 units out from it and drifting outward, the farther ones lasting longer.
std::vector<Q3Mote> q3_rail_rings(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to);
// A spark thrown off a plasma ball at `origin` turned by `angles` (its own forward, left and up)
// with `cg_oldPlasma` 0, each frame: from just off the ball, flung mostly up and ahead, a tenth as
// fast in water (`wet`), falling under gravity for 600 ms; `seed` picks its way.
Q3Mote q3_plasma_spark(const ge::shooter::Vec3f& origin, const ge::shooter::Vec3f& angles,
                       uint32_t seed, bool wet);
// Where a mote that `falls` is `age_ms` after it started.
ge::shooter::Vec3f q3_mote_at(const Q3Mote& mote, int32_t age_ms, bool falls);

// Where a line ends: at the first wall (by `world`; null: no world is asked) or the first of
// the scene's living figures that is not `owner`'s.
struct Q3LineCut {
  ge::shooter::Vec3f end;
  ge::shooter::Vec3f facing;  // off the wall it met; zero in the air or on a body
  bool wall = false, body = false;
};
Q3LineCut q3_line_cut(ge::bsp::BrushTracer* world, const Q3Scene& scene, const Q3SceneLine& line);

// A picture `radius` to each side, turned `degrees` in its own plane, facing `eye`: one mesh of
// four vertices added to `list`. `tall` times `radius` above and below (negative: upside down).
void add_q3_picture(ge::classic::app::Q3MeshList& list, const ge::bsp::app::SceneEye& eye,
                    const ge::shooter::Vec3f& at, float radius, float degrees,
                    ge::bsp::app::PlacedMesh mesh, float tall = 1);

// A rocket's burst played as a film of pictures with `cg_oldRocket` 0: which of its frames shows
// `age_ms` after it began (-1: it is over), and its half width and half height then.
inline constexpr int32_t kQ3RocketFilmFrames = 23;
struct Q3FilmFrame {
  int32_t frame = -1;
  float half_wide = 0, half_tall = 0;
};
Q3FilmFrame q3_rocket_film(int32_t age_ms);

// `map`'s solids and liquids as brushes a trace sweeps, where it stores none (version 29); null: it
// stores its own.
std::unique_ptr<ge::bsp::Map> q3_effect_solids(const ge::bsp::Map& map);

class Q3EffectMeshes {
 public:
  // At the world's read: the effects' models and materials join the read's scene.
  void read(const ThingsRead& r);
  // The most a frame's effects come to.
  Q3ThingSize room() const { return room_; }

  // A frame's turn, in this order: `begin`; a `muzzle` for each weapon the things' drawer hung
  // in a figure's hands and a `stands` for each figure that casts a shadow (`yaw`: the way its
  // legs face, degrees); then `add`.
  void begin(const Q3Scene& scene);
  // Everything still in the air let go (smoke, pieces, cases, scores): a jump in time. The marks
  // on the walls stay.
  void forget();
  void muzzle(int32_t client, const std::array<float, 3>& at);
  // Where that put `client`'s this frame (map units); false: nowhere, no gun of his was drawn.
  bool muzzle_of(int32_t client, float at[3]) const;
  void stands(const ge::shooter::Vec3f& origin, float yaw);
  // A body the game burst at `at` this frame came apart as the figure it was, drawn by the
  // things' drawer (q3_fallen.hpp): its burst throws its blood and none of the game's pieces.
  void torn(const ge::shooter::Vec3f& at) { torn_.push_back(at); }
  // One a film says was blown apart (Q3SceneFigure::death), before `add`: torn as a body of its
  // own, or these pieces, flown from that moment on in even steps whatever frames were drawn.
  void told(const Q3SceneFigure& figure);
  // A piece of such a body flying through `at` as a drip is due (Q3Fallen::drips).
  void bleeds(const ge::shooter::Vec3f& at) { bled_.push_back(at); }
  // A figure (by its entity) running or running backwards under haste, standing at `origin`: a
  // puff at its feet every tenth of a second, widening and thinning over half a second.
  void hurries(int32_t entity, const ge::shooter::Vec3f& origin);
  // v_deathcam: the skull (else the brain) of the newest burst within `reach` units of `near`, as
  // the last frame drew it: where (map units), how it lies (the map's angles, degrees) and whether
  // it turns as it flies. False: none.
  bool skull_near(const ge::shooter::Vec3f& near, float reach, ge::shooter::Vec3f& at,
                  ge::shooter::Vec3f& angles) const;
  // The thrown pieces as a slime meets them this frame, after `add` (ThingsDrawn::touches).
  void touches(std::vector<FigureBox>& out) const;
  // The pace `e` is played at: a rocket's or a grenade's fireball at its material's
  // (br::Material::pace), so it and its light end sooner; 1 for anything else.
  float pace(const Q3SceneEffect& e) const;
  // The scene's effects and lines and the smoke kept from earlier frames, added to `list`
  // while they fit in `most`.
  void add(const ThingsFrame& f, const Q3Scene& scene, const ge::classic::app::Q3FrameEyes& eyes,
           ge::classic::app::Q3MeshList& list, const ge::bsp::app::MeshRoom& most);

 private:
  static constexpr float kNoFloor = -1e9f;
  // What outlives the frame that made it: a pellet's burst or blood, a puff of smoke, a drip.
  struct Kept {
    Q3SceneEffect shown;  // `age` is worked out each frame
    int32_t born_ms = 0, life_ms = 0;
    float full = 0;          // a puff's size at its end; 0: not a puff
    bool drip = false;       // blood from a piece of a body
    float floor = kNoFloor;  // a drip's in the modern look: the ground under where it began
    bool muzzle = false;     // a shotgun's smoke: one size, rising as it thins
    bool still = false;      // a jump pad's smoke: one size, standing where it was thrown from
    bool haste = false;      // haste's puff at the feet: solid at first, widening as it clears
    bool nail = false;       // a nail's trail: the smoke's growth, in its own material
    bool mote = false;       // a bubble or a rail's ring, drifting by `drift` as it thins
    int32_t mote_material = -1;
    float mote_radius = 0, mote_alpha = 1;  // its alpha when new, 0..1
    bool mote_falls = false;                // under gravity
    bool film = false;                      // a rocket's burst played as pictures
    float film_roll = 0;                    // degrees the film is turned in its own plane
    std::array<uint8_t, 3> mote_rgb{255, 255, 255};
    ge::shooter::Vec3f drift{};
  };
  struct Plum {
    int32_t score = 0, born_ms = 0;
    ge::shooter::Vec3f from{};
  };
  struct Draw;
  void keep(const Kept& kept);
  void trails(const Q3Scene& scene);
  void begins(const Q3Scene& scene);
  void thrown(const Q3Scene& scene);
  void fall(const ge::bsp::Map& map);
  void bring(const ge::bsp::Map& map, Q3Gib& gib, int32_t to_ms, bool sticks);
  void fall_told(const ge::bsp::Map& map);
  void effect(Draw& d, const Q3SceneEffect& e, int32_t born_ms);
  void puff(Draw& d, const Kept& kept);
  void bubbles(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to, float spacing);
  void rail_rings(const Q3SceneEffect& rail);
  void plasma_sparks(const Q3Scene& scene);
  void wet_bubbles(const ge::shooter::Vec3f& from, const ge::shooter::Vec3f& to);
  void drip(Draw& d, const Kept& kept);
  void keep_drip(const ge::shooter::Vec3f& at, int32_t born_ms, int32_t life_ms);
  // The blood of a body burst apart in the modern look (r_blood_gibs; q3_effect_meshes_kept.cpp):
  // thrown at `at` with its pieces, then each blob's specks and its stain where it lands, a
  // ceiling's drops falling on after.
  void gib_blood(const ge::shooter::Vec3f& at);
  void gib_blood_fall(const ge::bsp::Map& map);
  void stick(Q3Gib& gib, const Q3GibStep& step, const ge::shooter::Vec3f& was_v);
  void hold(const ge::bsp::Map& map, Q3Gib& gib);
  void line(Draw& d, const Q3SceneLine& line, bool begins);

  bool gibs_hidden_ = false;      // cl_gibfilter: no piece of a body, nor what it bleeds
  ge::classic::Q3FxSwitches on_;  // the player's, as the frame being added has them
  bool modern_ = false;           // the frame being added is the modern look's
  Q3SharedFx shared_;             // what the shared effects draw in place of ours this frame
  Q3Thing bullet_, ring_, teleport_, crackle_;
  bool has_bullet_ = false, has_ring_ = false, has_teleport_ = false, has_crackle_ = false;
  struct Materials {
    int32_t bullet = -1, grenade = -1, rocket = -1, bfg = -1, plasma = -1, rail = -1;
    int32_t blood = -1, core = -1, bolt = -1, teleport = -1, smoke = -1, drip = -1;
    int32_t muzzle_smoke = -1, tracer = -1, bubble = -1, rings = -1, haste = -1, beam = -1;
    int32_t nail = -1;  // a nail's trail
    std::array<int32_t, kQ3RocketFilmFrames> film{};
    // The pace a rocket's and a grenade's fireball play at (their material's, br::Material::pace):
    // the ball lives that much less long, so its last frame is its end.
    float rocket_pace = 1, grenade_pace = 1;
    std::array<int32_t, kQ3PlumPictures> digits{};
  } materials_;
  std::array<Q3Thing, kQ3GibParts> gib_models_;
  std::array<bool, kQ3GibParts> has_gib_{};
  Q3ThingSize model_size_, gib_size_, room_;
  // Where the map stores no brushes (Quake's, the things lent to it): its solids and liquids as
  // brushes, for what bounces, is cut by a wall or bubbles under water; null: it has its own.
  std::unique_ptr<ge::bsp::Map> solids_;
  std::unique_ptr<ge::bsp::BrushTracer> world_;  // over `solids_`, else `traced_`
  const ge::bsp::Map* traced_ = nullptr;         // the frames' own map
  std::vector<Kept> kept_;
  std::vector<Q3Gib> gibs_;
  struct ToldGibs {  // one of a film's blown apart
    int32_t entity = 0, born_ms = 0, seen_ms = 0;
    uint32_t seed = 0;
    bool here = false;  // this frame has it
    std::vector<Q3Gib> gibs;
  };
  std::vector<ToldGibs> told_;
  int32_t gib_serial_ = 0;                // the last thrown's
  std::vector<ge::shooter::Vec3f> torn_;  // this frame's bursts torn from their figures (`torn`)
  std::vector<ge::shooter::Vec3f> bled_;  // this frame's drips off torn pieces (`bleeds`)
  double gib_blood_ = 0;  // r_blood_gibs as the frame has it (0: the classic picture, r_blood off)
  struct GibFlight {
    effects::GibDrop drop;
    int32_t from_ms = 0, seen_ms = 0;  // when it left, when its specks were last shown
    uint32_t seed = 0;
    bool specks = true;  // it shows specks in flight
  };
  std::vector<GibFlight> gib_flights_;
  static constexpr float kUnknownFloor = -1e30f;
  struct GibDropping {  // a drop falling from a ceiling's stain
    ge::shooter::Vec3f at{};
    int32_t from_ms = 0, seen_ms = 0;
    float floor_z = kUnknownFloor;  // the floor it falls onto, found when it starts to fall
    ge::shooter::Vec3f floor_up{0, 0, 1};
  };
  std::vector<GibDropping> gib_dropping_;
  std::vector<Q3Gib> shells_;                        // thrown from a breech, lying about
  std::unordered_map<int32_t, int32_t> shelled_ms_;  // a shooter's entity: its last shot's clock
  std::unordered_map<int32_t, int32_t> hasted_ms_;   // a hastened figure: when its next puff is due
  std::vector<Plum> plums_;
  float plum_height_ = -1e30f;                     // where the last score was scored
  std::unordered_map<int32_t, int32_t> trail_ms_;  // a missile's entity: the clock of its last puff
  std::unordered_map<int32_t, std::array<float, 3>> muzzles_;
  Q3Marks marks_;
  std::vector<Q3Marks::Stands> standing_;
  int32_t now_ms_ = 0;
  int32_t stamped_ms_ = INT32_MIN;  // the moment of the last frame added
  // A fresh effect by what tells it from every other.
  struct Begun {
    Q3EffectKind kind = Q3EffectKind::burst;
    int32_t owner = -1, born_ms = 0;
    ge::shooter::Vec3f at{};
    bool operator==(const Begun&) const = default;
  };
  std::vector<Begun> begun_, listed_;  // the fresh effects of the frame before, and this one's
  std::vector<uint8_t> starts_;        // an effect of this frame's scene: 1 when it begins now
};

}  // namespace shooters_edge::client
