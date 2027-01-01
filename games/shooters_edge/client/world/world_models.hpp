// THE THINGS IN THE WORLD AS THE WINDOW DRAWS THEM: every model the server precached (the items,
// the armour, the health and ammo boxes, the weapons lying about, the torches' flames, the other
// players, the monsters, the missiles) loaded once a map from the packs, then drawn each frame
// where the server's entities and its static entities stand.
//
// - LOADED (`read_models` on any thread, then `create_models` on the GPU, while the world's frame
//   is made): each name on the server's model
//   list read by the game's adapter (game_adapter.hpp's `open_model`) into its form: a
//   vertex-animated model as one morph model a skin, a sprite as sprite frames, a brush item (a
//   health box, an ammo crate) as one morph model of its faces (app/classic_models.hpp). A skin
//   the game's files hold a picture for is drawn from that picture, its transparent texels holes
//   (render/morph.hpp's `kMarkHole`); the rest are the enhanced cache's upscaled copies when
//   `cache` names one and the atlas holds them all (else the pack's own, every one). The map's own
//   brush models
//   ("*1", ...) are the map's, not these. A torch's flame (`flame.mdl`, `flame2.mdl`) is also
//   loaded bare, its stick and cage without the painted flame, for the frames whose effects burn
//   the flame instead.
// - PLACED (`place_models`, each frame from the server): every live entity with a model but the
//   local player (whose eyes the camera is), then the static ones; its frame, skin, angles and
//   colours as the server holds them.
// - DRAWN (`prepare_models`, `encode_models`): a group of frames plays at its intervals (flowing
//   between them with `Placed::lerp`), an animation drawn between its last two frames
//   (`Placed::frame_from`, model_lerp.hpp: the GPU blends the two frames' vertices); a model
//   flagged to spin turns; each one lit by the lightmap on the floor under it (taken again only
//   when it moves), shaded from above, the frame's dynamic lights (a muzzle's flash, a rocket's
//   glow, an explosion) added from their side as they are to the floor, a fullbright texel glowing;
//   a player's shirt and pants in his own colours. The nearest `kMaxMorphDraws` are drawn. One
//   short of whole (`Placed::warp`, a spawn or a teleport) is drawn warped and holds still for TAA.
//
// ge:summary The window's models: items, weapons, flames, players, loaded from the packs and drawn
// ge:keywords world-models create_models read_models place_models prepare_models encode_models
// ge:keywords placed-model effect-models s_explod bolt effect_model
// ge:keywords items armour health weapons flames torches players statics entity-models morph
// ge:keywords sprites bare-flames topcolor bottomcolor place_brushes place_brush_models doors plats
// ge:keywords rotating-brush-models func_rotating rotate_object
// ge:keywords r_models_upscale enhanced-skins cached_skins replacement-skin skin-stand-in
// ge:keywords body_triangles shapes warp-ash dynamic-lights model-lighting filtered_models
// ge:keywords player-figures choose_look worn_slot drawn_kind carried-weapons skin-files
// ge:keywords place_returning hologram_of returning-items item-hologram r_respawns
// ge:skill render shooter morph
#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/material_draw.hpp"
#include "bsp/lamp_flares.hpp"
#include "bsp/map.hpp"
#include "bsp/surface_maps.hpp"
#include "gpu/device.hpp"
#include "morph/feet.hpp"
#include "render/frame.hpp"
#include "render/morph.hpp"
#include "render/morph_living.hpp"
#include "render/sprites.hpp"
#include "render/xray.hpp"
#include "shooters_edge/app/classic_models.hpp"
#include "shooters_edge/classic/enhance/hologram.hpp"
#include "shooters_edge/classic/vweps.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/figures/fallen_draw.hpp"
#include "shooters_edge/client/figures/figure_box.hpp"
#include "shooters_edge/client/figures/figures_living.hpp"
#include "shooters_edge/client/figures/model_filters.hpp"
#include "shooters_edge/client/figures/model_lamps.hpp"
#include "shooters_edge/client/figures/own_body.hpp"
#include "shooters_edge/client/figures/talking_draw.hpp"
#include "shooters_edge/client/figures/told_death.hpp"
#include "shooters_edge/client/hud/signs.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::effects {
struct LightWay;  // effects.hpp
}  // namespace shooters_edge::effects

namespace ge::classic {
struct OwnFigure;  // classic/own_figure.hpp
struct OwnItem;    // classic/own_items.hpp
struct OwnItems;
struct OwnSheet;    // classic/own_weapons.hpp
struct OwnWeapons;  // classic/own_weapons.hpp
}  // namespace ge::classic

namespace ge::glass {
struct Plan;
}

namespace shooters_edge::client {

struct Burning;  // client/effects/burning.hpp: each body's burn, drawn on its skin

// One entity as the server holds it, map units and degrees.
// The first lamp's `entity` (hung_lamps.hpp), the rest counting down from it: past every static's.
inline constexpr int kHungLamp = -1000000;
// And the first of the map's own torches the window stands (`with_torches`).
inline constexpr int kMapTorch = -2000000;

struct Placed {
  int entity = 0;  // a static: -1 - its index
  int modelindex = 0;
  int frame = 0, skin = 0;
  int carried = 0;  // a second model drawn with it on its frame (a carried weapon); 0 none
  // Quake's visible weapon (games/shooters_edge/classic/vweps.hpp): the server's index into its
  // list of the weapon this player holds (0 none), and `vwep_bare`: drawn without his own gun even
  // with none (a server recording's body on a death frame). `filtered_models` swaps the body and
  // adds the weapon (WorldModels::vweps).
  int vwep = 0;
  bool vwep_bare = false;
  // Its animation drawn between frames (model_lerp.hpp): `frame_from` the frame group it is
  // leaving (-1: none) and `frame_f` the share of the way to `frame` (1: there); `lerp` flows a
  // looping group (a torch's flame) between its own frames too. Off: each frame as the server
  // holds it.
  int frame_from = -1;
  float frame_f = 1;
  bool lerp = false;
  int effects = 0;  // the entity's effect bits (kGlow...)
  // Quake II's look (q2_look.hpp): its light pulsing (an item's glow) and a coloured shell
  // over it (quad damage, invulnerability, a power shield's hit), `shell_rgb` its flat colour.
  bool pulse = false, shell = false;
  uint32_t powers = 0;  // the powers it wears (classic/power_looks.hpp's WornPower), r_powerups'
  bool bleeds = false;  // a body's piece by its bits (Quake II's gib bit), not its model file
  bool green_blood = false;  // its blood green (Quake II's green gib bit)
  bool flies = false;        // Quake II's corpse with flies round it (its flies bit)
  bool shell_only = false;   // its shell alone, no plain draw under it (a power screen's plate)
  // A Quake II entity's animation bits (its effects' ANIM01, ANIM23, ANIM_ALL, ANIM_ALLFAST;
  // q2_look.hpp's q2_texture_frame): a brush model's texture frame, a model's or a sprite's own
  // frame, cycled on the picture's clock; -1 elsewhere, its textures on the map's clock.
  int q2_anim = -1;
  float shell_rgb[3] = {0, 0, 0};
  bool turns = false;  // it turns about its yaw on the picture's clock (the rules' world says so)
  // Rules not Quake II's wearing its items (classic remix): it turns as Quake II's own item of
  // the same model does (`ModelKind::q2_turns`) and glows as it does (`q2_glows`), since those
  // rules have no word for either.
  bool turns_as_q2 = false;
  bool spinning = false;  // Quake II's spinning lights: upside down, 500 degrees a second
  bool bobs = false;      // Quake II's bob bit: rising and sinking 5 units
  // Quake II's render bits: lit full whatever the room, or never darker than a tenth.
  bool full_bright = false, min_light = false;
  bool bolt = false;       // a Quake II blaster's bolt (its trail bit): InPlace::full_lit_once
  bool no_shadow = false;  // Quake II's render bit: it casts no ground shadow (model_shadow.hpp)
  bool hung = false;       // a lamp of the room itself (hung_lamps.hpp): lit, and shades nothing
  float hung_on[3] = {0, 1, 0};  // hung: the way its ceiling or wall faces, engine axes
  float glow = 1;                // how strongly its glowing texels shine (a hung lamp's glass)
  // Seen through infra-red goggles: its skin times pure red, no light of the room, no glow.
  bool infra_red = false;
  // The player's own body seen from his eyes (v_body, own_body.hpp): drawn only below `cut_y`
  // (world y, m), its head and neck hidden; it casts no shadow of its own (the whole self does).
  bool cut = false;
  float cut_y = 0;
  float alpha = 1;  // how much of it shows, 0..1 (a mod's or the map's `alpha`; 1 solid)
  float scale = 1;  // its size about the origin (a mod's `scale`)
  float colormod[3] = {1, 1, 1};  // its light tinted, glowing texels kept (a mod's `colormod`)
  // An item coming back as a hologram (r_respawns, shooters_edge/classic/enhance/hologram.hpp): the
  // share of its light that is the hologram's blue, and the blue shell over it (0: none).
  float holo_blue = 0, holo_shell = 0;
  sh::Vec3f origin, angles;
  uint32_t top = models::kShirtRow, bottom = models::kPantsRow;  // palette rows for the tints
  // A player's `skin` (its user info's: the picture `skins/<name>.pcx` its figure wears, chosen
  // by `player_skin_morph`); empty: none named.
  std::string skin_name;
  // A picture it wears in place of its model's own skin, by its path in the game's files (Quake
  // II's custom skin: the skin number naming a picture of the server's list); empty: its own.
  std::string skin_picture;
  // A player's `model` (its user info's: the figure in `players/<model>/` it is drawn as, over the
  // game's own); empty: none named.
  std::string model_name;
  // Its side as the viewer sees it (teamskin, enemycolor: `models::side_of`); none: not a player.
  models::Side side = models::Side::none;
  // A fallen body (fallen_figures.hpp): its place in the pool, drawn there about its middle
  // (`origin`) whatever its angles and frame say; -1: a figure as its game animates it.
  int fallen = -1;
  ToldDeath death;  // a film's: how it died and how long ago (told_death.hpp)
  ToldFace face;    // and its mouth and its head (told_face.hpp), drawn from place `talks` of the
  int talks = -1;   // pool (talking_draw.hpp), once there
  int rides = -1;   // carried by the figure there, whose hand the film moved
  // Its warp (world_fx.hpp, warps.hpp): short of whole an alias model is drawn dissolving to ash
  // or out of it (render/morph.hpp's MorphWarp).
  ge::render::MorphWarp warp;
};

// A player's box, map units above and below his origin: the warp's dissolve spans it.
inline constexpr float kBoxLowUnits = -24, kBoxHighUnits = 32;

// THE LIGHT ON A MATERIAL (a held weapon's or a worn skin's with has_material). Its colours are
// what it is made of, as seen under full light, where a classic skin has its own light painted in
// and is meant to be shown up to twice as bright. At those levels black iron would turn silver. So
// its light shows as it adds up to kMaterialKnee, and past it eases toward kMaterialMost.
inline constexpr float kMaterialKnee = 0.7f, kMaterialMost = 1.2f;

// THE EFFECTS' OWN MODELS: what the classic client draws for a temporary entity, loaded by the
// window after the server's list whether the program precached them or not (a pack without one
// draws nothing in its place, silently): the explosion's sprite and the three bolts' segments. A
// placed one's modelindex is the server's list's size plus its slot here (`effect_model`).
// `loc_draw`'s marker is a head: Quake's the player's, Quake II's the ancient head (each game's
// pack has only its own, so the other draws nothing).
// `figure_q2`: what a Quake II player's model 255 ("the client's own") is drawn as, in the look his
// slot names (`Placed::skin_name`), when a recording or a joined server sends one.
// `q2_fx` on: Quake II's model effects (q2_model_fx.hpp's Q2FxModel, in its order). `bubble` after
// them: the bubble the engine draws under r_bubbles (enhance's replace.hpp), made at load
// when the pack has no such sprite, so a game whose bubbles are specks on the wire (Quake II's
// trails) draws the same bubble as a game whose bubbles are sprites.
enum class EffectModel : uint8_t {
  explosion,
  bolt,
  bolt2,
  bolt3,
  place_q1,
  place_q2,
  figure_q2,
  q2_fx,
  hook_segment = q2_fx + 5,  // a grapple's cable (hook_cable.hpp)
  bubble = q2_fx + 9
};
inline constexpr const char* kEffectModels[] = {"progs/s_explod.spr",
                                                "progs/bolt.mdl",
                                                "progs/bolt2.mdl",
                                                "progs/bolt3.mdl",
                                                "progs/h_player.mdl",
                                                "models/items/c_head/tris.md2",
                                                "players/male/tris.md2",
                                                "models/objects/r_explode/tris.md2",
                                                "models/objects/explode/tris.md2",
                                                "models/objects/smoke/tris.md2",
                                                "models/objects/flash/tris.md2",
                                                "models/monsters/parasite/segment/tris.md2",
                                                "models/ctf/segment/tris.md2",
                                                "sprites/s_bfg2.sp2",
                                                "models/proj/lightning/tris.md2",
                                                "models/proj/beam/tris.md2",
                                                "progs/s_bubble.spr"};
static_assert(std::size(kEffectModels) == size_t(EffectModel::bubble) + 1);
inline int effect_model(int listed, EffectModel m) { return listed + static_cast<int>(m); }
inline int effect_model(const Listen& l, EffectModel m) {
  return effect_model(l.server ? static_cast<int>(l.server->models.size()) : 0, m);
}
// Quake II's model 255: the player's own figure, from his client info.
inline constexpr int kQ2OwnLook = 255;

// The effect bits a power held lights its holder with (the mod's EF_DIMLIGHT, EF_BLUE, EF_RED).
inline constexpr int kGlow = 8, kGlowBlue = 64, kGlowRed = 128;

// A carried model's entity number: its holder's plus this, so its last pose is its own.
inline constexpr int kCarriedEntity = 1 << 20;
inline constexpr int kPlateEntity = 1 << 21;  // a power screen's plate: its bearer + this
// A fallen body nobody is any more (its player lives again): this plus its place.
inline constexpr int kFallenEntity = 1 << 22;
// What a player wears (the flag on his back): its bearer plus this.
inline constexpr int kWornEntity = 1 << 23;

// v_body (own_body.hpp): the player's own figure as drawn from his eyes: `self` stood upright,
// turned to the cut's yaw, cut above its height, its shadow left to `self`.
Placed own_body_figure(const Placed& self, const OwnBodyCut& cut);

// Every entity to draw this frame (not the local player); a carried model right after its holder.
struct ModelKind;

// The angles (degrees) `p` is drawn at on the picture's clock `t` (s): its own, an item's turn
// where it lies (a spinning model, Quake II's turning items) and Quake II's spinning lights; what
// the drawn model and its shadow both turn by.
void drawn_angles(const ModelKind& k, const Placed& p, double t, float ang[3]);

void place_models(const Listen& l, std::vector<Placed>& out);

// An item taken and coming back (the rules' world's `back_in`): where it will lie, as it will show,
// and the seconds until it does on the server's clock.
struct Returning {
  Placed item;
  double in_s = 0;
};
// Every item coming back within `within_s` (none in a game whose rules cannot say).
void place_returning(const Listen& l, double within_s, std::vector<Returning>& out);
// `item` drawn as the hologram `h` (its see-through share, blue light and shell).
Placed hologram_of(const Placed& item, const ge::classic::HologramLook& h);

struct CachedSkins;  // a model's enhanced skins (world_models_internal.hpp)
// WHAT A MAP'S MODEL READS KEEP (`ModelLoad::memo`): every file opened and every enhanced skin set
// read, by name, so a list that grows mid-level (a demo's, a hosted game library's) reads only its
// new names; the world keeps one from its read to its last `remake_world_models`.
struct ModelMemo {
  std::unordered_map<std::string, std::shared_ptr<const OpenedModel>> opened;
  std::unordered_map<std::string, std::shared_ptr<const CachedSkins>>
      enhanced;  // by its cache, its name there and its size
  std::unordered_map<std::string, ge::render::MorphModel>
      morphs;                               // name#skin, as made from the file
  std::unordered_set<std::string> missing;  // names the files do not hold (or that did not read)
  // What a figure is made of for the body it leaves, by its file (fallen_makeup.hpp).
  std::unordered_map<std::string, MakeupLater> makeups;
};

struct ModelLoad {
  std::span<const std::string> names;  // the server's model list
  // The enhanced caches (`r_models_upscale`: shooters_edge/classic/enhance/cached.hpp), or null: a
  // model's skins and a box's textures drawn from their enhanced copies in the cache of the game
  // the file came from, when they are all there and the atlas holds them.
  ge::classic::GameCaches* caches = nullptr;
  // The visible weapons' list as the server named it (`//vwep`, shooters_edge/classic/vweps.hpp),
  // entry 0 the body; empty: none. Loaded after the effects' models, a file the pack lacks made
  // from it.
  std::span<const std::string> vweps;
  // The figures a match shows as the world is read, "model/skin" each ("": a slot no one is
  // in), for a game whose figures are no entry of the server's list (world_things.hpp: the
  // materials of everything it draws join the map's scene at the read).
  std::span<const std::string> figures{};
  // The list a game's things are numbered by where that is not `names` (world_things.hpp's
  // `ThingsRead::models`); empty: `names`.
  std::span<const std::string> listed{};
  // The reads kept from the last time (none: every file opened afresh).
  ModelMemo* memo = nullptr;
  // A figure of our own drawn for Quake's players and all that is made from it (r_player_model,
  // shooters_edge/classic/own_figure.hpp); null: the game's own. Kept past the read.
  const ge::classic::OwnFigure* own_figure = nullptr;
  // Our own weapons and ammunition boxes in the place of Quake's on the floor and in the players'
  // hands (cr_items se, shooters_edge/classic/own_weapons.hpp); null: the game's own.
  const ge::classic::OwnWeapons* own_weapons = nullptr;
  // Our own armour and health drawn in the game's places (`cr_items se`,
  // shooters_edge/classic/own_items.hpp); null: the game's own. Kept past the read.
  const ge::classic::OwnItems* own_items = nullptr;
  // Our lamps for the map's unseen lights (r_lamps, hung_lamps.hpp); null: none. Kept past the
  // read.
  const ge::classic::OwnItems* lamps = nullptr;
  // The game's own torch is read beside them for a map of the first family (kGameTorch).
  bool game_torch = false;
  // How much of the world's read is done, 0..1, written as it goes for a loading bar; null: untold.
  std::atomic<float>* share = nullptr;
  // The torch and the bowl of fire the map names are read for the window to stand at their places
  // (hung_lamps.hpp's `map_torches`): the map is another game's, whose rules are not running.
  bool map_torches = false;
};

// THE VISIBLE WEAPONS LOADED (shooters_edge/classic/vweps.hpp): entry `i` of the server's list is
// model kind `first + i`; `on` when the body loaded (or the list draws none, `-`), else the feature
// is off for the level. `draw` is r_drawvweps this frame (Quake II's cl_vwep: 0 draws each figure's
// own plain weapon in place of the one carried).
struct Vweps {
  uint32_t first = 0, count = 0;
  uint32_t dashes = 0;  // bit i: entry i is `-` (a weapon of none: the body alone)
  bool on = false, bodiless = false;
  bool draw = true;
};

// One server model as drawn.
struct ModelKind {
  enum class Is : uint8_t { none, alias, sprite, brush } is = Is::none;
  uint32_t first = 0;  // its first morph model (a skin each) or sprite frame
  static constexpr uint32_t kNone = ~0u;
  uint32_t bare = kNone;  // a flame's first morph model without its painted flame
  // A gunman whose file paints his gun's flash (ge::classic::painted_flash): the frame that shows
  // it, and the spare frame that is the same without it, shown instead where the engine's muzzle
  // fire burns there (InPlace::guns).
  uint32_t flash_frame = kNone, quiet_frame = kNone;
  // A Quake player's first morph model without what he holds (his gun, his axe: pieces of their
  // own, ge::classic::largest_piece), drawn as your own body in your eyes (v_body); kNone: none.
  uint32_t unarmed = kNone;
  // The engine's effect drawn in its place (shooters_edge/classic/enhance/replace.hpp's table:
  // "explosion", "flare", "bubbles", "fire.<kind>"; empty: none), and for a flare or bubble sprite
  // the made frame drawn instead (render/sprite_shapes.hpp).
  std::string_view effect;
  uint32_t made = kNone;
  // A missile named by a glow material (classic/shot_glow.hpp, effect "glow"): its picture's
  // turn, degrees a second, and its size, metres a texel.
  float glow_spin = 0, glow_scale = 0;
  models::Groups frames, skins;
  bool spin = false, synced = true;
  // A brush item in its own light (the classic look, InPlace::own_light_items): its morph model
  // with each face darkened by the item map's own light (app/classic_models.hpp's
  // morph_from_brush_lit) and the brightest face's light, lightmap units; kNone: none.
  uint32_t own_lit = kNone;
  float own_level = 1;
  // The light it is never drawn under in the modern look, lightmap units (lift_to_own_light): a
  // brush item's own brightest face's, or what one of ours in its place takes; 0: the place's.
  float least_light = 0;
  bool q2_turns = false;  // one of Quake II's items that turn where they lie (sq_turns)
  bool q2_glows = false;  // one of Quake II's items, whose light pulses where they lie
  // `worn` has its surface's pictures too (render/morph.hpp's MATERIAL): lit as what it is made of
  // where InPlace::relief says so, and then the whole picture is worn at every distance.
  bool worn_material = false;
  uint32_t flags = 0;  // a model file's effect flags (effects.hpp's kTrailGib, ...)
  // The colour its pack skin's glowing texels paint (linear, brightest channel 1) and their share
  // of the skin (0: nothing glows): what a grenade's red ends light round it (world_fx).
  float glow_rgb[3] = {0, 0, 0};
  float glow_share = 0;
  ge::render::SpriteFacing facing = ge::render::SpriteFacing::parallel;
  bool player = false;  // the players' own figure (kPlayerModel): it wears each one's skin
  // Quake II's player figure (`players/<folder>/tris.md2`) or a weapon carried on it
  // (`#<file>`, its file in the figure's folder, `carried`): drawn in each player's own look.
  bool figure = false;
  // A second-game figure's folder's plain `weapon.md2` (an index into the figure kinds): what it
  // carries under cl_vwep 0; kNone: none.
  uint32_t plain = kNone;
  std::vector<bool> resting;  // a player's figure: each frame a body lies still on (a death's last)
  std::string carried;
  // One of our own weapons carried in Quake II (`carried`): one still model, where it is in each
  // of the figure's frames (`frames` counts those); empty: a model with the frames of its own.
  std::vector<ge::classic::HeldPose> held_at;
  // Drawn for Quake's players (a `model` naming its folder): the frame of its own drawn
  // for each frame of the game's figure, by the frames' names (classic/figure_frames.hpp); empty:
  // the same frame.
  std::vector<int> frame_map;
  // The skin-only model its picture is in: a weapon of a figure's folder, a model a figure of
  // our own stands in for (ModelLoad::own_figure: one picture for them all), or an item of our own
  // (ModelLoad::own_items: one a group of items; ::own_weapons).
  uint32_t worn = ~0u;
  // A Quake player's figure from another game: its folder's `weapon.md2` (an index into the
  // figure kinds, in its own picture), drawn in its hand on the same frame; kNone: none.
  uint32_t held = kNone;
  // A figure of our own's picture: its texels a metre, its smaller copies the models after `worn`
  // (ge::classic::own_picture_step picks one by how large the figure is on the screen). 0: one
  // alone.
  double worn_texels_m = 0;
  uint32_t worn_halved = 0;  // so many of those copies are in `worn` itself (fit_atlas)
  std::string path;  // its file in the game's files ("progs/soldier.mdl"), as the list names it
  std::vector<std::string> frame_names;  // the players' own figure's frames' names (`player`)
  // A figure that leaves a body when it dies (v_ragdoll, fallen_figures.hpp): what it is made of,
  // once that is worked out (not valid: it keeps its game's death), what tells figures of one kind
  // from others (its marks), and each frame's step in a run of death frames (0: none).
  MakeupLater makeup;
  const void* kin = nullptr;
  std::vector<uint8_t> death_step;
  // Its face cut open to speak, when its game marked one (talking_face.hpp).
  std::shared_ptr<const FaceMesh> face;
  // For a film to move its painted face or its limbs (moved_face.hpp): where that face is, and
  // which of its points are one in the file (empty: neither can).
  const FrontFace* front = nullptr;
  std::vector<int> seams;
};

// THE PLAYERS' SKINS: the figure every player is drawn as, and the most pictures under `skins/`
// read with a map (each a skin-only morph model, kept while the atlas holds them).
inline constexpr std::string_view kPlayerModel = "progs/player.mdl";
// Quake II's figure's plain weapon (in its folder): what it carries under cl_vwep 0.
inline constexpr std::string_view kPlainWeapon = "weapon.md2";
inline constexpr size_t kMaxPlayerSkins = 32;
// Quake II's figures read with a map (every folder under `players/` with a figure), and the
// skins in them.
inline constexpr size_t kMaxFigures = 8;
// The skins worn at once (render/morph.hpp's slots): one read the first time it is worn, kept
// until a slot is wanted for another and it was worn longest ago.
inline constexpr size_t kSkinSlots = 32;

// A skin picture listed with the map: its key, read whole (Quake II's) or cut as Quake's
// game's, and its files in the order tried (.tga, .png, .pcx).
struct SkinFile {
  std::string key;
  bool whole = false;
  std::vector<std::string> paths;
};

// What a draw wears: a model's skin (render's kOwnSkin: its own) or a listed skin (`file`).
struct Worn {
  static constexpr uint32_t kNoFile = ~0u;
  uint32_t model = ge::render::kOwnSkin;
  uint32_t file = kNoFile;
};
using models::SkinChoice;

// THE FALLEN AS PLACED (fallen_figures.hpp): the bodies, what each is drawn as, and every living
// figure's last poses, which its body starts from.
struct FallenLook {
  Placed placed;      // as its entity was last drawn
  uint32_t rest = 0;  // the morph model it fell in: its rest frame, coordinates and skin
  ge::render::MorphBlood blood;
  ge::render::MorphBurn burn;
};
struct LivingFigure {
  struct Stamp {
    ge::render::MorphPose pose;
    uint32_t model = ge::render::kNoMaterial;  // the morph model; that: none yet
    double t = 0;
  };
  Placed placed;
  const void* kin = nullptr;
  Stamp now, before, long_before;  // the last drawn, and two at least kStampS apart
};
struct FallenFigures {
  FallenBodies bodies;
  FallenPool pool;
  std::vector<FallenLook> looks;  // a place each
  std::unordered_map<int, LivingFigure> living;
  uint32_t jumps = 0;                       // FallIn::jumps as the last frame had it
  std::vector<Placed> placed;               // the frame's list, the dead in it the bodies they are
  std::vector<FallenMover> movers;          // the brush models standing this frame
  std::vector<ge::core::Vec3> now, before;  // scratch
};

struct WorldModels {
  std::vector<ModelKind> kinds;  // by modelindex
  // The dead a game's own things draw (WorldThings::fallen), as of the last frame; null: `fallen`.
  const FallenBodies* things_fallen = nullptr;
  // The map's teleporters where they are drawn as standing water now (world_draw_glass.cpp), for
  // the effects that stir it; null: they are not.
  const ge::glass::Plan* portals = nullptr;
  // Where the level's teleporters send (classic/teleporters.hpp's teleport_exits, map units).
  std::span<const ge::shooter::Vec3f> exits;
  std::vector<Lamp> lamps;  // this frame's lamps a model is shaded by (model_lamps.hpp)
  // A vertex-animated model's pitch tips its nose up (Quake's entities), so it is drawn reversed;
  // false for a game whose every entity pitches nose-down (Quake II: GameAdapter::pitch_down).
  bool alias_pitch_up = true;
  std::vector<uint32_t> brush_of;  // by modelindex: the map's own brush model ("*N": N), or 0
  uint32_t brushes = 0;            // the map's brush models, the world's [0] among them
  ge::render::Morph morph;
  ge::render::Sprites sprites;
  bool has_morph = false, has_sprites = false;
  bool room_in_morph = false;  // `morph` reflects the room's cube (set_morph_probe)
  // The glow disc's made frame (gl_flashblend), ModelKind::kNone when there are no sprites, and the
  // screen's orange tint this frame from an eye inside one of the moment's lights (0..1).
  uint32_t glow_disc = ModelKind::kNone;
  // The flare's made frame for a map's own flares (Map::flares, under r_flares), and those flares,
  // one a lamp.
  uint32_t map_flare = ModelKind::kNone;
  uint32_t signs = ModelKind::kNone;  // the first of the signs' frames (signs.hpp)
  std::vector<ge::bsp::LampFlare> lamp_flares;
  double flash_tint = 0;
  // The living light (r_living, figures_living.hpp): the models' pipelines in it, made the first
  // frame it lights them, and each figure's light.
  ge::render::MorphLiving living;
  bool living_made = false;
  FiguresLiving in_living;
  // The living light at `at` (engine m; `normal` the face's, null for what hangs in the air), as
  // the marks and the blood there take it (world_fx.hpp's FxState::models); false where the map is
  // lit by its lightmaps. Set when the world is built.
  std::function<bool(const double at[3], const double* normal, float light[3])> room_light;
  models::LightProbe probe;
  struct Lit {
    sh::Vec3f at;
    float rgb[3] = {1, 1, 1};
    bool floor_found = false;  // the floor under it (its height and slope) for its shadow
    models::FloorUnder floor;
  };
  std::unordered_map<int, Lit> lit;        // by entity
  bool quiet_guns = false;                 // InPlace::guns, as last drawn
  uint32_t lamp_kinds = ModelKind::kNone;  // the first of our lamps' kinds (hung_lamps.hpp)
  uint32_t game_torch = ModelKind::kNone;  // the game's own torch, hung in place of ours
  // The map's own torch and bowl of fire, stood by the window (ModelLoad::map_torches).
  uint32_t map_torch[2] = {ModelKind::kNone, ModelKind::kNone};
  std::unordered_map<int, ge::render::MorphPose> last_pose;  // by entity
  // Each morph model's frames and triangles kept on the CPU (no skin): where a warp's ash lands.
  std::vector<ge::render::MorphModel> shapes;
  FallenFigures fallen;    // the dead as bodies (v_ragdoll)
  TalkPool talking;        // a film's faces
  FigureMemo figure_memo;  // the figures by a liquid as they stood (figure_boxes)
  std::unordered_map<uint32_t, ge::morph::Feet> feet;  // by morph model, once by a liquid
  std::unordered_map<uint32_t, float> radius;  // by morph model: its frame 0's radius, m (shadows)
  std::vector<ge::render::MorphDraw> morph_draws;
  std::vector<ge::render::SpriteDraw> sprite_draws;
  std::vector<std::pair<double, size_t>> near;  // scratch
  // The skins listed (skin_key -> its `skin_files` row) and the player's choice this frame.
  std::unordered_map<std::string, uint32_t> player_skins;
  SkinChoice skin_choice;
  Vweps vweps;
  // r_fullbrightskins this frame: how far a player (Quake's figure, a figure from a
  // folder) is lifted toward full light, unshaded at 1 (0..1).
  double fullbright = 0;
  // Quake II's figures (folder -> its kind in `figure_kinds`) and the weapons carried on
  // each ("<folder>/<file>" -> its kind there).
  std::unordered_map<std::string, uint32_t> figures, figure_carried;
  // Each figure folder's first picture listed (folder -> its `skin_files` row): Quake's
  // player whose skin the folder lacks wears it.
  std::unordered_map<std::string, uint32_t> figure_first_skins;
  std::vector<ModelKind> figure_kinds;
  // The skins listed (`player_skins` keys them) and where they are read from, and the slots.
  std::vector<SkinFile> skin_files;
  const SearchPath* files = nullptr;
  std::vector<uint8_t> palette;
  bool skin_fullbrights = true;  // false: a worn skin's fullbright range lit as the rest of it
  float map_flares = 1;          // the game's (GameProfile::map_flares)
  struct Slots {
    std::vector<uint32_t> of_file, file_in;  // a file's slot; a slot's file
    std::vector<uint64_t> used;              // the frame each slot was last worn
    std::vector<bool> failed;                // a file that read in no form
    uint64_t frame = 0;
  } slots;
};

// The pictures `placed` wear (`Placed::skin_picture`) listed beside the skins the first time one is
// seen, each read the first time it is worn (`worn_slot`).
void list_worn_pictures(WorldModels& m, std::span<const Placed> placed);
// The kind `p` is drawn as, and what it wears: a player in their own skin, a second-game player as
// their own figure, the weapon they carry from its folder.
const ModelKind& drawn_kind(const WorldModels& m, const Placed& p, Worn* worn);
// The slot listed skin `file` is in, read into the slot worn longest ago the first time; kNoSlot
// when it does not read or every slot is worn this frame.
uint32_t worn_slot(ge::gpu::Device& d, WorldModels& m, uint32_t file);

// The models read and their skins decoded, on the CPU (any thread: it reads the files and the
// cache, no GPU), for `create_models` to upload.
struct SkinsAhead;  // the enhanced skins still being unpacked (world_models_enhanced.cpp)
struct ModelsRead {
  std::vector<ModelKind> kinds;
  bool alias_pitch_up = true;  // WorldModels's, from the game's adapter (GameAdapter::pitch_down)
  std::vector<uint32_t> brush_of;
  uint32_t brushes = 0;
  std::vector<ge::render::MorphModel> morphs;
  // The pictures of our own things among them, each with its smaller copies after it (fit_atlas).
  std::vector<uint32_t> own_sheets;
  std::vector<ge::render::SpriteFrame> frames;
  uint32_t glow_disc = ModelKind::kNone;  // the glow disc's frame among them (gl_flashblend)
  uint32_t map_flare = ModelKind::kNone;  // the flare's, for the map's own flares (r_flares)
  uint32_t signs = ModelKind::kNone;      // the signs' over players' heads, the first (signs.hpp)
  std::vector<ge::bsp::LampFlare> lamp_flares;
  FallenPool fallen;  // the fallen bodies' models among the morphs (fallen_draw.hpp)
  TalkPool talking;   // and those of the faces that speak (talking_draw.hpp)
  ge::render::TintRamps ramps;
  models::LightProbe probe;
  std::unordered_map<std::string, uint32_t> player_skins;  // skin key -> its `skin_files` row
  std::unordered_map<std::string, uint32_t> figures, figure_carried;
  // Each figure folder's first picture listed (folder -> its `skin_files` row): Quake's
  // player whose skin the folder lacks wears it.
  std::unordered_map<std::string, uint32_t> figure_first_skins;
  std::vector<ModelKind> figure_kinds;
  std::vector<std::string> player_frames;  // the game's figure's frames' names, in order
  Vweps vweps;
  uint32_t lamp_kinds = ModelKind::kNone;  // the first of our lamps' kinds (hung_lamps.hpp)
  uint32_t game_torch = ModelKind::kNone;  // the game's own torch, hung in place of ours
  // The map's own torch and bowl of fire, stood by the window (ModelLoad::map_torches).
  uint32_t map_torch[2] = {ModelKind::kNone, ModelKind::kNone};
  std::vector<SkinFile> skin_files;
  const SearchPath* files = nullptr;  // where the skins are read from (it outlives the models)
  std::vector<uint8_t> palette;
  bool skin_fullbrights = true;       // the game's (GameProfile::skin_fullbrights)
  float map_flares = 1;               // the game's (GameProfile::map_flares)
  std::shared_ptr<SkinsAhead> ahead;  // between start_models and finish_models
  // The maps a player gives with a model's skin (classic/content/own_maps.hpp), by its entry in
  // `morphs`: worn when the skins are settled.
  std::vector<std::pair<uint32_t, ge::bsp::SurfaceMaps>> own_maps;
};
// Reads `load.names` through `game`'s adapter and `palette`; a file missing or refused is
// reported once and drawn as nothing.
ModelsRead read_models(const SearchPath& files, std::span<const uint8_t> palette,
                       const ge::bsp::Map& map, const ModelLoad& load,
                       const GameAdapter& game = home_adapter());
// The same in two halves, for a load that reads its map in between: `start_models` opens the
// models and starts unpacking their enhanced skins on threads of their own, `finish_models` waits
// for those and does what needs the map. `load.memo` outlives both.
ModelsRead start_models(const SearchPath& files, std::span<const uint8_t> palette,
                        const ModelLoad& load, const GameAdapter& game = home_adapter());
void finish_models(ModelsRead& m, const ge::bsp::Map& map);
// The models read uploaded; the passes join `pipelines` (finished by the caller).
void create_models(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines, WorldModels& m,
                   const wgpu::BindGroupLayout& frame, ModelsRead read);
// Where the map's own brush models stand this frame (doors, plats, buttons): each one an entity
// of `placed` holds offset by that entity's origin and turned by its angles (a rotating door, a
// fan); one no entity holds (removed by the game) is hidden. Empty when the models were loaded with
// no server's list. `rest` (a 46 map's models where it built them; empty otherwise): those the
// list does not name stand there, as `place_brush_models` has them, and with `running` false (no
// game's frame: the map alone) every one of them does.
void place_brushes(const WorldModels& m, std::span<const Placed> placed,
                   std::span<const ge::bsp::app::PlacedModel> rest, bool running, double t,
                   std::vector<ge::bsp::app::Mover>& out);
// The same for a map drawn by its materials (bsp/app/material_draw.hpp): each of the map's brush
// models an entity of `placed` holds, where it stands and as it is turned, in the entities' order.
// One the list names and no entity holds is left out: the game shows what it sends. One the list
// does not name yet (a recording's list grows as its doors come into sight) stands as `rest` has
// it, after the others.
void place_brush_models(const WorldModels& m, std::span<const Placed> placed,
                        std::span<const ge::bsp::app::PlacedModel> rest,
                        std::vector<ge::bsp::app::PlacedModel>& out);
// This frame's draws of `placed` at `view` (its time the animations' clock), lit `brightness`
// times the lightmap under each and never under `minlight` (the world's own: ba::Options's
// brightness and minlight), `smooth` texels; with `in_place` the pack's effects the engine draws
// instead: a torch's flame drawn bare (the modern look's burning gas, `r_flames`, is the flame),
// a flare a soft added glow (`r_flares`), a bubble a clear ball with a bright rim that wobbles as
// it rises (`r_bubbles`); of the bubbles the game blows only `bubbles_share` is drawn, the pack's
// sprites and the made ones alike (`r_bubbles_share`).
struct InPlace {
  // explosions: the engine's blast is drawn where the game shows the pack's explosion sprite (an
  // entity the game's own logic turns into one as its shot bursts), so the sprite is left out.
  bool flames = false, flares = false, bubbles = false, explosions = false;
  bool guns =
      false;  // the monsters' muzzle fire is the engine's: their painted flashes stay folded
  double bubbles_share = 1;
  // r_powershells and r_itempulse (power_shells.hpp's power_look): a power's coloured shell over
  // its carrier and an item's pulsing light, in either game.
  bool power_shells = false, item_pulse = false;
  // cl_nobob: an item the game marks to float (Quake II's bob bit) drawn still.
  bool items_still = false;
  // Quake II's model light (shooters_edge/classic/app/q2_fx_switches.hpp; the look's
  // `model_light`): every model's light times `light`; `flat` (gl_dotshading 0) lit evenly, no side
  // brighter; `roll_hack` (cl_rollhack) every other player's figure (not `self`, the player's own)
  // leaning the other way.
  double light = 1;
  bool flat = false, roll_hack = false;
  int self = 0;
  // The view's height, pixels (0: not told): how large a figure stands in the picture.
  uint32_t view_px = 0;
  // The models' ground shadows (model_shadow.hpp's mode: 0 none, 1 under each, 2 fading).
  int shadows = 0;
  // gl_flashblend: each of the moment's lights drawn as a glow disc
  // (shooters_edge/classic/flash_blend.hpp).
  bool flash_blend = false;
  // The modern look (r_beams): Quake II's blaster bolt drawn in its painted colour at the eye's
  // white, its glowing texels not added again on top, so the picture's tone keeps its yellow and
  // red instead of washing a doubled red to pink and white (its streak and glow are the beam's).
  bool full_lit_once = false;
  // vid_ref soft in the classic look: every model lit as the software renderers lit them, one
  // grey light from the floor under it (Quake II's read down the map's tree, `light_point`; a
  // dynamic light adds to its ambient in Quake, to both in Quake II), its ambient held to a painted
  // 128 and the two together to 192, its lit side facing the map's +x whichever way the eye looks.
  bool soft_light = false;
  // r_colored_lights 0 (look.hpp's `lights_coloured`): the map's light on every model grey.
  bool grey_light = false;
  // The classic look: a brush item (Quake's health and ammo boxes, its exploding crates) lit by
  // its own map's light, as the games drew one (no floor light, no dynamic light, no side), never
  // by the floor under it.
  bool own_light_items = false;
  // The modern look's r_relief: a model whose picture has its surface's lit by its bumps and shine.
  bool relief = false;
  // The signs over players' heads this frame (signs.hpp).
  std::span<const SignDraw> signs;
};

// The modern look's light on a brush item never under the classic look's: `own` (the item map's
// own light at the frame's brightness and tint, per channel) is the least `g` is lit by, its
// ambient and shade raised alike so the shading keeps its form, its brightest face (ambient and
// shade together) lit as `own` (world_models.cpp).
void lift_to_own_light(ge::render::MorphDraw& g, const float own[3]);

// The fallen bodies among `placed` (fall_models) are drawn from the pool.
// `dynamic` is the frame's dynamic lights (a muzzle's flash, a rocket's glow, an explosion, a
// power's glow: what bsp_draw adds to the walls' lightmaps), at `dynamic_strength`: each adds to
// every model in its reach as it adds to the floor under it (effects.hpp's `dynamic_light_at`),
// from its side. `way` (the modern look's): the other figures in each light's way and the pools
// whose surfaces bend it (effects.hpp's LightWay); none, every light straight and unblocked.
void prepare_models(ge::gpu::Device& device, WorldModels& m, const ge::bsp::Map& map,
                    std::span<const Placed> placed, const ge::render::FrameView& view,
                    double brightness, double minlight, bool smooth, const InPlace& in_place,
                    std::span<const ge::bsp::app::DynamicLight> dynamic = {},
                    double dynamic_strength = 1, const Burning* burning = nullptr,
                    std::span<const std::pair<int, ge::render::MorphBlood>> bloodied = {},
                    const effects::LightWay* way = nullptr);
// The models' pipelines in the living light, once the world's own are made (kLooksLiving).
void add_living_models(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines, WorldModels& m,
                       const ge::bsp::app::BspDraw& bsp, const wgpu::BindGroupLayout& frame);
// Under the living light (`m.in_living` begun on a world before prepare_models, whose draws then
// carry their figures' numbers), after prepare_models: the lights that move and the figures handed
// to `bsp`'s light (`seen`: prepare_bsp_living's), which chooses the lights' tiles; the figures
// staged in those and any added since (prepare_ground_shades); then drawn, before the world.
void light_models_living(ge::gpu::Device& device, WorldModels& m, ge::bsp::app::BspDraw& bsp,
                         const ge::render::FrameUniforms* seen);
void prepare_models_living(ge::gpu::Device& device, WorldModels& m,
                           const ge::bsp::app::BspDraw& bsp);
void encode_models_living(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          ge::render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                          const wgpu::BindGroup& frame);
// The height a figure is cut at that is drawn nowhere and still throws its shadow: the player's own
// round the eye that looks out of it.
inline constexpr float kShadowAlone = -1e9f;

// The triangles of `p`'s model as `prepare_models` draws it at `time_s` (its frame and skin
// group): nine floats a triangle, its model's own frame (m). False for a sprite, a brush or none.
// A fallen body's (fallen_figures.hpp) are its model's own too, in their order, one torn through
// shrunk to a point; `as_torn`: the triangles it is drawn in, cut and all.
bool body_triangles(const WorldModels& m, const Placed& p, double time_s, std::vector<float>& out,
                    bool as_torn = false);
// Whether `p` is what a flame of the map's burns on: a torch of the game's (its painted flame its
// own), or one hung on a wall.
bool holds_flame(const WorldModels& m, const Placed& p);
// Its triangles as body_triangles gives a model's, without its painted flame.
void holder_triangles(const WorldModels& m, const Placed& p, std::vector<float>& out);
// The point `a`, `b` (barycentric from its first corner) of triangle `tri` of `p`'s model as it
// stands in its REST frame (frame 0), times its scale (m): where render/morph.hpp's MorphWound
// sits.
bool body_rest(const WorldModels& m, const Placed& p, double time_s, uint32_t tri, float a, float b,
               float out[3]);
// The tip of what `p` holds out at `time_s`: of its model's points as drawn, the one furthest along
// `forward` (world, unit), into `tip` (world, m). A monster's gun barrel, as its frame moves it.
// False for a sprite, a brush or none.
bool held_tip(const WorldModels& m, const Placed& p, double time_s, const double forward[3],
              double tip[3]);

// The models a frame draws: `placed` itself when `f` hides nothing and no player carries a
// visible weapon (no copy), else the ones it does not hide (model_filters.hpp: gibs, still bodies)
// copied into `kept` (reused), each player with a visible weapon (`Placed::vwep`, while
// `m.vweps` is on and draws) drawn as the list's body with the weapon right after him.
std::span<const Placed> filtered_models(const WorldModels& m, const ModelFilters& f,
                                        std::span<const Placed> placed, std::vector<Placed>& kept);

// The triangles `body` (nine floats a triangle, its model's own frame, m) of `p` stood in the world
// as it is drawn (its origin, its angles; `alias` for a model that pitches as the game's models
// do), appended to `out` (world m).
void placed_in_world(const WorldModels& m, const Placed& p, bool alias, std::span<const float> body,
                     std::vector<float>& out);
// THE PLAYERS SEEN THROUGH WALLS (client/tv/xray.hpp, demo_xray): every player's figure among
// `placed` posed at `time_s` as world triangles into `out`, one body each into `bodies`.
void player_bodies(const WorldModels& m, std::span<const Placed> placed, double time_s,
                   std::vector<float>& out, std::vector<ge::render::XrayBody>& bodies);

// THE MOVING CASTERS (the modern look's real-time lights, M54): the alias models of `placed`
// within kCasterReachM of the eye (players, monsters, items, shots, gibs; not a torch's flame,
// which is light) and the brush models of their own files (Quake's health and ammo boxes, its
// exploding crates; a map's doors and lifts keep the shadows its lightmaps hold),
// and `self` when given (the first-person player, never drawn, still casting), posed at `time_s`
// as prepare_models poses them, into `out` as world triangles (m, nine floats a triangle) for the
// BSP renderer's caster cubes (bsp_draw.hpp's set_shadow_casters).
inline constexpr double kCasterReachM = 24;
void shadow_casters(const WorldModels& m, std::span<const Placed> placed, const Placed* self,
                    const ge::render::FrameView& view, std::vector<float>& out,
                    std::vector<ge::bsp::app::CasterBox>& boxes);

// THE FIGURES IN THE LIQUIDS (world_extras.hpp's swim_extras and acid_extras): the box
// (figure_box.hpp, world m) of each alias model of `placed` and of `self` (the first-person player,
// never drawn) as prepare_models poses it at `time_s` (a fallen body where it lies), with its
// entity number, for those whose origin `near` keeps (`near(ctx, origin)`, world m: by a liquid),
// and of each piece of a body torn apart; into `out` (cleared). One that stands as it stood a frame
// ago keeps its box (`m.figure_memo`).
void figure_boxes(WorldModels& m, std::span<const Placed> placed, const Placed* self, double time_s,
                  bool (*near)(const void* ctx, const double at[3]), const void* ctx,
                  std::vector<FigureBox>& out);
// The eye's own player when `out` has no box of him (`own` his entity, 0 unknown: a demo's
// player, no figure for him): the classic player's box round the eye, appended when `near` keeps
// the eye. None from above (the live map's dive).
void own_figure(const Placed* self, int own, const ge::render::FrameView& view, bool from_above,
                bool (*near)(const void* ctx, const double at[3]), const void* ctx,
                std::vector<FigureBox>& out);

// The models after the opaque world; the sprites where the particles are drawn.
void encode_models(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                   ge::render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                   const ge::render::FrameTargets& targets, const wgpu::BindGroup& frame);
// The models and their blended sprites alone over a cleared picture (`targets`), as a pane of glass
// mirrors them (world_draw_glass.cpp) or a pool (world_extras_mirror.cpp): part `part` of `parts`
// of the pass `name`. `shadows`: no pass before it this frame has made the models' own.
void draw_mirrored_models(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          ge::render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                          const ge::render::FrameTargets& targets,
                          const ge::render::FrameGroup& frame, std::string_view name, int part,
                          int parts, bool shadows);
void encode_model_sprites(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                          ge::render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                          const ge::render::FrameTargets& targets, const wgpu::BindGroup& frame);
// The same into a pass shared with what is see-through, when no sprite writes the depth: false,
// nothing drawn, otherwise.
[[nodiscard]] bool draw_model_sprites(const WorldModels& m, const ge::gpu::PipelineSet& pipelines,
                                      ge::render::OverPass& over, const wgpu::BindGroup& frame);

}  // namespace shooters_edge::client
