// WHAT THE WINDOW THROWS INTO THE WORLD EACH FRAME: the game's effects (app/effects.hpp) read off
// what the listen server did, for the world pass (world_draw.hpp) to draw. Presentation only: it
// reads the server's state and the view's record of it (present.hpp's missiles and blasts) and
// writes nothing back.
//
// - A missile that flew since the last frame lays its trail over the stretch it flew (a rocket's
//   or a grenade's embers and smoke) and a rocket glows as it goes.
// - An explosion the mod announced bursts once and lights the walls while its light fades.
// - A campaign's temporary entities and particle bursts (Listen::effects): a shot's or a spike's
//   hit sparks back toward the eye, blood falls, a teleport flares, lava splashes, a beam lights
//   and sparks where it ends.
// - A PLAYER'S WARP (warps.hpp): one leaving (a teleport's near end) is drawn where he stood,
//   crumbling from his back to his face as the ash the wind takes is thrown off where the cut
//   passes (app/effects.hpp's dust); one arriving (a spawn, a respawn, a teleport's far end) is
//   blown in as ash from ahead of him, each flake on a way of its own landing on his skin as it
//   appears there (FxState::models), whole after kArriveS. The local player's own arrival throws
//   no ash and keeps the weapon whole (`held_shown` 1); only his view's edges are touched
//   (`arrival_s`, r_arrival). Out of a teleporter at a DRY end he is BUILT, feet first, of glowing
//   flakes (render/assemble.hpp), a lamp in his middle, his own weapon too (`held_built_s`); by its
//   WATER he only splashes (world_fx_portals.cpp). Off (`FxSwitches::warps`: r_warps,
//   modern look), he is there or gone at once in the teleport's fog (a campaign's program's own).
// - THE SCREEN'S BLEND: the liquid round the eye (the player's `waterlevel` and `watertype`), and
//   a hit's flash, fading: in a campaign off the blows the program reported (Listen::blows: the
//   blood red, what the armour took a duller amber), in a match off the health lost.
//
// - THE HELD WEAPON'S FIRE: each shot's flame and sparks, no smoke, from the barrel in the
//   world (app/muzzle.hpp, each weapon's row at its gun's size), under r_muzzleflash_smoke.
//
// THE GAME'S FILES' EFFECTS (engine/particles/effect.hpp, `FxState::book`): an effect a file
// `particles/<any>.fx` in the game's files defines by one of these names is thrown in place of
// the classic one of that name (the classic look, or the modern with that enhancement off), in
// map units, its light as strong as the classic light that far reaching: `explosion` (its specks,
// its light and the sprite), `gunshot` (a pellet's hit, once a pellet), `spike` (a nail's, once a
// nail), `blood` (once a drop), `teleport`, `lava`, `rocket_trail` and `grenade_trail` (each
// frame's stretch). A hit's way is toward the eye; a burst's floor the one under it.
//
// THE ENHANCED WEAPON EFFECTS (app/weapon_fx.hpp), each under its classic-enhance switch in the
// modern look (`fx_switches`; off, or the classic look: the classic effects above):
// - r_explosions: an explosion is a layered fireball of the engine's (its billows, its smoke, the
//   classic's ember ball, its light white-hot then orange), drawn by the explosions' pass.
// - r_trails: a rocket burns a short flame out of its motor and lays fire into smoke that spreads;
//   a grenade trails pale smoke and its painted ends light the room a faint red (grenade_glow).
// - r_beams: the arc gun's beam is the engine's bolt (render/beam.hpp) in the game's one look
//   (app/weapon_fx.hpp's bolt_look), held while the program keeps sending it, the brightest light
//   in the room along it (bolt_lights), its root on the gun's own muzzle for the player's own;
//   blue-white sparks and a scorch where it lands.
// - r_hits: a hit tears debris, no smoke, off the face it hit (the map's triangle the round's
//   line crosses there: its normal, its texture's surface class (engine/detail), its light).
//
// Every burst draws on its own seed from a counter, so the same run throws the same sparks.
//
// ge:summary The window's effects each frame: trails, explosions, their lights, the screen's blend
// ge:keywords world-fx effects trail rocket-trail explosion dynamic-light screen-blend hurt-flash
// ge:keywords underwater medium step_fx fx-state temp-entity gunshot spike teleport-splash beam
// ge:keywords held-fire muzzle-fire fire_held load_held_fire fx_switches held-beam arrival_s
// ge:keywords r_trails r_hits r_decals marks scorch bullet-hole burns mark_burns r_arrival
// ge:keywords pointparticles trailparticles named-effect warp spawn-effect teleport-effect
// ge:keywords respawn ghost materialize dematerialize player_dust dust ash held_shown
// ge:keywords built_warp building_light dry-pad fx_scene demo-effects load_effects particles-fx
// ge:skill render shooter
#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "bsp/light_probe.hpp"
#include "camera/pose.hpp"
#include "camera/subject.hpp"
#include "core/prng.hpp"
#include "detail/debris.hpp"
#include "detail/decals.hpp"
#include "detail/surfaces.hpp"
#include "particles/effect.hpp"
#include "render/beam.hpp"
#include "render/beams.hpp"
#include "render/dof.hpp"
#include "render/explosions.hpp"
#include "render/gas_globe.hpp"
#include "render/haze.hpp"
#include "render/mark_fire.hpp"
#include "render/marks.hpp"
#include "render/orb.hpp"
#include "render/strand.hpp"
#include "render/strike.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/app/gib_blood.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/app/monster_fx.hpp"
#include "shooters_edge/app/muzzle.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/client/chat/place_names.hpp"
#include "shooters_edge/client/effects/chain.hpp"
#include "shooters_edge/client/effects/creature_fx.hpp"
#include "shooters_edge/client/effects/hook_cable.hpp"
#include "shooters_edge/client/effects/shells.hpp"
#include "shooters_edge/client/effects/thrown_fire.hpp"
#include "shooters_edge/client/figures/model_lerp.hpp"
#include "shooters_edge/client/held/own_beam.hpp"
#include "shooters_edge/client/held/own_shots.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/remix/both_palettes.hpp"
#include "shooters_edge/client/tv/xray.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view_jolt.hpp"
#include "shooters_edge/client/view/warps.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/view/hand.hpp"

namespace ge::bsp::app {
struct FrameFog;
}

namespace shooters_edge::client {

struct Q3Scene;    // a game module's own (games/q3/client/q3_scene.hpp)
struct DemoState;  // demo.hpp
struct GameScene;  // any other game's (client_module.hpp)
struct ThingsRead;
class WorldThings;
struct ThingsHead;

// The enhanced effects asked for (all off: the classic effects).
struct FxSwitches {
  bool muzzles = false, explosions = false, trails = false, beams = false, hits = false;
  int explosions_bend = 2;  // r_explosions_bend: 0 the struck surface, 1 the level, 2 bodies too
  double smoke_speed = 1;   // r_explosions_smoke_speed: how fast a blast's smoke clears, 1 as made
  float flakes = 1;     // the share of its flakes a body built at a dry pad throws (r_particles)
  bool warps = false;   // r_warps: a player's teleport and spawn as dust (warps.hpp)
  double arrival = 0;   // r_arrival under r_warps: the own arrival's warp of the view, 0 none
  bool decals = false;  // r_decals: the marks the weapons leave (scorches, holes, the bolt's burns)
  // r_flares, r_bubbles: the pack's flare and bubble sprites drawn as the engine's (the models'
  // `prepare_models`, through classic-enhance's replacement table).
  bool flares = false, bubbles = false;
  // r_missiles: the monsters' missiles, spit and splashes in the modern look (app/monster_fx.hpp);
  // off, the classic specks.
  bool monsters = false;
  bool powerups = false;  // r_powerups: powers and their carriers changed by them
  // r_blood: a body hit sprays blood by the weapon (app/weapon_fx.hpp's `blood_spray`) and paints
  // the walls and floor near (`splatter`); off, the classic specks.
  bool blood = false;
  // r_blood_time: how long its marks stay, s (< 0: until their place is needed).
  double blood_life_s = 120;
  // r_blood_amount: how much a body bleeds, 1 as drawn (0: none).
  double blood_amount = 1;
  // r_blood_gibs: the blood a body bursting apart throws, 1 a body's own (world_fx_blood.cpp).
  double blood_gibs = 1;
  // v_ragdoll: the dead fall as bodies and tear into their own pieces (world_fx_corpses.cpp).
  bool ragdolls = false;
  // r_respawns: an item about to come back drawn as a blue hologram filling in to solid
  // (shooters_edge/classic/enhance/hologram.hpp); off, it appears at once.
  bool respawns = false;
  // r_shells: the guns throw out their spent cases (shells.hpp); off, none.
  bool shells = false;
  // The grenades drawn are our bombs (`Picture::own_things`): under r_trails a fuse burns behind
  // each (`fuse_end`, client/held/fuse.hpp) in place of the smoke.
  bool own_things = false;
  bool gibs_hidden = false;  // cl_gibfilter (either look): the pieces hidden lay no blood trail
  // r_muzzleflash (either look): 1 every gun's flash lights the room, 2 the others' alone (the own
  // is the hand's: main.cpp), 0 none, a monster's neither.
  int muzzle_flash = 1;
  // r_player_signs, r_carrier_mark (either look): the signs over players' heads (signs.hpp).
  SignSwitches signs;
  // r_lerpmodels, r_lerpmove (either look): the models drawn between their frames (model_lerp.hpp)
  ModelLerpSwitches lerp;
  // cl_fakeshaft (either look): the own lightning beam turned this share of the way from the
  // server's line to the view's, traced again every frame (`own_beam`); 0 the server's line.
  double fake_shaft = 0;
  // Quake II's own (either look): specks, explosions' balls, lights and guns' fire left out.
  ge::classic::Q2FxSwitches q2;
};
// The switches `picture` asks for: each classic-enhance switch, in the modern look only.
// The explosion is the engine's where classic-enhance's replacement table names `explosion` for the
// pack's explosion sprite (shooters_edge/classic/enhance/replace.hpp), so the table, not this code,
// says so.
FxSwitches fx_switches(const look::Picture& picture);

// An arc gun's beam the program keeps sending: its shot, the beam's owner and when it last came.
struct HeldBeam {
  int entity = 0;
  ge::render::BeamShot shot;   // engine metres
  sh::Vec3f map_from, map_to;  // map units (the classic bolt's segments)
  EffectModel model = EffectModel::bolt2;
  int listed = -1;  // the model list's own instead (the grappling beam's progs/beam.mdl), or -1
  ge::render::BurnTrail trail;  // where its burnt line ends on the wall it lands on
  // Its melt (render/beam.hpp's BeamBurn::melt) and the marks' slot it was pressed in last.
  uint32_t melt = 0;
  int melt_slot = -1;
  uint32_t melt_serial = 0;
  bool across = false;  // the arc across the player's gun's prongs (fx::prong_arc_look)
  bool bfg = false;     // a line from a BFG's ball to what it reaches (fx::bfg_laser_look)
  // A rail trail beam (fx::q2_rail_trail_look, Quake III's rail), drawn in either look: its width
  // or (the spiral) its radius off the axis, m; its colour; its fade, s.
  bool q2_trail = false;
  float trail_m = 0, trail_radius_m = 0, trail_rgb[3] = {1, 0, 0}, trail_fade_s = 1;
  // A laser (Quake II's beam entity): drawn in either look, its width and this frame's colour
  // (one of its four palette shades, picked again every frame) set in `laser_m` and `laser_rgb`.
  bool laser = false;
  float laser_m = 0;
  float laser_rgb[3] = {1, 0, 0};
  bool wet = false;        // its root or its end under water (land_bolt): fx::wet_bolt_look
  double boiled_s = -1e9;  // when it last boiled a line of the water it is in
  double seen = 0;
  // The line the server sent last (map units), the player's own beam turned from it each frame
  // (`own_beam`); the grappling beam (never turned); the server's sparks owed at the turned end.
  sh::Vec3f server_from{0, 0, 0}, server_to{0, 0, 0};
  bool grapple = false;
  bool sparks_due = false;
  // The way it pointed last (map, from its root), and the edge it crossed since (own_beam.hpp's
  // `beam_edge`): the last point on the face it left and the first on the next, engine metres,
  // burnt before this frame's end so its line goes round the corner unbroken.
  sh::Vec3f was_dir{0, 0, 0};
  bool was = false;
  int edges = 0;
  double edge_at[2][3] = {}, edge_n[2][3] = {};
};

// A chain's links placed (client/effects/chain.hpp): the links from `from` to `to` (map units) into
// `out`, numbered down from `entity`.
void place_chain(const sh::Vec3f& from, const sh::Vec3f& to, const Chain& c, ge::core::Rng& roll,
                 int& entity, std::vector<Placed>& out);
// The own beam turned to the aim each frame: client/held/own_beam.hpp (cl_fakeshaft).

// A beam entity the rules show this frame (Quake II's beam render bit: a laser): from its origin
// to its far end in map units, its width in units and four palette indices, low byte first.
struct SceneBeam {
  int entity = 0;
  sh::Vec3f from, to;
  int width = 4;
  uint32_t colours = 0;
};
inline constexpr int kBeamRender = 128;  // Quake II's render bit for a beam entity (a laser)
// The beam rows shown (world_lasers.cpp), by the rules of a game played here or by the stream of
// one joined or recorded, and each drawn as a held beam this frame.
void scene_lasers(const Listen& l, std::vector<SceneBeam>& out);
void scene_lasers(const DemoState& s, std::vector<SceneBeam>& out);
void laser_beams(const std::vector<SceneBeam>& beams, uint32_t seed,
                 const std::vector<uint8_t>& palette, double t, std::vector<HeldBeam>& out);

// THE MARKS (r_decals, the modern look): engine/detail's decals pressed onto the map's own faces
// (the world model's, sky and liquids left out, made into receivers once a map): a blast's scorch
// where it went off against a surface (render/explosion.hpp's `scorch_of`, its embers glowing for
// a second and a half), a bullet hole where a round hit a face, the bolt's burns where it lands
// (render/beam.hpp's `beam_burns`: the line it traces as it sweeps, the wall melting where it is
// held). Kept in a pool of kMarks, the oldest reused; drawn as the
// beams' pass's burns (soot and ember) through the decal masks' atlas (render/marks.hpp).
inline constexpr uint32_t kMarks = 256;
// The glowing marks' lights (render/marks.hpp's mark_glows): at most this many a frame, each this
// bright at a level of 1 (the lightmaps' units).
inline constexpr int kMarkGlowLights = 6;
inline constexpr double kMarkGlowGain = 3;
// THE WOUNDS (r_decals): where a round struck a body, a hole with blood splattered round it,
// pinned to the body's own triangle there (body_triangles, the point's place on it), so it rides
// the figure's frames and turns; drawn each frame as specks lit by the room. A body keeps
// kWoundsEach, the oldest let go; all are gone when it comes back to life (a respawn).
inline constexpr size_t kWoundsEach = 24, kWoundsAll = 192;
inline constexpr float kWoundReachU = 64;  // a hit this near a body's origin is on it, units
struct Wound {
  int entity = 0;
  uint32_t tri = 0;    // its triangle of the body's skin
  float a = 0, b = 0;  // its place on it (barycentric, from its first corner)
  uint32_t seed = 0;   // its splatter
  float size = 1;      // the splatter's spread: a burst of drops, a share more
  // Its blood on the skin (r_blood, render/morph.hpp's MorphWound): where it sits in the body's
  // rest frame (body_rest), the soaked patch's radius and how far its blood runs down at most (m),
  // when it was struck, and whether it is where a round came out (bigger, more blood).
  float rest[3] = {0, 0, 0};
  bool has_rest = false;
  float stain = 0.06f, run = 0.3f;
  double born = 0;
  bool exit = false;
};
// How a blow wounds (`wound`): through the body (a nail: an exit wound where it came out), and
// its wounds' soaked patch and run (m).
struct WoundCut {
  bool through = false;
  float stain = 0.06f, run = 0.3f;
};
inline constexpr double kExitMinM =
    0.08;  // a line through less body than this has no way out  // boxes: the hole about half
// The faces the marks are pressed onto: the mesh and its receivers (which point into it), kept
// together.
struct MarkFaces {
  ge::detail::TriMesh mesh;
  ge::detail::Receivers receivers;
  ge::bsp::LightProbe probe;  // the map's light under a point, for each mark's
};
inline constexpr double kBeamHoldS = 0.2;  // a beam not sent again for this long is let go

// A light that fades (engine/particles' Glow) and when it was lit: a scripted effect's, a hot
// hole's, a rail's.
struct LitGlow {
  ge::particles::Glow glow;
  double born = 0;
  double level = 0;  // how bright at first; 0: by its reach, the classic rule
};

// Frees a game module's own effects state (`FxState::game_fx`) by the module's own call.
struct GameFxFree {
  void (*free)(void*) = nullptr;
  void operator()(void* p) const {
    if (free != nullptr) free(p);
  }
};

// A blast's flash under water: its light as it goes off, gone within kWetFlashS (the water takes
// what the gas globe's first white moment throws).
struct WetFlash {
  effects::Light light;
  double born = 0;
};
inline constexpr double kWetFlashS = 0.1;

struct FxState {
  FxSwitches on;  // set by the caller each frame
  // The world's things while another game lends them (world_lent, `cr_items`), set by the caller
  // each frame; null: none. What their shots leave goes to them (world_fx_lent.cpp).
  const WorldThings* lent = nullptr;
  struct LentShot {
    ge::shooter::Vec3f at{};
    int model = 0;
    int entity = 0;
    ge::shooter::Vec3f way{};  // the way it last moved, unit; zero: not seen to move
  };
  struct LentBolt {
    int entity = 0;
    ge::shooter::Vec3f from{}, to{};
    double until = 0;
  };
  std::vector<LentShot> lent_shots;  // the lent missiles in flight, as last seen
  std::vector<LentBolt> lent_bolts;  // the lent bolts alight
  // The player's held-weapon settings (r_viewmodel_*: its place, sway and idle), set by the caller
  // each frame while the view is his own eyes; null: as the game draws it (a free view, a camera
  // behind him). His own shots are drawn from the gun he moved (own_shots.hpp).
  const view::ViewSettings* held = nullptr;
  OwnShots own_shots;
  // The end of the weapon he was last drawn holding, in either look and in every game (map units):
  // his grapple's cable leaves it (hook_cable.hpp).
  struct GunEnd {
    bool drawn = false;
    ge::shooter::Vec3f at;
    bool by_hand = false;  // told this frame by the window's own hand (hand_fx)
  };
  GunEnd gun_end;
  // The eye `own_shots.muzzle` and `gun_end` were drawn with, a frame ago: they move and turn with
  // the eye from there, so a beam or a cable stays on the gun however fast he flies.
  // `muzzle_eye_was`: the eye before it, which a game that draws his weapon itself told its end
  // for.
  ge::camera::Pose muzzle_eye, muzzle_eye_was;
  // The map's place points (`loc_draw` stands a marker at each within reach of where the player
  // is, place_names.hpp); null: none. Set by the caller.
  const PlaceNames* places = nullptr;
  // The effects the game's files define (`particles/*.fx`, load_effects); null or without the
  // name: the game's own. Set by the caller.
  const ge::particles::Book* book = nullptr;
  uint32_t rounds = 0;  // the rounds struck so far: one in three leaves its line
  // The rules tell lent shots by name (told_shots.hpp): an effect with no word is the played
  // game's.
  bool lent_told = false;
  bool aimed = false;             // the aim fields below hold a frame's
  bool muzzle_eye_known = false;  // a frame ago was drawn, so `muzzle_eye` holds its eye
  // The next frame is the first after a jump in time (demo_fx_jump): who is there did not just
  // come, and what it lists has already been.
  bool begin_within = false;
  double fired_s = -1e9;         // the held gun's last flash (barrel_wisp)
  std::vector<LitGlow> glows;    // the scripted effects' lights still fading
  std::vector<uint8_t> palette;  // the pack's (gfx/palette.lmp), set once: the classic specks'
  // Quake's and Quake II's own while a remix opens both, else empty: each game's effects number
  // their colours in its own palette (`first_shades`, `second_shades`). Set by the caller.
  BothPalettes palettes;
  std::vector<ge::render::Blast> blasts;  // the enhanced explosions' and hits' puffs, live
  std::vector<ge::render::Blast> mains;   // the explosions' main balls, for their light
  std::vector<WetFlash> wet_flashes;      // the flashes of the blasts under water, a moment each
  std::vector<HeldBeam> beams;            // the arc guns' beams, held or fading
  ThrownFire thrown;                      // the flamethrowers' fire (thrown_fire.hpp)
  // The rounds that drew blood and the explosions of the last kBlowKeepS (fallen_blows.hpp): what
  // pushes a dead body.
  std::vector<BodyBlow> blows;
  // The player's view, shaken by the blasts taken (view_jolt.hpp), set by the caller each frame;
  // null: a view that is nobody's eyes.
  ViewJolt* jolt = nullptr;
  std::vector<SlugLine> slugs;  // the slug guns' lines of the last kSlugSameS: their blows beams'
  // A map of brushes' tracer for the dead bodies' limbs (Quake II's family) and the rounds sent
  // as lines (Effect::line), built for the map it names on the first frame there.
  std::shared_ptr<ge::bsp::BrushTracer> limb_brushes;
  const ge::bsp::Map* limb_map = nullptr;
  // The marks: the map they were made for, its faces as receivers, the pool.
  const ge::bsp::Map* marked = nullptr;
  std::shared_ptr<const MarkFaces> receivers;
  ge::detail::DecalPool marks;
  ge::detail::ReceiverScratch receiver_scratch;  // the receivers' queries' (the cases' flight)
  Cases cases;                                   // the guns' spent cases (r_shells, shells.hpp)
  // THE DEAD'S BLOOD (v_ragdoll, world_fx_corpses.cpp): the bodies' events read so far
  // (FallenBodies::events), and what each body has left, by its serial.
  struct BodyBlood {
    struct Trail {
      double last[3] = {0, 0, 0};  // where the piece was a frame ago, engine m
      double carry = 0;
      bool known = false;
    };
    std::array<Trail, ge::ragdoll::kMostParts> trail;  // by the piece's root part
    double burst_t = 0;                                // when it first tore
    bool burst = false;
    uint8_t strikes = 0;  // the spots it has left where it struck
  };
  uint64_t fallen_seen = 0;
  std::unordered_map<uint32_t, BodyBlood> body_blood;
  // When the body in each place was last heard strike the ground, and what he let go.
  struct BodyHeard {
    double flesh = -1e9, gear = -1e9;
  };
  std::array<BodyHeard, kFallenPlaces> body_heard;
  // The server's pieces of a figure that has a body of ours, unseen while they keep the model they
  // came as (by entity), and the places and moments such a figure was torn apart (pieces new near
  // one are its).
  struct Claimed {
    int modelindex = 0;
    int body = 0;  // the entity of the burst body it is a piece of
  };
  std::unordered_map<int, Claimed> claimed;
  // The figures named for tearing last frame. One that no body came of gets the game's own pieces
  // back.
  std::vector<int> torn_asked;
  struct Claim {
    sh::Vec3f at;
    double t = 0;
    int entity = 0;
    bool ours = true;  // false: its pieces are the game's own again (no body came of it)
  };
  std::vector<Claim> claims;
  // The things the last frame showed, by entity. A game that takes a body away as it throws its
  // pieces, instead of turning it into one, is known by it.
  struct Shown {
    int modelindex = 0;
    sh::Vec3f at;
  };
  std::map<int, Shown> shown;
  std::vector<std::array<float, 3>> mark_light;  // each slot's light, whites, as it was pressed
  ge::render::MarkFire
      mark_fire;  // the hot marks' flames and smoke as they cool (render/mark_fire.hpp)
  std::unordered_map<int, ge::camera::Vec3> last;  // each missile's place a frame ago, m
  std::unordered_map<int, ge::camera::Vec3> next;  // this frame's, swapped into `last`
  std::vector<ge::render::HazeTrail> haze;         // the flights' hot air still warm, oldest first
  // Each rocket's launch as it looks (r_trails; app/weapon_fx.hpp's launch_offset): when it was
  // first seen and the shooter's sway it carries; and the eye's aim a frame ago, for that sway.
  struct Launched {
    double born = 0;
    effects::RocketLaunch launch;
  };
  std::unordered_map<int, Launched> launched;
  ModelLerp lerp;  // each model's animation and place drawn between frames (FxSwitches::lerp)
  double aim_yaw = 0, aim_pitch = 0, aim_rate[2] = {0, 0};  // `aimed`: they hold
  // Each missile's place (map units) and the way it flew, a frame ago: the surface a blast went
  // off against lies along it.
  struct Flight {
    sh::Vec3f at, dir;
    bool nail = false;  // a nail (no rocket, grenade or glowing shot)
    bool grenade = false;
    bool plasma = false;  // a ball of plasma: what it burns where it lands
    sh::Vec3f from{};     // where it was when `dir` was last read
  };
  std::unordered_map<int, Flight> flights, flights_next;
  // What flew where a frame ago, for the teleporters' water (world_fx_portals.cpp; world m).
  struct PortalWatch {
    struct Flown {
      double at[3] = {0, 0, 0}, step[3] = {0, 0, 0};  // its place, and its last way
      double weight = 1;
    };
    std::unordered_map<int, Flown> flown, next;  // by entity
    std::vector<int> gone;                       // scratch
    double bolt_s = -1e9;                        // when a held bolt last struck it
  } portals;
  std::unordered_map<int, Flight> flights_was;  // the frame before's (a nail's last place: blood)
  // Each bleeding piece (a gib, a head: its model's trail flag) as it was a frame ago: its place
  // (m), its model, and how far into the next step of its trail it had flown (m).
  struct Bleeding {
    ge::camera::Vec3 at;
    int modelindex = 0;
    double carry = 0;
    int count = effects::kSqTrailStart;  // Quake II's piece: its thinning trail's count
    double v[3] = {0, 0, 0};  // its way last frame, m/s (r_blood_gibs: a sudden turn is a strike)
    bool moving = false;      // `v` is known
    double moved_t = -1;      // when it last moved (a server's step may hold it a few frames)
    int strikes = 0;          // the blood spots it has left where it struck
  };
  std::unordered_map<int, Bleeding> bleeding, bleeding_next;
  // Quake II's thinning trails on its rockets and grenades (effects::q2_trail), by entity; and
  // when the flies round each corpse began their cycle (the picture's clock, s).
  std::unordered_map<int, int> q2_trails;
  std::unordered_map<int, double> flies_from;
  // Quake II's widow beam-outs growing: each one's id, its centre (engine m) and when it began.
  struct BeamOut {
    int id = 0;
    double at[3] = {0, 0, 0};
    double born = 0;
  };
  std::vector<BeamOut> beam_outs;
  // A game module's own effects (Quake II's: games/q2/client/q2_fx_state.hpp), made by the module
  // on its first effect and dropped with the map's effects; a moved state takes it along.
  std::unique_ptr<void, GameFxFree> game_fx;
  std::vector<HookCable> hook_cables;  // the grapples' cables up (hook_cable.hpp)
  // His own cable as laid this frame: its links are `count` of the frame's models from `first`,
  // and what lays the same links again from another place (lay_own_cable_again).
  struct OwnLaid {
    int segment = 0;
    ge::shooter::Vec3f to{};
    ge::core::Rng roll{};
    int entity = 0;
    size_t first = 0, count = 0;
  };
  OwnLaid own_laid;
  // The hooks in the world on the last step, and the player whose view it is (0 none) and where he
  // is drawn: what the grapple in his hand goes by (held_hook.hpp).
  std::vector<HookSeen> hooks;
  int hook_me = 0;
  sh::Vec3f hook_me_at{};
  // Quake II's bubbles as the engine's bubble sprites (r_bubbles): each from its trail, born at.
  struct OwnBubble {
    effects::RisingBubble b;
    double born = 0;
    uint32_t id = 0;
  };
  std::vector<OwnBubble> own_bubbles;
  uint32_t bubble_ids = 0;
  // THE MONSTERS' MISSILES (app/monster_fx.hpp: a model the replacement table or its trail flags
  // name): each in flight as it was a frame ago (m, and map units), the way it flew, its kind and
  // its classic trail's side; those gone this frame (where their spit lands); the splashes whose
  // light still fades.
  struct MonsterFlight {
    ge::camera::Vec3 at;
    sh::Vec3f map_at;
    double dir[3] = {0, 0, 0};
    effects::MonsterShot kind = effects::MonsterShot::none;
    int count = 0;
    bool told = false;  // the server says where it lands (the spit's and the fire bolt's codes)
    double born = 0;    // when it was first seen, and how far from it the hand it left was
    double hand[3] = {0, 0, 0}, held_s = 0;  // and for how long it held it
  };
  std::unordered_map<int, MonsterFlight> monster_flights, monster_next;
  // The energy balls in flight (fly_orb), by entity: when each was first seen and last.
  struct OrbSeen {
    double born = 0, seen = 0;
  };
  std::unordered_map<int, OrbSeen> orbs;
  CreatureState creatures;  // what their bodies are doing, and their globs in the air
  std::vector<MonsterFlight> monster_gone;
  struct MonsterSplash {
    double at[3] = {0, 0, 0};
    double t = 0;
    effects::MonsterShot kind = effects::MonsterShot::none;
  };
  std::vector<MonsterSplash> monster_splashes;
  // A monster's gun's flash (its muzzle-flash effect bit): when each began, by entity.
  std::unordered_map<int, double> monster_fired;
  // Quake II's monsters' shots leaving (`te_monster_flash.<kind>`), their light and fire held
  // while they last.
  struct MonsterFlash {
    double at[3], dir[3];  // the shooter's eye and aim; the fire is drawn at its gun's tip
    double t;
    int entity;
    bool sparked;  // the modern look's sparks thrown, once, at the tip
    uint32_t seed;
    effects::Flash kind;
  };
  std::vector<MonsterFlash> monster_flashes;
  std::unordered_map<uint32_t, std::array<float, 3>> wall_colours;  // each texture's, as hit
  std::vector<Wound> wounds;
  std::unordered_map<int, float> wound_health;  // each wounded body's health a frame ago
  // THE BODY'S BLEEDING (r_blood, body_blood): drops let fall from fresh wounds, each where it
  // lands on the floor and when (a drop on the floor when it gets there); and each body that
  // stepped in wet blood, the prints it has left to make and where it made the last.
  struct Dropping {
    ge::detail::Vec3 at{0, 0, 0}, n{0, 1, 0};
    double land_s = 0;
  };
  std::vector<Dropping> dropping;
  struct Tread {
    int left = 0;                // prints still to make
    double from[3] = {0, 0, 0};  // the last print's place (or the pool's edge), world m
    bool right = false;          // the next print's foot
  };
  std::unordered_map<int, Tread> treads;
  // A BODY BURST APART (r_blood_gibs, world_fx_blood.cpp): each piece first seen and where and
  // when (map units), waiting until its way is known; then the blobs of each burst flying until
  // they land, and the drops each blob that struck a ceiling still lets fall (world m).
  struct GibPiece {
    int entity = 0;
    sh::Vec3f at{0, 0, 0};
    double t = 0;
  };
  std::vector<GibPiece> gib_pieces;
  struct GibLanding {
    effects::GibDrop drop;
    double land_t = 0;
    uint32_t seed = 0;
  };
  std::vector<GibLanding> gib_landing;
  struct GibDrip {
    double at[3] = {0, 0, 0};
    double t = 0;
  };
  std::vector<GibDrip> gib_drips;
  // A small piece stuck to the wall or the ceiling it struck (r_blood_gibs), by entity: drawn
  // there instead of where the game has it, sliding down and smearing, then falling back to it.
  struct GibHeld {
    double at[3] = {0, 0, 0}, n[3] = {0, 1, 0}, down[3] = {0, 0, 0};  // world m
    double t = 0;                                                     // when it struck
    effects::GibStick k;
    double smeared = 0;         // m of its slide already smeared
    double gone_t = -1;         // when it let go (-1: holding)
    double end[3] = {0, 0, 0};  // where it let go
  };
  std::unordered_map<int, GibHeld> gib_held;
  std::size_t explosions_seen = 0;   // of Listen::explosions
  std::vector<Blast> lit;            // the explosions whose light still fades
  std::vector<Blast> sparked;        // a nail's sparks off metal, their flick fading
  double hurt = 0;                   // the hit's flash now (effects::Screen::hurt)
  double armour = 0;                 // the armour's share of it (Screen::armour)
  std::size_t blows_seen = 0;        // of Listen::blows
  double hurt_rgb[3] = {255, 0, 0};  // the classic damage tint's colour (Screen)
  double bonus = 0;                  // the pickup's flash now (Screen::bonus)
  int64_t bonuses_seen = 0;          // of FxScene::bonuses
  std::size_t effects_seen = 0;      // of Listen::effects
  // The blood the local player's own shots raised so far (`own_shot_blood`): classic remix's hit
  // beep where the server reports no hits (client/remix/remix_hurt.hpp).
  int64_t own_hits = 0;
  float health = 0;  // the last frame's
  uint32_t seed = 1;
  HeardCalls calls;                      // who said a line on the window's own server (signs.hpp)
  WarpWatch warps;                       // the players' arrivals and departures (warps.hpp)
  std::unordered_map<int, Placed> seen;  // each player as drawn last frame, by entity
  struct Leaving {
    bool drawn = false;       // the figure was drawn (not the local player's own)
    Placed figure;            // where it stood
    std::vector<float> skin;  // its triangles as it stood (body_triangles)
    effects::Dust dust;       // its dust and its warp's sweep
  };
  std::unordered_map<int, Leaving> leaving;  // each departure, by entity
  std::vector<Body> bodies;                  // scratch: this frame's players
  std::vector<float> skin;                   // scratch: an arriving body's triangles
  // The models the window draws (world_draw.hpp's world_models), for the ash to land on their
  // skins; null: on each body's box.
  const WorldModels* models = nullptr;
  std::vector<Warp> began;  // scratch: the warps that began this frame
};

// A fresh state with the map's place points (`loc_draw`'s markers) to read.
inline FxState fx_state_for(const PlaceNames* places) {
  FxState s;
  s.places = places;
  return s;
}

// One frame's effects for the world pass.
// A ROUND INTO A LIQUID: where a shot's line went through the surface of water, slime or lava
// (engine m) and which (`lava`, `slime`, else water). The world's liquids ring and crater there
// (world_extras.hpp's `shot_extras`).
struct LiquidHit {
  double at[3] = {0, 0, 0};
  bool lava = false, slime = false;
};

// A ROUND THAT STRUCK A SURFACE this frame (client/effects/world_fx_strikes.cpp), for the strikes'
// pass (render/strikes.hpp): the hit, its round (kept here: a hole alone, or no hole at all, is a
// round of its own), and what only the drawer knows. `strike.wall` below 0: the colour of
// `texture`, the map's; `strike.light` below 0: the map's light at the point.
struct RoundHit {
  ge::render::StrikeRound round;
  ge::render::Strike strike;  // `round` null: the one above
  uint32_t texture = UINT32_MAX;
};

// WHAT FLIES, WHERE IT IS (r_trails; client/effects/world_fx_trails.cpp): a point of the strand
// `key` lays (an entity's number, or a number below 0 of our own), and a whole line laid at once.
struct TrailPoint {
  int key = 0;
  const ge::render::StrandLook* look = nullptr;
  double at[3] = {0, 0, 0};  // engine metres
  uint32_t tint = 0;         // 0xRRGGBB: what shines in it; 0 the look's own
};
struct TrailLine {
  const ge::render::StrandLook* look = nullptr;
  double from[3] = {0, 0, 0}, to[3] = {0, 0, 0};
  uint32_t seed = 0, tint = 0;
  bool wet = false;
  // Whose gun it left (Effect::entity; 0: no one's): where the game draws his figure, the line
  // starts at the gun in its hands (WorldThings::beam_muzzle).
  int gun_of = 0;
};

// WHAT STIRS THE TELEPORTERS' WATER this frame (client/effects/world_fx_portals.cpp), world m: a
// shot's or a missile's way (`weight` 1: a bullet), somebody gone into one or (`leaving`) come out
// of it, a blast. For render/portal_water.hpp's calls.
struct PortalShot {
  double from[3] = {0, 0, 0}, to[3] = {0, 0, 0};
  double weight = 1;
};
struct PortalCrossing {
  double at[3] = {0, 0, 0}, way[3] = {0, 0, 0};  // the middle of them; m/s
  bool leaving = false;
};
struct PortalEvents {
  std::vector<PortalShot> shots;
  std::vector<PortalCrossing> crossings;
  std::vector<std::array<double, 3>> blasts;
  void clear() { shots.clear(), crossings.clear(), blasts.clear(); }
};

// The weapon in the player's hand where another game lends it (`cr_items`,
// client/held/lent_hand.hpp), for that game's things to draw as their own
// (WorldThings::draws_hand).
struct LentHand {
  std::string_view model;  // the weapon's model as the rules list it; empty: none lent
  bool drawn = false;
  float lowered = 0;       // how far put away, 0 up .. 1 out of view,
  bool raising = false;    // and whether it is on its way up
  int32_t shot_ms = -1;    // ms since its last shot (-1: none yet)
  int32_t shot_stamp = 0;  // that shot's number
  sh::Vec3f velocity{};    // the player's, units a second
  bool on_ground = true;
  bool quad = false, suit = false, unseen = false;  // the powers that show on it
};

// WHAT A LENT WEAPON'S SHOT LEFT WHERE IT STRUCK, for the game that lends it to draw as its own
// (world_fx_lent.cpp): the played game's classic effect is not drawn for it. Map units.
struct LentHit {
  enum class Kind : uint8_t { blast, wall, blood, bolt, rail };
  Kind kind = Kind::wall;
  int weapon = 0;        // whose shot it was, by its own game's number, where told; 0: not told
  int model = 0;         // the missile that burst, in the rules' model list; 0: not known
  bool missile = false;  // a missile's hit without a blast, not a round's
  bool own = false;      // the player's own shot
  int entity = 0;        // a bolt's holder (its hit on a wall too); 0: a round's or a missile's
  int count = 1;         // the rounds that struck there; blood's: twenties of drops
  ge::shooter::Vec3f at{}, end{};  // a bolt's or a rail's root and end
  ge::shooter::Vec3f normal{};     // the face struck; zero: none (a body, the open)
};

struct FxFrame {
  // The jumps in time of what is watched so far (DemoPlayback::jumps, by demo_fx_jump): a drawer
  // that keeps anything by entity (its clips, its dead) lets go of it when this changes.
  uint32_t jumps = 0;
  bool told_deaths = false;  // a film's own scene: who falls is told (told_death.hpp)
  // The players seen through walls (xray.hpp's demo_xray): set only while the window watches (TV,
  // a recording, a spectator's seat), never for a player in a live match; null draws none.
  const XraySettings* xray = nullptr;
  // A film camera's blur before and behind its focus (client/movie); off for every other view.
  ge::render::DofSettings lens;
  effects::Particles births;
  std::vector<LiquidHit> liquid_hits;        // this frame's rounds into a liquid
  std::vector<RoundHit> strikes;             // this frame's rounds into anything solid
  PortalEvents portals;                      // what stirs the teleporters' water
  std::vector<TrailPoint> trails;            // what is in flight this frame
  std::vector<TrailLine> trail_lines;        // the lines laid this frame
  std::vector<ge::render::Orb> orbs;         // the energy balls in the air
  CreatureFrame creatures;                   // the creatures' attacks (creature_fx.hpp)
  std::vector<FlownCase> cases;              // the spent cases thrown this frame (shells.hpp)
  std::vector<ge::render::GasGlobe> globes;  // the blasts gone off under water this frame
  // The rockets drawn off their true place while they leave the tube (fx::launch_offset), for a
  // game that draws its own shots: each by its entity, and by how much (map units).
  struct Launch {
    int entity = 0;
    ge::shooter::Vec3f by;
  };
  std::vector<Launch> launches;
  std::vector<std::array<double, 3>> gusts;  // the blasts that threw the smoke round them aside
  std::vector<uint8_t> areas;  // the areas the world draws (FxScene::areas); empty, all
  // Each light style's pattern the world plays (FxScene::light_styles); "" steady.
  std::array<std::string, kDemoLightStyles> light_styles;
  std::vector<effects::Light> lights;
  double blend[4] = {0, 0, 0, 0};  // the screen's: sRGB colour and share
  // The same without a lava's or a slime's tint, for a look that draws the liquid round the eye.
  double blend_dry[4] = {0, 0, 0, 0};
  // What `blend` and `blend_dry` were made of, for a window that lets the player tone each layer
  // (look::Picture's v_ cvars, world_draw.cpp).
  effects::Screen screen, screen_dry;
  // Quake II's: the rules' own tint (`rules_blend`), drawn as it is in place of `screen`'s: the
  // whole of it in `blend`, and where the damage flash came apart (`damage`'s share above 0) the
  // rest in `apart`, for a window that draws the flash as a frame round the view.
  double apart[4] = {0, 0, 0, 0}, damage[4] = {0, 0, 0, 0};
  std::vector<Placed> models;   // the entities with a model (world_models.hpp)
  int effect_models = 0;        // the first of the effects' own models' numbers (kEffectModels)
  std::vector<SignDraw> signs;  // the pictures over players' heads (signs.hpp)
  // The blood on each wounded body's skin this frame (r_blood), by entity: its wounds' soaked
  // patches and the runs down from them (render/morph.hpp's MorphBlood).
  std::vector<std::pair<int, ge::render::MorphBlood>> bloodied;
  // The dead bodies' world (v_ragdoll, fallen.hpp): the blows of the last kBlowKeepS, and what
  // their limbs sweep through: the map's point hull (Quake's family) or its brushes (Quake II's);
  // null both: no bodies.
  std::vector<BodyBlow> blows;
  const ge::shooter::Hull* hull = nullptr;
  ge::bsp::BrushTracer* brushes = nullptr;
  // The damage since its death that tears a body apart (FallenWorld::burst_damage); 0 never (off,
  // or a game whose rules gib their own dead).
  double burst_damage = 0;
  // And the figures the game itself tore apart this frame, lying dead or killed outright (their
  // entities): FallIn::gibbed.
  std::vector<int> burst_now;
  // The local player's own arrival (r_warps): s into it (below 0: none), and the colour of its
  // flash, the pack's teleport fog's brightest (sRGB-encoded), for the post pass's warp of the
  // whole view (render/post.hpp's `arrival_warp`, at FxSwitches::arrival).
  double arrival_s = -1;
  double arrival_tint[3] = {1, 1, 1};
  // The weapon in hand's muzzle fire (app/muzzle.hpp): its shots' smoke left in the world and
  // their flames on this frame's muzzle, for the explosions' pass.
  std::vector<ge::render::Blast> puffs;
  std::vector<ge::render::MuzzleFire> flames;
  // The arc guns' beams to draw this frame (r_beams), their look app/weapon_fx.hpp's bolt.
  std::vector<HeldBeam> beams;
  // The effects' own sounds this frame (the cases landing: shells.hpp), for the window's sounds.
  std::vector<DemoSound> sounds;
  // The marks on the walls this frame (r_decals), three vertices a triangle, for the beams' pass.
  std::vector<ge::render::BurnVertex> burns;
  // The small flames burning on the hot marks this frame (r_decals, render/mark_fire.hpp), for
  // the flames' pass.
  std::vector<ge::render::Flame> fires;
  // The hot air a nail's or a rocket's flight left (r_trails), a stretch a frame, for the haze.
  std::vector<ge::render::HazeTrail> haze;
  // The local player as the world would place him (never drawn in his own eyes, still casting his
  // shadow, M54); `has_self` false when he is dead or there is no server.
  Placed self;
  // FxState::held as this frame had it (a game's own drawer places its own gun by it); null: none.
  const view::ViewSettings* held = nullptr;
  LentHand lent_hand;
  std::vector<LentHit> lent_hits;  // what lent weapons' shots left this frame
  bool whole = false;  // `models` lists the whole level (a map played here), not what is in sight
  // The end of the weapon in hand as this frame drew it (map units; hand_fx): a game's own drawer
  // starts a held bolt and the player's shots there while the hand holds one of ours in its slot.
  bool hand_tip_drawn = false;
  ge::shooter::Vec3f hand_tip{};
  // His own arrival at a teleport's dry far end: s into it (below 0: none). His weapon is built up
  // in his hands with him, until he fires it or puts it away.
  double held_built_s = -1;
  // The guns, a bit a weapon number, the world holds as glass while the player is unseen
  // (own_held.hpp's `glass_guns_now`): a game's own drawer leaves the one in his hands out and says
  // where it would have stood (WorldThings::glass_gun). 0: it draws its own.
  uint32_t glass_guns = 0;
  // The powers the viewed player wears, for the weapon in his hands (r_powerups; classic/
  // power_looks.hpp's WornPower bits): his own HUD tells them (lent_hand.hpp's lend_hand).
  uint32_t own_powers = 0;
  float held_shown = 1;      // the weapon in hand's warp: the local player's arrival
  bool rules_blend = false;  // the rules' own tint is what `blend` holds (above)
  // Whether the server allows see-through liquids (look.hpp's `watervis_allowed`; a demo always).
  bool see_through = true;
  // How bright the server lets the players be lit (look.hpp's `fullbright_allowed`; a demo fully).
  double fullbright_cap = 1;
  bool has_self = false;
  // His own body seen from his eyes (v_body, FxScene::body): its figure is among `models` (cut at
  // the neck) where the game draws figures from them, and a game's own drawer (Quake III Arena's)
  // draws it by this.
  OwnBodyCut body{};
  // The local player's entity as placed this frame, dead or alive (v_deathcam's: his body, drawn
  // while the death camera rides its head, or the head he became); `has_own` false: none.
  Placed own;
  int own_entity = 1;  // the player whose eyes these are (FxScene::own), 0 none
  bool has_own = false;
  int own_steps = -1;  // his footsteps the game told so far (FxScene::own_steps); -1: it tells none
  bool own_dead = false;  // he is dead (the view's own word)
  bool unlit = false;     // a 46 map without the light laid on it (FrameThings::unlit)
  // v_deathcam rides his head: a game that draws its own figures (Quake III Arena's) draws his
  // dead body from his own eyes, and writes where his head is into `own_head` (null: not asked).
  bool own_body = false;
  ThingsHead* own_head = nullptr;
  // Quake III Arena's frame sorted for a drawer (shooters_edge/games/q3/client/q3_scene.hpp), and
  // each client's figure as the frame names it (a whole figure's line, or a body's name with its
  // skin beside it; "": none), for the game's things in a map drawn by its materials
  // (world_things.hpp); null and empty for another game. Read while the frame is drawn and never
  // kept: they live as long as the frame they came from.
  const Q3Scene* q3 = nullptr;
  // Any other game's (client_module.hpp's `FrameThings::scene`), its own things' to read back.
  const GameScene* scene = nullptr;
  std::span<const std::string> q3_figures, q3_skins;
  // The map materials the rules swap now, as the server sends them ("" none; 46 maps).
  std::string_view material_swaps;
  // The fog that grows with distance, in every look (bsp/app/distance_fog.hpp; null:
  // none). Read while the frame is drawn and never kept, as `q3` above.
  const ge::bsp::app::FrameFog* distance_fog = nullptr;
  // The game's own figures where they stand (FxScene::game_bodies): burnt in lava, fumed in slime.
  std::vector<Placed> game_bodies;
};

// A player's dust and the sweep of his warp from where he stands (`origin`, `angles`: map units
// and degrees) and his entity (the noise's seed): the wind blows into his face, so his back goes
// first and the ash streams behind him, and an arrival is blown in from ahead of him, his face and
// head first. The warp's share is the caller's. `pitch_up`: his pitch tips him up (Quake's
// figures; Quake II's tip down: WorldModels::alias_pitch_up).
effects::Dust player_dust(const sh::Vec3f& origin, const sh::Vec3f& angles, int entity,
                          bool pitch_up = true);

// The warp of a body `age_s` into being built at a teleport's dry far end, standing as `d` has it;
// `flakes` the share of its flakes thrown.
ge::render::MorphWarp built_warp(double age_s, const effects::Dust& d, float flakes);
// The light of the pieces landing on `m` then, in his middle.
void building_light(double age_s, const Placed& m, FxFrame& out);

// One frame of a warp's ash on `d`, `was` to `age` s into it (`was` < 0: its first frame): blown
// in to land on the body as it appears, or off it as the cut passes.
void warp_dust(const Warp& w, const effects::Dust& d, double was, double age, uint32_t seed,
               effects::Particles* out);

// `name`'s place in a model list (index 0 is no model), or -1.
inline int listed_model(std::span<const std::string> names, std::string_view name) {
  for (size_t m = 1; m < names.size(); m++)
    if (names[m] == name) return static_cast<int>(m);
  return -1;
}

// WHAT THE EFFECTS READ, wherever the game comes from: the listen server (`fx_scene`, off the
// server's state and the view), or a demo or a server joined (demo_fx.hpp, off what was sent).
struct FxModule;
struct ClientModule;
const FxModule& no_fx();

struct FxScene {
  // Quake II's areas the eye sees, a bit each (a recording's frame, the listen server's open
  // portals); empty, every area. Passed on in FxFrame::areas for the world's draw.
  std::vector<uint8_t> areas;
  // The level's light styles (demo.hpp's DemoState::light_styles, the rules' world): passed on in
  // FxFrame::light_styles for the world's draw. Empty: every style steady.
  std::span<const std::string> light_styles;
  const LoadedMap* map = nullptr;      // the map's faces (marks, floors, what a blast hit)
  const sh::Server* server = nullptr;  // the brush entities an explosion's floor is traced
                                       // through too (null: the map's world alone)
  ge::camera::Pose pose;               // the eye this frame
  // Your own body seen from your eyes this frame (v_body, own_body.hpp); off: unseen.
  OwnBodyCut body{};
  std::span<const Missile> missiles;      // in flight now
  std::span<const sh::Vec3f> explosions;  // every one this map so far, in order
  // Quake II's: each one's kind byte (q2_model_fx.hpp: its ball, light and specks), by index;
  // Quake's own only for a spawn's burst (kSpawnBlast). 0, or shorter than `explosions`: not known.
  // With `kWornBlast` in it: another game's weapon's, worn (Effect::worn), the rest that game's.
  std::span<const uint8_t> explosion_codes;
  // Another game's blasts the rules told as its own (told_shots.hpp), by index; no word, or shorter
  // than `explosions`: the played game's.
  std::span<const ToldWord> explosion_told;
  std::span<const Effect> effects;        // every temporary entity this map so far, in order
  std::span<const Blow> blows;            // a campaign's blows to the player this map so far
  int64_t bonuses = 0;                    // the items the viewed player took, so far (bf)
  double air_tint[4] = {130, 80, 50, 0};  // v_cshift: red, green, blue, strength (0..255)
  bool campaign = false;                  // a campaign's program (its own fog and blows)
  bool flash_bit = true;  // the effects' bit 2 is a gun's flash (Quake II's means another thing)
  const FxModule* game_fx = &no_fx();  // the running game's own effects (fx_of its module's id)
  bool q2_arms = false;  // Quake II's weapons fired whole by ours: their trails, hits, blasts
  // The effects the loop's hooks ask (its hits, blasts, trails, lights): the running game's, or
  // Quake II's while another game's rules fire its weapons whole (`q2_arms`).
  const FxModule* arms_fx = &no_fx();
  int effect_models = 0;  // where the effects' own models start (EffectModel)
  int beam_model = -1;    // the model list's `progs/beam.mdl` (the grappling beam's), -1 none
  int hook_model = -1;    // and the grapple's hook's (q2_hook.hpp), -1 none
  std::span<const HookSeen> hooks;  // the hooks in the world where the game tells whose they are
  std::vector<Placed> models;       // every entity to draw (not the local player)
  float q2_blend[4] = {};           // Quake II's tint over the view, the rules' own
  // The same without the damage flash and the flash alone, where the rules keep it apart (our
  // server's, an extended recording's); all 0 where they do not, the flash in `q2_blend`.
  float q2_apart[4] = {}, q2_damage[4] = {};
  std::vector<SceneBeam> beams;  // the lasers on
  // The items coming back soon, where they will lie (`place_returning`), each with the seconds
  // left until it shows on the picture's clock.
  std::vector<Returning> returning;
  ModelLerpClock clock;      // the listen server's clock for drawing places between its states
  std::vector<Body> bodies;  // the players: entity, place, alive
  // The players as the signs over their heads read them (signs.hpp), the clock their facts are on,
  // what their game marks over a carrier, and the window's own server's lines so far.
  std::vector<SignedPlayer> signed_players;
  double sign_s = 0;
  std::span<const CarrierMark> carriers;
  std::span<const std::string> prints;
  std::span<const int> print_levels;
  // Warps a game's own events began this frame (DemoFx::game_warps), beside those read off
  // `bodies`.
  std::vector<Warp> game_warps;
  std::function<Placed(int)> placed_of;  // a player as placed (empty Placed: not known)
  // A game whose players are its own figures, not models of ours (Quake III Arena's): where each
  // stands this frame (entity 1 up, no model), for what the world does to a body (r_burning).
  std::vector<Placed> game_bodies;
  std::function<float(int)> health_of;  // an entity's health (a wound healed by a respawn)
  std::function<bool(int)> corpse_of;   // a dead body lying (its rules' deadflag): shots meet it
  // The local player (`own` 0: none, as in a demo's free view).
  int own = 0;
  // How many of his own footsteps the game has sounded so far (shooter/footfalls.hpp's `told`).
  int own_steps = 0;
  PlayerState me;
  int me_effects = 0;
  float waterlevel = 0, watertype = 0;
  // The player's item bits (the items stat: the powers' tints) and a single-player program's
  // (`campaign`) contents at the eye (0: not known; take the water level).
  int me_items = 0;
  int eye_contents = 0;
  // A staged fight's blows (a lab): every blood message taken as `by` struck from `from` (map
  // units), whatever the nails in flight and the aims say. `any`: worked out as a match's.
  effects::BloodBy staged_by = effects::BloodBy::any;
  sh::Vec3f staged_from{0, 0, 0};
};

// THE BLOOD (r_blood; client/effects/world_fx_blood.cpp): the blood message `e` at `p` (engine m)
// thrown as the enhanced spray of the blow that struck (a pellet's, a nail's, a blade's, the arc's:
// the blow worked out from the nails in flight and the players' aims, the eye's `eye_map` first)
// and painted on the faces near; `floor_y` (world m) under it.
void bleed_fx(const FxScene& l, FxState& s, const Effect& e, const double p[3],
              const sh::Vec3f& eye_map, double floor_y, double t, FxFrame& out);
// The blow of the blood message `e` at `p` (engine m), whatever r_blood draws: the round's way and
// kind as bleed_fx works them out, kept in `s.blows` for the dead bodies (fallen_blows.hpp).
void note_blow(const FxScene& l, FxState& s, const Effect& e, const double p[3],
               const sh::Vec3f& eye_map, double t);
// The floor what a wall's hit at `at` knocks loose comes down on (world y, m): the lowest met
// straight down at points out along the face's normal `out` (map units) as far as the debris
// flies, not the ledge under the hole (client/effects/world_fx_shot.cpp).
double wall_floor_under(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& out,
                        const sh::Vec3f& shooter);
// A round of the viewer's from `eye_map` to its hit `at` (map units) that went into a liquid on
// its way: the place at the surface into `out.liquid_hits` for the world's liquids to ring or
// crater (client/effects/world_fx_shot.cpp); no drops are thrown up.
void shot_into_liquid(const FxState& s, const ge::bsp::Map& map, const sh::Vec3f& eye_map,
                      const sh::Vec3f& at, FxFrame& out);
// A ROUND STRIKING THE MAP (r_hits, r_decals; client/effects/world_fx_strikes.cpp): the line from
// `from` to `at` (map units) met with the face it crosses there, as a strike into `out.strikes`:
// what it throws under r_hits, its hole and the nail left in it under r_decals. A line that meets
// no face of the map (a door, a lift: they would move out from under a hole) throws and leaves
// nothing. False when it struck the sky or a liquid. A round that melts what it hits lights the
// room round it while it cools.
bool strike_map(const FxScene& l, FxState& s, const sh::Vec3f& from, const sh::Vec3f& at,
                const ge::render::StrikeRound& round, double t, FxFrame& out);
// THE TELEPORTERS' WATER (client/effects/world_fx_portals.cpp). Whether one drawn as water stands
// within `within` of `at` (world m).
bool portal_near(const FxState& s, const double at[3], double within);
// Whether who arrived at `at` (world m) looking along `yaw` (radians, the map's) came out of a
// teleporter: a face within reach, or behind his back; `out` the crossing on it.
bool came_through(const ge::glass::Plan& plan, const double at[3], double yaw, PortalCrossing& out);
// A BLAST UNDER WATER (r_explosions): `normal` the surface it went off against or null, as its
// globe of gas into `out.globes` and its flash; false in the air.
bool blast_under_water(const FxScene& l, FxState& s, const ge::render::Blast& blast,
                       const double* normal, double t, FxFrame& out);

// The shot's or the spike's hit `e` as its rounds' strikes, each where its round went: a message
// that stands for several pellets has them spread as the gun spreads them at that range. `as`: a
// round of the caller's own instead of the one `e` says (a bolt of another colour).
void strike_effect(const FxScene& l, FxState& s, const Effect& e, const sh::Vec3f& eye_map,
                   double t, FxFrame& out, const ge::render::StrikeRound* as = nullptr);
// The crater of `blast`, which went off at `boom` against the face at `on` (map units), burnt black
// round it: under r_decals, on a face of the map (a mover keeps none).
void strike_blast_mark(const FxScene& l, FxState& s, const ge::render::Blast& blast,
                       const sh::Vec3f& boom, const sh::Vec3f& on, FxFrame& out);
// The round `e` says struck.
const ge::render::StrikeRound& struck_round(const Effect& e);
// The eye of the player whose aim runs nearest `at` (map units), within `reach` of it, into
// `from`: the viewer's first (`eye_map`), else another's. False: nobody aims there.
bool aimed_from(const FxScene& l, const sh::Vec3f& eye_map, const sh::Vec3f& at, float reach,
                sh::Vec3f& from);
// THE TRAILS (r_trails; client/effects/world_fx_trails.cpp). The strand a missile leaves; null:
// none.
const ge::render::StrandLook* missile_strand(const Missile& m);
// The thing `key` at `at` this frame (engine metres).
void lay_trail(FxFrame& out, int key, const ge::render::StrandLook& strand, const double at[3],
               uint32_t tint = 0);
// A whole line from `from` to `to` (map units), cut where it goes through a liquid's surface.
void trail_line(const FxScene& l, const ge::render::StrandLook& strand, const sh::Vec3f& from,
                const sh::Vec3f& to, uint32_t seed, FxFrame& out, uint32_t tint = 0);
// `g` lit; one like it (its fade, its colour) still burning within `near_m` is lit anew instead,
// so a gun held on a wall keeps one light and not one a round.
void light_glow(FxState& s, const LitGlow& g, double near_m);
// The light a rail throws along its whole line for a moment, in `tint`'s colour (0: the strand's).
void rail_light(FxState& s, const sh::Vec3f& from, const sh::Vec3f& to, double t,
                uint32_t tint = 0);
// A pellet's or a bullet's way from the gun to where it struck, one round in three: its bubbles
// under water, nothing in the air.
void round_line(const FxScene& l, FxState& s, const sh::Vec3f& from, const sh::Vec3f& at,
                FxFrame& out);
// Where a line fired from `from` is seen to start: the drawn barrel's tip for the viewer's own.
sh::Vec3f drawn_root(const FxState& s, const sh::Vec3f& from);
// The same for anybody's: out of a monster's barrel that has just drawn its charge in.
sh::Vec3f fired_root(const FxState& s, const sh::Vec3f& from, double t);
// The held gun's barrel smoking a moment after it fired: `flashing` while its shot lights.
void barrel_wisp(FxState& s, bool drawn, bool flashing, const double muzzle_m[3], double t,
                 FxFrame& out);
// THE ENERGY BALLS (client/effects/world_fx_orbs.cpp): the look a shot flies as and its tint; no
// look, not a ball of light.
struct ShotOrb {
  const ge::render::OrbLook* look = nullptr;
  uint32_t tint = 0;
};
ShotOrb missile_orb(const Missile& m);
ShotOrb monster_orb(effects::MonsterShot kind);
// The ball `shot` that is `entity`, at `at` flying along `way` (engine; zero: not known yet), drawn
// in place of that entity's own model.
void fly_orb(FxState& s, FxFrame& out, int entity, const ShotOrb& shot, const double at[3],
             const double way[3], double t);
// The held bolt `b` against the map this frame: whether it lands on a face, and the water it boils.
void land_bolt(const FxScene& l, FxState& s, HeldBeam& b, double t, FxFrame& out);
// Whether the camera is the local player's own eyes (not a chase view, a demo's free one or none).
bool eye_is_own(const FxScene& l);
// A blow at `at` (map units) on the local player's own body while the camera is his own eyes: its
// spray and drops stay out of his view (world_fx_blood.cpp).
bool own_body_hit(const FxScene& l, const sh::Vec3f& at);
// A blood message at `at` (map units) off the local player's own body and on his aim from
// `eye_map`: his shot hurt someone.
bool own_shot_blood(const FxScene& l, const sh::Vec3f& eye_map, const sh::Vec3f& at);
// A shot's hit at `at` (map units) that lies on the viewer's own aim from `eye_map`: his round.
bool own_aim_at(const FxScene& l, const sh::Vec3f& eye_map, const sh::Vec3f& at);
// A blast at `at`, or an effect, that a lent weapon's shot left (world_fx_lent.cpp): handed to the
// game that lends it in `out.lent_hits`. False: the played game's own to draw.
bool take_lent_blast(const FxScene& l, FxState& s, const sh::Vec3f& at, const ToldWord& told,
                     FxFrame& out);
// The line Quake II's rules hold for a lent lightning gun, whatever kind the reader gave it: in
// `out` the same as the bolt every game's lightning gun sends, so one path draws both. False:
// another.
bool lent_bolt(const FxScene& l, const FxState& s, const Effect& e, Effect& out);
bool take_lent_hit(const FxScene& l, FxState& s, const Effect& e, const sh::Vec3f& eye_map,
                   double t, FxFrame& out);
// A lent weapon's rail along `e`, its strike with it: true when the lending game draws it.
bool take_lent_rail(const FxScene& l, const FxState& s, const Effect& e, FxFrame& out);
// The lent bolts alight handed over, and the lent missiles in flight kept for the next frame.
void step_lent_shots(const FxScene& l, FxState& s, double t, FxFrame& out);
// A DEAD BODY STRUCK: the rules let a round pass through a corpse (it is no longer solid), so the
// wall behind it takes the hit; drawn, the round stops in the body. The first point (map units,
// into `at`) where the line from `from` to `to` crosses the skin of a body `l.corpse_of` names,
// short of `to`; false when it crosses none.
bool corpse_crossed(FxState& s, const FxScene& l, const sh::Vec3f& from, const sh::Vec3f& to,
                    double t, sh::Vec3f& at);
// A shot's hit `e` (an impact or a spike) the viewer fired from `eye_map` through a dead body:
// into `blood`, the blood message the body bleeds where the round met it
// (client/effects/world_fx_shot.cpp).
bool corpse_struck(const FxScene& l, FxState& s, const sh::Vec3f& eye_map, const Effect& e,
                   double t, Effect& blood);
// A blast at `boom` (map units): every living player within reach of it bleeds away from it.
void blast_blood(const FxScene& l, FxState& s, const sh::Vec3f& boom, double t, FxFrame& out);
// A wound where a round struck `at` (map units; `p` the same in the world) on the body nearest
// it, along the line from `from`; a blow `cut` through it wounds it again where
// the line comes out, into `exit_at` (world, m), and says so.
bool wound(FxState& s, const std::vector<Placed>& placed, const sh::Vec3f& at, const double p[3],
           const ge::camera::Vec3& from, int drops, double t, const WoundCut& cut = {},
           double exit_at[3] = nullptr);
// The blood on every wounded body's skin this frame (r_blood) into `out.bloodied`, the drops its
// fresh wounds let fall, and the prints of the bodies that stepped in wet blood.
void body_blood(const FxScene& l, FxState& s, double t, double dt, FxFrame& out);
// A body come back to life (a respawn) is whole: its wounds healed (world_fx_wounds.cpp, as the
// two below and the three above).
void heal_wounds(const FxScene& sc, FxState& s);
// Every wound of a body drawn this frame on its skin as it stands (r_decals) into `out`.
void draw_wounds(FxState& s, const std::vector<Placed>& placed, const ge::camera::Vec3& eye,
                 double t, double dt, effects::Particles& out);
// Two unit ways square to `n` and to each other.
void tangents(const double n[3], double a[3], double b[3]);
// A drop let go at `at` (world m): thrown (unless not `shown`: the viewer's own, before his lens),
// and its mark on the floor when it gets there (world_fx_blood.cpp, as the rest below).
void let_drop(FxState& s, const double at[3], double t, FxFrame& out, bool shown = true);
// Blood falling on the floor at `at` (normal `n`): into the pool there is one near, pressed again
// larger in its slot and spreading on from its edge, else a new pool `size` m across.
void pool_at(FxState& s, const ge::detail::Vec3& at, const ge::detail::Vec3& n, double size,
             double t, ge::core::Rng& r);
// A splash `size` m across at `at` on a wall (normal `n`) running down it.
void drip_at(FxState& s, const ge::detail::Vec3& at, const ge::detail::Vec3& n, double size,
             double t, ge::core::Rng& r);
// The map's light at `p` (engine m) as the marks are lit (1 as painted); false when not known.
bool blood_light_at(const FxState& s, const double p[3], float rgb[3]);
// The drops that reached the floor by `t` run into the pool there, or make one.
void land_drops(FxState& s, double t);
// Each body of `placed` standing in a wet pool takes blood on its soles; walking on, it leaves
// kPrints prints a stride apart, fainter each step.
void tread_blood(const FxScene& l, FxState& s, std::span<const Placed> placed, double t);
// THE BLOOD OF A BODY BURST APART (r_blood_gibs, client/effects/world_fx_blood.cpp): a piece of a
// body (a gib, a head) seen for the first time at `at` (map units) noted; the pieces noted that set
// off together at once read as one burst, its blood thrown (app/gib_blood.hpp) and painted where
// each blob lands, a ceiling's stains dripping on after.
void note_gib_piece(FxState& s, int entity, const sh::Vec3f& at, double t);
void step_gib_blood(FxState& s, double t, FxFrame& out);
// The blood of a body burst apart with its middle at `at` (world m) and its pieces' way `carry`
// (m/s) thrown at `t` (r_blood_gibs under r_blood; nothing while either is off).
void body_burst_blood(FxState& s, const double at[3], const double carry[3], double t,
                      FxFrame& out);
// THE DEAD'S BLOOD (v_ragdoll, client/effects/world_fx_corpses.cpp): what the bodies did since the
// last frame (FallenBodies::events) as blood, their torn pieces' trails; and the damage a body
// tears at this frame (FxFrame::burst_damage).
void step_corpses(const FxScene& l, FxState& s, double t, FxFrame& out);
// v_ragdoll: the figures whose entity their server turned a piece this frame, lying dead or killed
// outright, or gone as new pieces came where they were, are named for tearing
// (FxFrame::burst_now), and the server's pieces of them are taken
// out of the frame's models (FxState::claimed); one that no body came of gets them back.
void claim_server_gibs(const FxScene& l, FxState& s, double t, FxFrame& out);
// The pieces stuck to a wall or the ceiling drawn where they stick (`out.models` moved), sliding
// down and smearing, then falling back onto the game's own place.
void hold_stuck_pieces(FxState& s, double t, FxFrame& out);
// A piece of a body that struck something at `at` (world m) flying at `v` (m/s) just before: a
// spot of its blood pressed on the face it met, bigger the harder it struck.
// `size_m`: the piece's radius (a big one never sticks); `entity`: the piece, held where it sticks.
void piece_struck(FxState& s, const double at[3], const double v[3], double t, int entity = 0,
                  double size_m = 1e9);
// A GAME MODULE'S OWN EFFECTS (Quake II's: games/q2/client/q2_world_fx.hpp), its row's `fx` in the
// effects' module table (`fx_modules`, written from SE_GAMES like the client's), asked by the
// effect loop as the running game's row (FxScene::game_fx and arms_fx; no_fx() for a game with
// none, each hook answering false), or Quake II's while another game's rules fire its weapons,
// never just the first game built. A named effect of its own at `p` (`dust`: a warp's dust covers
// it); a trail of its own along `from`..`to`; its bubbles placed; its model effects of kind `code`
// at `at` off a face along `way`; a mission pack's hit; its own blast (false: drawn as any game's);
// a cable, a beam of its own by its code (a laser, a heat beam under r_beams), a held line, a
// pack's point effect and a beam of its own by its name; its model effects drawn each frame; its
// growing sustains; and a flying entity's effect-bit mark. The row also says what its game does
// itself: its own arrivals' bursts, its rules' tint over the view, its own cases from the flash
// bit, and its lasers in the world. A GAME'S BUBBLES AS THE ENGINE'S (r_bubbles): `b` kept from `t`
// s in `s.own_bubbles` (no more than the classic's particles could hold of them; one past is
// dropped), and each live one placed as the engine's bubble sprite (EffectModel::bubble) where it
// has risen to, the spent dropped. A game's row names `place_own_bubbles` as its `place_bubbles`
// when its trails keep bubbles here.
void keep_bubble(FxState& s, const effects::RisingBubble& b, double t);
void place_own_bubbles(FxState& s, int effect_models, double t, FxFrame& out);
// Where step_fx_effects put a temporary entity, for a game module's own branches (FxModule's
// `effect`): the scene, the effect, its point `p` (engine m), the eye (map units), the map, and
// the face it landed on seen from a point (`at_face`, which sets `*on_face`).
struct FxHit {
  const FxScene& l;
  const Effect& e;
  const double* p;
  sh::Vec3f eye_map;
  const ge::bsp::Map* map;
  ge::detail::SurfaceClass (*face)(void* ctx, const sh::Vec3f& from, double normal[3],
                                   double dir[3]);
  void* face_ctx;
  const bool* on_face;
  ge::detail::SurfaceClass at_face(const sh::Vec3f& from, double normal[3], double dir[3]) const {
    return face(face_ctx, from, normal, dir);
  }
};
// The places in step_fx_effects where a game module's own branch is asked, in the loop's order.
enum class FxStage : uint8_t {
  puff,        // a round's hit with the enhanced hits off: the module's own puff off the face
  blood_skip,  // before a blood message: true leaves it out (the game's switch says so)
  blood_puff,  // blood with r_blood off: the module's own puff of it
  named,       // a named effect, before the shared names
  trail,       // a named line, before the shared trails
  blast,       // an explosion the effects list holds (the shared loop draws none of its own)
};

// What a game says of a blast of its kind `code` (FxModule's `blast_says`): its specks or its ball
// left out (the game's switches), and what it burns as (`known` false: worked out from the shots
// that flew near it).
struct BlastSays {
  bool no_specks = false, no_ball = false, known = false;
  effects::BlastOf of = effects::BlastOf::common;
  // What it was where `known` is false: how hard it is felt (view_jolt.hpp), not how it is drawn.
  effects::BlastOf felt = effects::BlastOf::common;
};

// What a game says of the lights and the blasts' clock this frame (FxModule's `lights_say`): how
// far a blast's light reaches (a share), whether a machine gun's flash lights the room, whether a
// gun's fire is drawn at all, and whether the blasts move on by whole steps (`blast_age`).
struct LightsSay {
  double blast_reach = 1;
  bool gun_light = true, muzzle_fire = true, stepped = false;
};

// The places in step_fx_flights where a game module's own branch is asked of a missile.
enum class FlightStage : uint8_t {
  cut,     // before its trail: true leaves the trail's specks out (the game's switch says so)
  bolt,    // a bolt's stretch with the trails off: the game's own specks
  rocket,  // a rocket's or a grenade's stretch with the trails off: the game's own smoke
};

// A lent weapon's fire: its row of the classic fire table (`FxModule::own_hand_fires`'s names; ""
// not this game's weapon) and the cases it throws (null: none).
struct LentFire {
  std::string_view fire;
  const Ejection* cases = nullptr;
};

struct FxModule {
  const char* id;  // the game module's id ("q2"), its client module's (client_module.hpp)
  void (*named_fx)(FxState& s, const Effect& e, const double p[3], bool dust, double t,
                   FxFrame& out);
  bool (*named_trail)(const FxScene& l, FxState& s, const Effect& e, const double from[3],
                      const double to[3], double t, FxFrame& out);
  void (*place_bubbles)(FxState& s, int effect_models, double t, FxFrame& out);
  void (*model_fx)(FxState& s, int code, const sh::Vec3f& at, const sh::Vec3f& way, double t);
  bool (*pack_hit)(FxState& s, int code, const double p[3], const double normal[3], double t,
                   FxFrame& out);
  // The same for an effect named by our rules (false for any other name).
  bool (*named_pack_hit)(FxState& s, const Effect& e, const double p[3], double t, FxFrame& out);
  bool (*classic_blast)(FxState& s, int code, const sh::Vec3f& at, const double p[3],
                        bool no_specks, double t, FxFrame& out);
  bool (*cable)(FxState& s, const Effect& e, double t);
  bool (*beam)(FxState& s, const Effect& e, bool beams, double t);
  bool (*held_line)(FxState& s, const Effect& e, double t);
  bool (*pack_point)(FxState& s, const Effect& e, const double p[3], double t, FxFrame& out);
  bool (*named_beam)(FxState& s, const Effect& e, bool beams, double t);
  void (*draw_model_fx)(FxState& s, int effect_models, const PlayerState& me, int me_entity,
                        double t, FxFrame& out);
  void (*sustains)(FxState& s, double t, FxFrame& out);
  void (*mark_fx)(FxState& s, const Missile& m, bool moved, const double from[3],
                  const double to[3], double t, FxFrame& out);
  // Its own branch of the effect loop at `stage` (FxStage): true when it threw the effect.
  bool (*effect)(FxStage stage, const FxHit& h, FxState& s, double t, FxFrame& out);
  // What it says of a blast of its kind `code` (BlastSays).
  void (*blast_says)(const FxState& s, const FxScene& l, int code, BlastSays& out);
  // Its word on the lights this frame (LightsSay), a blast's age `age` s as its clock shows it, and
  // a gun flash's light's age as one of the classic length would be at.
  void (*lights_say)(const FxState& s, LightsSay& out);
  double (*blast_age)(const FxState& s, double age);
  double (*muzzle_age)(const FxState& s, double age);
  // Its own branch of the missiles' loop at `stage` (FlightStage) for `m` over `from`..`to` (engine
  // m; null at `cut`): true when it threw it.
  bool (*flight)(FlightStage stage, const FxScene& l, FxState& s, const Missile& m,
                 const double from[3], const double to[3], double t, FxFrame& out);
  // A piece of a body `m` bleeding over `from`..`to` in its own way (`count`: its trail's thinning
  // so far): false where the shared blood trail draws it.
  bool (*piece_trail)(FxState& s, const Placed& m, const double from[3], const double to[3],
                      int& count, FxFrame& out);
  // What it throws round the scene's models every frame (after `sustains`).
  void (*scene_fx)(const FxScene& l, FxState& s, double t, double dt, FxFrame& out);
  bool own_arrivals = false;  // its game throws its arrivals' bursts (no warp fog of ours)
  bool rules_tint = false;    // its rules tint the view themselves
  bool own_cases = false;     // the flash bit is not a shooter's flash: no cases of ours from it
  bool world_lasers = false;  // its world's beam entities drawn as lasers
  // Its rules gib their own dead by the damage they take: no body of its tears by our own
  // count (world_fx_corpses.cpp).
  bool gibs_its_dead = false;
  // What its dead sound like as they strike the ground (v_ragdoll), of its own sounds; "" none.
  struct BodySounds {
    const char* thud = "";     // a body coming down
    const char* wet = "";      // a torn piece
    const char* clatter = "";  // a gun or a shield let go
  };
  BodySounds body_sounds = {};
  // Its shots, blasts, bullets' hits, blood and spent cases reach this loop only for the enhanced
  // switches (r_trails, r_explosions, r_hits, r_blood, r_shells): with the switch off its own
  // drawer draws them as the game always did. A flash (Effect::flash) is then only its cases.
  // The cases a shot of a flash value throws (Effect::flash), where the game says itself; null:
  // the client modules' flash_ejection.
  const Ejection* (*flash_case)(int flash, bool monster) = nullptr;
  bool shots_enhanced_only = false;
  // The muzzle fire of the gun it draws in the viewer's own hands, by its weapon number, as the
  // classic table names a gun (classic_fire_of; "": none): its things hand that gun's muzzle over
  // (WorldThings::own_muzzle) and own_muzzle_fx burns the fire on it. Empty: no gun of its own.
  std::span<const std::string_view> own_hand_fires = {};
  // Its things in a map drawn by its materials (world_things.hpp): the figures, items, shots
  // and lights of its own frame as the classic picture's meshes, read with the world when it is
  // the game loaded. Null, or a null answer: nothing of its to draw there.
  std::unique_ptr<WorldThings> (*make_things)(const ThingsRead& read) = nullptr;
  // ITS THINGS UNDER ANOTHER GAME'S RULES (`cr_items`): whether a model list names any of them, the
  // things read for them (`ThingsRead::lent`), and how a weapon of its fires, by its model. Null:
  // it lends plain models.
  bool (*lends)(std::span<const std::string> models) = nullptr;
  std::unique_ptr<WorldThings> (*lend_things)(const ThingsRead& read) = nullptr;
  LentFire (*lent_fire)(std::string_view model) = nullptr;
  // The game played with no client module at all: a server's program is the whole of its rules.
  bool of_programs = false;
};
// A blast at `boom` (map units) burnt as the look of now burns one: its ball, its light, what it
// throws and the crater it leaves; `says` what is left out and what it burns as.
// `before` is where this level's blasts of its kind went off up to it (its seed: `sent_seed`).
void burn_blast(const FxScene& l, FxState& s, const sh::Vec3f& boom, const BlastSays& says,
                double t, FxFrame& out, std::span<const sh::Vec3f> before = {});
std::span<const FxModule* const> fx_modules();
// No game's own effects: every hook answers that the effect is not its own.
const FxModule& no_fx();
// The effects of game module `id` (a client module's id), or no_fx() when this build has none.
const FxModule& fx_of(std::string_view id);
// The effects of the game whose client module is `m`: by its id, or with none (null) the game
// played off a server's program (FxModule::of_programs), else no_fx().
const FxModule& fx_of(const ClientModule* m);
// The effects of the game module a named effect's prefix names (`q3_railtrail`: "q3"), else
// no_fx().
const FxModule& fx_named_by(std::string_view name);
// A decal pressed onto the marks' faces in the light where it lies; its slot, -1 when none took it.
int press_mark(FxState& s, const ge::detail::DecalAt& d);
// The floor under `at` (map units) seen from `from`, world y (m) (world_fx.cpp).
double map_floor_under(const LoadedMap& m, const sh::Vec3f& at, const sh::Vec3f& from);

// The listen server's scene this frame.
void fx_scene(const Listen& l, const ViewState& v, FxScene& out);
// The palette the effects' specks take their colours from: Quake's gfx/palette.lmp, else
// Quake II's (the one pics/colormap.pcx carries); empty when the files hold neither.
void read_fx_palette(const SearchPath& files, std::vector<uint8_t>& out);
// The palette the colours of Quake's effects are numbered in, and of Quake II's: its own where a
// remix opens both games, else the played game's.
inline const std::vector<uint8_t>& first_shades(const FxState& s) {
  return s.palettes.first.empty() ? s.palette : s.palettes.first;
}
inline const std::vector<uint8_t>& second_shades(const FxState& s) {
  return s.palettes.second.empty() ? s.palette : s.palettes.second;
}
// Every `particles/*.fx` the files hold read into `book` in the files' order (a mod's after the
// game's, so its effect of a name wins). A file that does not read is left out, its fault in
// `faults` (file, line, the fix).
void load_effects(const SearchPath& files, ge::particles::Book& book,
                  std::vector<std::string>& faults);
// The book's effect `name` thrown at `p` (engine metres) along `way` (a pellet's count `times`),
// its specks into `out.births` and its light kept fading in `s.glows`. False, nothing thrown,
// when the book has no such effect (client/effects/world_fx_book.cpp).
bool throw_scripted(FxState& s, std::string_view name, const double p[3], const double way[3],
                    int times, double floor_y, double t, FxFrame& out);
// The book's trail `name` over a flight's stretch `from` to `to` (engine metres). False when the
// book has no such effect.
bool trail_scripted(FxState& s, std::string_view name, const double from[3], const double to[3],
                    FxFrame& out);
// The scripted effects' lights at `t`, each shrinking to nothing over its fade, into `out.lights`.
void scripted_lights(FxState& s, double t, FxFrame& out);

// The effects of the wall frame of `dt` s at time `t` s.
void step_fx(const FxScene& scene, FxState& s, double t, double dt, FxFrame& out);
// The pictures begin in the middle of a match (a clip of a recording from a time in it): what
// `scene` tells went off before is not shown at the first one, and the players in it have been
// there all along, so none arrives. Before the first step_fx.
void fx_begin_within(const FxScene& scene, FxState& s);
// The screen's tints this frame into `out.blend` and `out.blend_dry`
// (client/effects/world_fx_screen.cpp): the classic's for a single-player program's player, ours in
// a match; the powers by the items stat.
void step_screen(const FxScene& scene, FxState& s, double dt, FxFrame& out);
// The same off the listen server, after frame_view brought `v` up to date.
void step_fx(const Listen& l, const ViewState& v, FxState& s, double t, double dt, FxFrame& out);

// The held weapons' fire: every built weapon's look (by its index) and the shots still burning.
struct HeldFire {
  std::vector<ge::render::MuzzleLook> looks;
  effects::MuzzleShots shots;
  std::vector<const Ejection*> ejects;  // each weapon's spent cases (shells.hpp; null: none)
  // Where each of the player's own rail lines left the barrel, by its seed:
  // found on the first frame it is drawn and kept while it fades, the gun kicking away under it.
  struct Left {
    uint32_t seed = 0;
    double from[3] = {0, 0, 0};
    bool drawn = false;  // seen this frame (the others are dropped)
  };
  std::vector<Left> left;
};

// Each built weapon's fire from its row (view/weapons.hpp) at kBuiltScale; or, when `at_eye`
// names a classic game's own held weapons (its files, in the weapons' order), each one's fire from
// the classic table (shooters_edge/classic/enhance/weapons.hpp's `classic_fire_of`) at its true
// size. False with `error` naming the row when a row's knobs do not read.
bool load_held_fire(HeldFire& f, std::string* error, std::span<const std::string_view> at_eye = {});
// The built weapons of these looks instead, in their order.
bool load_held_fire(HeldFire& f, std::string* error,
                    std::span<const view::WeaponLook* const> looks);

// The hand's shot this frame (`hand.fired`) and the fire still burning, staged into `out` at time
// `now_s`; `on` false (r_muzzleflash_smoke 0): a shot throws nothing, its light alone. The player's
// own beam (entity 1's) is rooted on the hand's muzzle: a held one every frame, a rail's line and
// its coil where the muzzle was when they were first drawn, so the gun's recoil
// does not carry the line's start away with it.
void fire_held(HeldFire& f, const view::HandFrame& hand, bool on, double now_s, FxFrame& out);

// The fire on the muzzle of a gun the game draws itself in the viewer's hands (a game's
// FxModule::own_hand_fires), the last muzzle it drew kept for the fire still burning.
struct OwnHandFire {
  const FxModule* game = nullptr;  // whose looks `fire` holds
  HeldFire fire;
  int32_t last_shot = 0;
  // The muzzle in the frame of the eye it was drawn for (+x right, +y up, +z ahead, m), carried to
  // each frame's eye as the gun is; and the eye the game's things last drew with.
  float at[3] = {0, 0, 0}, dir[3] = {0, 0, 1}, up[3] = {0, 1, 0};
  ge::camera::Pose drew_with;
  bool drawn = false;
};
struct ThingsMuzzle;
// The muzzle the things drew a frame ago (kept while they hand none) as it stands for `eye` now.
ge::render::MuzzlePose carry_muzzle(OwnHandFire& h, const ThingsMuzzle& muzzle,
                                    const ge::camera::Pose& eye);
// A shot new to the gun's muzzle this frame starts its fire there (`on` false, r_muzzleflash_smoke
// 0: none), and every fire still burning rides the muzzle, staged into `out` at `now_s`. A game
// with no gun of its own throws nothing.
// `view` is the frame's eye, the one this frame's world is drawn with: the muzzle the things drew
// a frame ago is carried from that frame's eye to this one, as the gun is.
void own_muzzle_fx(OwnHandFire& h, const FxModule& game, const ThingsMuzzle& muzzle,
                   const ge::render::FrameView& view, FxState& s, FxFrame& out);

// The guns' spent cases this frame (shells.hpp), from step_fx: the shooters' new shots, the cases
// thrown flown whole into `out.cases` and the landings whose moment has come in `out.sounds`.
void step_cases(const FxScene& l, FxState& s, double t, FxFrame& out);
// The hand's shot's cases (r_shells), owed and thrown from its gun as it is at their moment.
void held_cases(FxState& s, const HeldFire& f, const view::HandFrame& hand, double t, FxFrame& out);
// The frame's effects' own sounds (the cases landing) moved into `into`, at most `most` there.
void hear_fx(FxFrame& fx, std::vector<DemoSound>& into, std::size_t most = SIZE_MAX);
// The player's own hand this frame, in every mode (a map played here, a server joined, a demo):
// its lit flash (`lit`: r_muzzleflash 1), its muzzle fire (`fire_held`, r_muzzleflash_smoke), its
// spent cases (`held_cases`, r_shells) and their landings heard (`hear_fx` into `heard`, at most
// `most` there; null: left in `fx` for the caller's own hearing). `model`: the weapon's own file in
// the classic look, whose flash lights the room in its game's colour (`shot_colour`); empty: white.
void hand_fx(FxState& s, HeldFire& f, const view::HandFrame& hand, bool lit, double now_s, double t,
             FxFrame& fx, std::vector<DemoSound>* heard = nullptr, std::size_t most = SIZE_MAX,
             std::string_view model = {});

// THE MOMENT'S LIGHTS AS A FRAME DRAWS THEM: `lights` as they are, or copied into `keep` and
// changed there: in the modern look (`modern`) a gun's flash (effects::kLightMuzzle) boosted by
// effects::kMuzzleBoost, an explosion (effects::kLightExplosion) by effects::kExplosionBoost, a
// rocket and a bolt in flight (kLightRocket, kLightShot) by effects::kFlightBoost, the bolt's
// reaching effects::kShotReach times as far, so each lights the room it is in and throws its
// shadows (`reach` false, r_fx_lights_reach 0: none reaches further than the games' own did); with
// the light's colour off (`coloured` false: r_colored_lights, look.hpp's `lights_coloured`) every
// one a grey of its brightest channel.
std::span<const effects::Light> drawn_lights(std::span<const effects::Light> lights, bool modern,
                                             bool coloured, std::vector<effects::Light>& keep,
                                             bool reach = true);
// The moment's lights made bold in place (r_fx_lights_bold, 0 nothing .. 1 the whole of
// effects::kBold*), each by its kind, for the living light, whose figures throw shadows from every
// one of them. A lamp that is aimed (the flashlight) keeps its own strength.
void bolden_lights(std::span<effects::Light> lights, double bold);
// A light whose colour is negative takes light away (Ground Zero's tracker and its victims).
bool takes_light(const effects::Light& l);
// The lights the modern look adds: `lights` itself, or, when one of them takes light away, the rest
// in `left`; those are put into `dark`, less what they take by r_dynamic's `strength` at 0.
std::span<const effects::Light> part_dark(std::span<const effects::Light> lights, double strength,
                                          std::vector<effects::Light>& left,
                                          std::vector<ge::bsp::app::DarkLight>& dark);

}  // namespace shooters_edge::client
