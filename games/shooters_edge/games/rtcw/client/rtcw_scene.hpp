// WHAT STANDS IN A RETURN TO CASTLE WOLFENSTEIN LEVEL ON ONE FRAME: the entities a server tells of,
// sorted into what a drawer shows of each: a character by its figure, an item, a missile or a
// piece of furniture by its model, a door or a lift by the map's own brush model.
//
//   const client::RtcwSceneBook book = client::rtcw_scene_book(texts, release);  // a level's read
//   client::ModelLoad load;
//   load.figures = book.figures;  load.listed = book.models;  load.names = book.brushes;
//   client::RtcwScene scene;
//   client::rtcw_scene(book, {.entities = states, .time_ms = now}, &scene);      // each frame
//   fx.scene = &scene;  // gpu_rtcw_things.cpp draws it
//
// - **The book** numbers everything a level may show, so it is all read before the first frame. A
//   model's number under `kRtcwSceneNumbered` is the one the server gives (its configstrings, with
//   a "" for each unused); past those come the items' models, the thrown things' and the few the
//   game always has. `figures` holds the release's word ("single" or "multi") and then each look
//   once, "model/skin/head".
// - **Never shown**: what carries only sounds, events or triggers, cameras, and an entity whose
//   flag says so.
// - **Items** lie as the server turns them; one marked as spinning in the air turns once in about
//   two seconds. A weapon lies on its side at one and a half times its size, or upright where it
//   has a model made for lying about; food and ammunition half used up show that model of theirs.
//   Every item keeps a little light of its own.
// - **Missiles** point along their flight and roll about it as they fly.
// - **Flagpoles** of a match show what the server says of them, from when it was first seen.
// - **Doors, lifts and script movers** are the map's brush models, or a model where the entity
//   names one; one that names both shows the model alone.
// - **Numbers.** The server's own game keeps the campaign's type numbers in both releases; a
//   multiplayer client's are told apart by `wire`.
//
// ge:summary A Return to Castle Wolfenstein frame for a drawer: figures, models, brushes, trails
// ge:keywords rtcw return-to-castle-wolfenstein scene rtcw_scene rtcw_scene_book entities figures
// ge:keywords items missiles movers doors brush-models look-list model-list client
// ge:skill render
// ge:test tests/rtcw_scene_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "gen3/figure.hpp"
#include "shooters_edge/client/figures/moved_body.hpp"
#include "shooters_edge/client/figures/told_death.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_beams.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_bolts.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_glow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_held.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_hung.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_lamps.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_poles.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_signs.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_snow.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_spirits.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_trails.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_wisps.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_motion.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_fire.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_release.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_state.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_worn_arms.hpp"

namespace shooters_edge::client {

// The models a server numbers; the book's own follow.
inline constexpr int32_t kRtcwSceneNumbered = 256;

// What a weapon throws out as it fires (rtcw_spent.hpp).
enum class RtcwSpent : uint8_t { kNone, kCase, kTube };

// The weapon model a figure holds, by weapon number ("": none).
struct RtcwSceneHeld {
  std::string gun, skeletal;
  bool spun_barrel = false;
  bool flashes = false;  // a flame at its muzzle as it fires
  bool steady = false;   // lit for as long as it is fired, not shot by shot
  bool bolts = false;    // it throws lightning
  bool burns = false;    // it throws fire, and has a pilot flame when it does not
  RtcwBarrel barrel = RtcwBarrel::kCold;
  RtcwSpent spent = RtcwSpent::kNone;
  float light[3] = {};  // its shot's light, red green blue; none at 0
  float reach = 200;    // that light's, units
};

struct RtcwSceneBook {
  ge::classic::RtcwRelease release = ge::classic::RtcwRelease::kSingle;
  std::vector<std::string> figures;           // [0] the release's word, then "model/skin/head"
  std::vector<std::string> models;            // by the number a scene's model carries
  std::vector<std::string> brushes;           // "", "*1", "*2", ...: a brush model's own name
  std::vector<int32_t> look_of;               // by client: its row of `figures`, 0 none
  std::vector<std::array<int32_t, 3>> items;  // by item: its models' numbers, 0 none
  std::vector<int32_t> stands;                // by item: what a weapon of it lies on, 0 none
  std::vector<int32_t> thrown;                // by weapon: what flies from it, 0 nothing
  std::vector<RtcwLampLevels> lamps;          // those that flicker
  std::vector<std::string> sweeps;            // by number: a searchlight's camera path
  std::vector<RtcwColumn> columns;            // its snow and bubbles
  std::vector<RtcwHung> hung;                 // what hangs on another's tag
  int32_t bat = 0;                            // the model a bat is drawn as
  int32_t hook = 0;                           // Quake II's grapple's (cr_grapple), 0 none thrown
};

// The book of a level: `texts` are the configstrings as the release numbers them, `brush_models`
// how many the map has.
RtcwSceneBook rtcw_scene_book(std::span<const std::string> texts, ge::classic::RtcwRelease release,
                              int32_t brush_models);

// The weapons' models as figures hold them, by weapon number.
std::vector<RtcwSceneHeld> rtcw_scene_held(ge::classic::RtcwRelease release);

struct RtcwSceneFigure : ge::classic::RtcwFigureTold {
  int32_t look = 0;  // a row of the book's figures
  int32_t damage = 0;
  // The walking dead that breathe fire: how hard, 0 not at all; `burning` or only its pilot flame.
  float fire = 0;
  // When it caught fire and will be out; `fire_until_ms` 0: it burns for good.
  int32_t fire_from_ms = 0, fire_until_ms = 0;
  bool carries = false;  // a match's: a side's documents, seen over its head
  int32_t team = 0;
  float girth = 0;  // how wide against a common body; 0: nothing bumps into it
  bool stands = false;
  bool burning = false;
  bool large = false;
  bool own = false;  // the viewer's body, drawn only in mirrors
  // An older game's monster in his place (rtcw_guest_scene.hpp), and the frame it is in; 0:
  // himself.
  int32_t guest = 0, guest_frame = 0;
  ToldDeath death{};                         // a film's: how it died and how long ago
  std::shared_ptr<const MovedBody> moved{};  // a film's: its face and limbs as that has them
};

// What such a monster fired that strikes at once: a rail, or its lightning or tongue.
struct RtcwGuestLine {
  std::array<float, 3> from{}, to{};
  int32_t entity = 0;  // that tells it
  int32_t owner = 0;
  int32_t strand = 0;  // the guest whose lightning or tongue it is; 0: a rail
};

// A fighter plane's own: its propeller turns, and its two guns flame.
enum class RtcwPlane : uint8_t { kNone, kFlies, kFires };

// What a weapon lies on, if that model is there: the weapon hangs on its tag of `word`.
struct RtcwSceneStand {
  int32_t model = 0, word = 0;  // `word` 0 is the plain tag
  ge::gen3::FigureAxes axes{};
};

// Another game's item lying where one of this game's does (rtcw_worn_items.hpp).
struct RtcwSceneWornItem {
  int32_t item = 0;  // this game's own row; 0: it is itself
  float lift = 0;
  float yaw = 0;  // as it was placed; one that goes round does so by its own game (item_motion.hpp)
};

struct RtcwSceneModel {
  int32_t entity = 0, model = 0;
  float origin[3] = {};
  ge::gen3::FigureAxes axes{};  // forward, left, up; longer than 1 where it is drawn larger
  int32_t frame = 0, before = 0;
  float back = 0;      // how much of `before` shows
  bool shone = false;  // keeps a little light of its own
  bool item = false;   // brightens while it is looked at
  bool flies = false;  // thrown or fired, a smoke apart, which one of the grenades' files is too
  bool hook = false;   // Quake II's grapple's (cr_grapple)
  ge::gen3::FigureAxes upright{};  // an item's own turn at its own size, on no side and no stand
  bool treasure = false;           // glows when it is looked at
  bool steams = false;             // a hot meal, or a wreck that smokes
  RtcwPlane plane = RtcwPlane::kNone;
  bool scenery = false;    // a map's model that only stands there
  bool casts = false;      // at cg_shadows 2; what flies, moves or breaks does not
  int32_t gunner = -1;     // a match's mounted gun: who is at it
  RtcwSceneWornItem lies;  // drawn so where the packs of the game worn are open
  int32_t guest_shot = 0;  // sent by a guest monster: the mark it carries (rtcw_worn_casts.hpp)
  int32_t worn = 0;        // sent by another game's weapon worn over this one; 0: by none
  RtcwSceneStand stand;
  // Drawn in its place where the game's packs lack `model`: most guns have none made to lie about.
  int32_t instead = 0;
  ge::gen3::FigureAxes instead_axes{};
};

// A grapple's hook out in the world (Quake II's, lent), and who threw it.
struct RtcwSceneHook {
  int32_t entity = 0, owner = 0;
  float at[3] = {};
};

struct RtcwSceneBrush {
  int32_t entity = 0, brush = 0;
  float origin[3] = {}, angles[3] = {};
};

// A light an entity throws.
struct RtcwSceneLamp {
  float origin[3] = {}, colour[3] = {};
  float reach = 0;
};

// What was left smoking: a broken gun, or something burnt black.
struct RtcwSceneFume {
  int32_t entity = 0;
  float origin[3] = {};
  bool black = false;
};

// The server's rule, by its number.
enum class RtcwBreath : uint8_t { kNone, kInTheCold, kAll };

struct RtcwScene : GameScene {
  int32_t time_ms = 0;
  int32_t looks = 0;  // the book's rows of figures, met yet or not
  // Who stands in those rows, where somebody else may have since the level was read: a film's.
  std::vector<std::string> people;
  std::vector<RtcwSceneFigure> figures;
  std::vector<RtcwSceneModel> models;
  std::vector<RtcwSceneHook> hooks;
  std::vector<ge::classic::RtcwNozzle> flames;  // fire traps and what burns by itself
  std::vector<RtcwBoltSource> coils;            // that throw lightning
  std::vector<RtcwColumn> columns;              // of snow and bubbles
  std::vector<RtcwSceneBrush> brushes;
  std::vector<RtcwSceneBrush> standins;  // solid as these, but drawn as a model of `models`
  std::vector<RtcwSceneGlow> glows;
  std::vector<RtcwSceneBox> bodies;  // everything upright and solid but the viewer
  RtcwHeldTold hand;                 // the viewer's own weapon; `rtcw_scene` leaves it as it is
  std::vector<RtcwSceneLamp> lamps;
  std::vector<RtcwSceneFlight> flights;  // what leaves a trail or carries a light
  std::vector<RtcwSceneHit> hits;        // what struck, told for as long as its entity is sent
  std::vector<RtcwSceneBeam> beams;      // searchlights
  std::vector<RtcwSceneWreck> wrecks;
  std::vector<RtcwSceneFume> fumes;  // what smokes after a match's fights
  std::vector<RtcwHaunt> haunts;     // who may call spirits
  std::vector<RtcwGate> gates;       // that let one through
  // Whose breath is seen; `rtcw_scene` leaves it as it is.
  RtcwBreath breath = RtcwBreath::kInTheCold;
  bool night = false;  // through the night scope (rtcw_night.hpp); left as it is too
  RtcwHead head;       // the player's own; `rtcw_scene` leaves it as it is
  const ge::classic::RtcwWorn* worn = nullptr;  // the other game whose weapons players hold
  std::vector<RtcwGuestLine> guest_lines;       // the older games' monsters'
  std::vector<RtcwSign> signs;  // over players' heads; `rtcw_scene` leaves them as they are
};

struct RtcwWornLook;
// The look of the other game's weapon that `hit` was struck by; null: one of this game's own.
const RtcwWornLook* rtcw_struck_by(const RtcwScene& scene, const RtcwSceneHit& hit);

struct RtcwSceneIn {
  std::span<const ge::classic::RtcwEntityState> entities;
  int32_t time_ms = 0;
  int32_t own_client = -1;  // the viewer's, -1 none
  float between = 1;        // the share of the way from the last server frame to this one
  bool wire = false;        // `entities` carry a multiplayer client's type numbers
  const ge::classic::RtcwWorn* worn = nullptr;
  RtcwTagModels* tags = nullptr;         // null: hung things stand at their owners' middles
  std::span<const RtcwPole> poles = {};  // since when each does what it does
};

// The turn of a thing that flies along `along` (up when it is at rest), rolled `degrees` about it.
ge::gen3::FigureAxes rtcw_flying_axes(const float (&along)[3], float degrees);

void rtcw_scene(const RtcwSceneBook& book, const RtcwSceneIn& in, RtcwScene* out);

}  // namespace shooters_edge::client
