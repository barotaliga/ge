// A MAP DRAWN BY ITS MATERIALS, IN THE WINDOW: what a 46 map (Quake III Arena's) brings to the
// world's frame (world_draw.hpp) beyond one picture a surface. A map of another family has
// none of this (`read_materials` answers null) and is drawn as before.
//
// - **The classic picture** (the classic look, `r_quality` 0): the whole frame is the picture
//   the map's materials draw, stage by stage, as the game's own renderer drew it
//   (bsp/app/material_draw.hpp), shown in the window's surface as the display showed it
//   (material_show.hpp). Nothing of the modern frame is drawn under it.
// - **The modern look** (`r_quality` 1 to 10): the map is the BSP renderer's, one picture a
//   surface under the engine's light, and what is no picture on a surface is played over that
//   frame (bsp/app/material_over.hpp): flames, beams and glows, fog volumes, the map's own sky
//   with the sun where its material says, and the view in a mirror or a screen.
//
// A world is read for the look it is made in; `world_reads_differ` asks for it again when the look
// changes to the other.
//
//   MaterialsReadPtr m = read_materials(files, map.name, map.file, classic, 2.5f);   // any thread
//   source.pictures = &materials_pictures(*m);                                  // for load_scene
//   read_materials_scene(*m, files, scene.map, sky, error);
//   WorldMaterialsPtr w =
//       create_materials(device, pipelines, std::move(m), bsp, layout, sky_pass, format);
//   size_materials(device, *w, bsp, width, height);       // with the frame's targets, and again
//
// The doors, lifts and portal cameras stand at rest (shooters_edge/classic/app/q3_map_places.hpp)
// until a game places them. What a game stands in the map beyond the map itself (figures,
// items, shots, their lights) is its module's (world_things.hpp), read with the look's scene and
// asked each frame: part of the classic picture, played over the modern frame.
//
// A map played by a game of another family (classic remix) has no classic picture: a 46 map is
// drawn as the modern look draws it in either look, under the engine's own figures, and a game
// whose things are drawn by materials stands them in a map that has none
// (`read_things_materials`).
//
// ge:summary The window's 46 maps: the classic picture at quality 0, stages over the modern frame
// ge:keywords world-materials q3 v46 classic-picture quality-0 modern-look material-over own-sky
// ge:keywords read_materials create_materials size_materials materials_view portal mirror fog
// ge:keywords world-draw window r_quality material-show
// ge:skill render bsp classic
// ge:test tests/shooters_edge_world_materials_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "assets/image.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/material_draw.hpp"
#include "bsp/app/material_show.hpp"
#include "bsp/app/sky_behind.hpp"
#include "bsp/map.hpp"
#include "bsp/pictures.hpp"
#include "gpu/device.hpp"
#include "gpu/pipeline.hpp"
#include "render/debug_views.hpp"
#include "render/fog.hpp"
#include "render/frame.hpp"
#include "render/glass.hpp"
#include "render/sky.hpp"
#include "render/view.hpp"
#include "render/xray.hpp"
#include "shooters_edge/classic/app/q3_fx_switches.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/figures/things_living.hpp"
#include "shooters_edge/client/world/world_things.hpp"

namespace ge::bsp::app {
enum class OverTurn : uint8_t;  // material_over.hpp
}

namespace shooters_edge::client {

struct FxFrame;
struct FigureBox;
struct GameAdapter;

// THE READ, on any thread.
struct MaterialsRead;
struct MaterialsReadDeleter {
  void operator()(MaterialsRead* r) const;
};
using MaterialsReadPtr = std::unique_ptr<MaterialsRead, MaterialsReadDeleter>;

// What `file` (the map `name`) asks of its materials, for the classic picture or the modern
// look, its flames played at `flame_pace` (1 as scripted), its light and curves as `look` says;
// null when it is not a 46 map. `game`: the game whose map it is, its scripts read by the rules
// its content row and the map's name ask (`content::material_rules_of_map`) and its adapter's
// `material_options`; null: the first rules. `played`: the game it is played in when that is
// another (classic remix), whose own scripts lie over the map's game's and are read by its rules.
MaterialsReadPtr read_materials(const SearchPath& files, std::string_view name,
                                std::span<const uint8_t> file, bool classic, float flame_pace,
                                const ge::bsp::app::MaterialLook& look = {},
                                const GameAdapter* game = nullptr,
                                const GameAdapter* played = nullptr);
// What the loaded `game` needs to stand its own things (ClientModule::make_things) in a map of
// another family (`name`), which is drawn as every such map is: its materials, and none of the
// map's. Read for either look, and played over the frame in both.
MaterialsReadPtr read_things_materials(const SearchPath& files, std::string_view name,
                                       float flame_pace, const ge::bsp::app::MaterialLook& look,
                                       const GameAdapter& game);
// The look Quake III Arena's own settings ask of a map read now (Q3FxSwitches: the map's light
// and the frame's brightened past white, the curves' detail).
// `coloured` false: every light grey (r_colored_lights, look.hpp's `lights_coloured`).
ge::bsp::app::MaterialLook q3_material_look(const ge::classic::Q3FxSwitches& on,
                                            bool coloured = true);
// The map's textures, one picture each in the map's order, for the scene's own read.
std::vector<ge::bsp::MapPicture>& materials_pictures(MaterialsRead& r);
bool materials_read_classic(const MaterialsRead& r);  // read for the classic picture
bool materials_read_map(const MaterialsRead& r);      // the map's own (not read_things_materials')
// The materials read (their book), for what the map reader asks of a texture by name.
const ge::bsp::MaterialBook& materials_book(const MaterialsRead& r);
// With the map read: the classic picture's scene, or what is played over the modern frame, and
// the map's own sun stood in `sky` where its sky's material names one. False with the reason.
// `make_things`: the loaded game's things, for either look (ClientModule::make_things;
// null: none), read here with the `figures` the match shows and the `models` its frames number.
// `skins` (r_models_upscale): the enhanced caches whose model pictures (`cached_skin`) stand in
// for the packs' wherever a material names one; null: the packs' own. `own_items`: armour
// and health of our own in the game's places, `own_weapons`: our weapons and ammunition
// (ThingsRead). `sky_box`: the six pictures (rt, bk, lf, ft, up, dn) of a sky the player named,
// drawn in both looks in place of the one the map's materials make; null: the map's own.
using MakeThings = std::unique_ptr<WorldThings> (*)(const ThingsRead& read);
bool read_materials_scene(MaterialsRead& r, const SearchPath& files, const ge::bsp::Map& map,
                          ge::bsp::app::SkyPick& sky, std::string& error,
                          MakeThings make_things = nullptr,
                          std::span<const std::string> figures = {},
                          std::span<const std::string> models = {},
                          ge::classic::GameCaches* skins = nullptr,
                          const ge::classic::OwnItems* own_items = nullptr,
                          const ge::classic::OwnWeapons* own_weapons = nullptr,
                          const std::array<ge::assets::Image, 6>* sky_box = nullptr);

// THE GPU'S HALF.
struct WorldMaterials;
struct WorldMaterialsDeleter {
  void operator()(WorldMaterials* w) const;
};
using WorldMaterialsPtr = std::unique_ptr<WorldMaterials, WorldMaterialsDeleter>;
// The fog brushes as volumes (bsp/app/bsp_fog.hpp's `brush_fogs`), read with the materials
// for the modern look; empty in the classic.
std::span<const ge::render::FogVolume> materials_brush_fogs(const WorldMaterials& w);

// Everything built at load (after `bsp` is created), for a surface of `format`;
// `pipelines.finish` after it.
WorldMaterialsPtr create_materials(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines,
                                   MaterialsReadPtr read, const ge::bsp::app::BspDraw& bsp,
                                   const wgpu::BindGroupLayout& layout, const ge::render::Sky& sky,
                                   wgpu::TextureFormat format);
// Its targets at the frame's size (after the BSP renderer's own are made, and at every resize):
// the classic picture is `out_width` by `out_height` (its part of the surface), a portal's view the
// frame's.
void size_materials(ge::gpu::Device& device, WorldMaterials& w, const ge::bsp::app::BspDraw& bsp,
                    uint32_t width, uint32_t height, uint32_t out_width, uint32_t out_height);

// The player's picture settings for the game's things (ThingsFrame::picture), and who is burning
// (ThingsFrame::burning), which must outlive the draws; null: as made, none.
void materials_picture(WorldMaterials& w, const ge::classic::look::Picture* picture,
                       const Burning* burning = nullptr);
// The map's brushes that move, as they stand (ThingsFrame::movers): each frame before
// begin_materials_over, outliving it.
void materials_movers(WorldMaterials& w, std::span<const FallenMover> movers);
// What the read holds, for the window's lists: the pictures (`imagelist`), the materials
// (`shaderlist`), and the game's things' models and skins (`modellist`, `skinlist`).
void materials_list(const WorldMaterials& w, std::vector<ge::render::AssetRow>* images,
                    std::vector<ge::render::AssetRow>* shaders,
                    std::vector<ge::render::AssetRow>* models,
                    std::vector<ge::render::AssetRow>* skins);
bool materials_classic(const WorldMaterials& w);  // read for the classic picture
bool materials_map(const WorldMaterials& w);      // the map's own (not read_things_materials')
// The swaps of the rules' text ("from=to:time@" each, classic/app/q3_map_places.hpp) as the
// rows (MaterialView::swaps) of the classic picture, or of the stages played over the modern
// frame (where a swapped texture's runs are kept to draw what is swapped in), read again only when
// the text changes.
std::span<const ge::bsp::app::MaterialSwap> materials_swaps(WorldMaterials& w,
                                                            std::string_view text);
// The last classic picture drew a figure with a look that is not its own (WorldThings::stood_in).
bool materials_stood_in(const WorldMaterials& w);
// The viewer's own gun's muzzle as the game's things last drew it (WorldThings::own_muzzle).
ThingsMuzzle materials_own_muzzle(const WorldMaterials& w);
// The viewer's own gun left out for the glass (WorldThings::glass_gun).
ThingsGun materials_glass_gun(const WorldMaterials& w);
// The muzzle a held beam leaves, as the things last drew it (WorldThings::beam_muzzle).
bool materials_beam_muzzle(const WorldMaterials& w, int entity, float at[3]);
// Whether the things lent to the rules (ThingsRead::lent) draw what stands as model `modelindex`,
// and the weapon in hand whose model is `model`.
bool materials_draw_model(const WorldMaterials& w, int modelindex);
bool materials_draw_hand(const WorldMaterials& w, std::string_view model);
// The things while another game lends them and draws what their shots leave; null: none.
const WorldThings* materials_lent(const WorldMaterials& w);
// The things' dead (WorldThings::fallen); null when they have none.
const FallenBodies* materials_fallen(const WorldMaterials& w);
void materials_engine_sky(WorldMaterials& w, bool on);  // this frame's sky is the engine's
bool materials_own_sky(const WorldMaterials& w);  // the map's own sky is played: no engine sky
// The same, known once read_materials_scene has read the map (the far land waits on it).
bool materials_read_own_sky(const MaterialsRead& r);
// That sky has a picture of the player's in place of the game's: it is the one drawn.
bool materials_read_players_sky(const MaterialsRead& r);

// `view`'s eye as a map's renderer takes it (map units, degrees, both fields of view) for a
// picture `width` by `height`.
ge::bsp::app::MaterialView materials_view(const ge::render::FrameView& view, uint32_t width,
                                          uint32_t height);

// A light of the game's things (a rocket's, a muzzle's, a blast's) as the modern frame's own lights
// are: a share of the wall's own light in the colour it has, as the classic picture adds, out to
// the light's whole reach. (The game's own blob ends half way out, but it is added to the picture's
// display values, where it counts for more; the modern light falls off as the square of the
// distance, so at half the reach it left the walls and floor round a blast dark.)
ge::bsp::app::DynamicLight things_light(const ge::bsp::app::MovingLight& light);

// The frame's `lights` as `things_light` has them, into `out`: those that give light. One that
// `darkens` is left out, as its colour is what it takes away: lit by it, a pool of gloom glows.
// It goes into `dark`.
void things_lit(std::span<const ge::bsp::app::MovingLight> lights,
                std::vector<ge::bsp::app::DynamicLight>& out,
                std::vector<ge::bsp::app::DarkLight>& dark);
// Those the game's things of the frame begun have that take light away (begin_materials_over).
std::span<const ge::bsp::app::DarkLight> materials_dark(const WorldMaterials& w);

// THE MODERN FRAME, in two halves. First, before the frame's lights are set: the portal `eye`
// looks through, and the game's things of the frame whose scene `fx` carries (null: none), made
// for that view. What it returns is the lights those things light, as the frame's own are
// (metres, bsp_draw.hpp's `set_dynamic_lights`), good until the next call.
std::span<const ge::bsp::app::DynamicLight> begin_materials_over(
    WorldMaterials& w, const ge::bsp::Map& map, const ge::bsp::app::MaterialView& eye,
    const FxFrame* fx);
// The figures of the frame last begun (ThingsCaster with an entity: alive or limp), its items and
// shots (`thing`) and what else it says touches a liquid (ThingsDrawn::touches), those `near`
// keeps (world m; world_models.hpp's figure_boxes), their boxes appended to `out` (world m), by
// the entities' numbers as the models have them (from 1). Good until the next frame is begun.
void materials_figures(const WorldMaterials& w, bool (*near)(const void* ctx, const double at[3]),
                       const void* ctx, std::vector<FigureBox>& out);
// The shots and blasts of the frame last begun that a slime meets (ThingsDrawn::strikes), good
// until the next one is.
std::span<const LiquidStrike> materials_strikes(const WorldMaterials& w);
// The things of the frame begun that throw a shadow (ThingsCaster: a figure, alive or limp),
// added to the moving casters (bsp_draw.hpp's `set_shadow_casters`: world m, nine floats a
// triangle, a box each, its owner the entity) when within `reach_m` of `eye_m`. `keys`: each box's
// number among the living light's figures (things_living.hpp's `thing_key`).
void materials_casters(const WorldMaterials& w, const double eye_m[3], double reach_m,
                       std::vector<float>& triangles, std::vector<ge::bsp::app::CasterBox>& boxes,
                       std::vector<int>* keys = nullptr);
// The same things, those with a power about them told by it (world_draw_powers.cpp), and the
// triangles of one of them (nine floats each): as it stands in the world (m), and each mesh in its
// own space, the meshes apart from each other. Returned: the way it looks, round from +x to +z.
std::span<const ThingsCaster> materials_things(const WorldMaterials& w);
// The gun a game draws itself before the viewer's own eyes, the same way (count 0: none).
ThingsCaster materials_held(const WorldMaterials& w);
float materials_body(const WorldMaterials& w, const ThingsCaster& thing, std::vector<float>& world,
                     std::vector<float>& local);
// UNDER THE LIVING LIGHT (r_living, things_living.hpp): the pipelines that light the game's things
// by it, made once (`due`: not yet, though they are drawn over the frame); which of the frame begun
// it lights, and then the figure each of those is (`figures` in step with them, −1 none), before
// `prepare_materials_over`. A frame told nothing keeps the light grid's.
bool materials_living_due(const WorldMaterials& w, const ge::render::Relight& light);
void add_materials_living(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines,
                          WorldMaterials& w, const ge::render::Relight& light);
void materials_lit(const WorldMaterials& w, std::vector<LitThing>& out);
void materials_lit_by(WorldMaterials& w, std::span<const LitThing> things,
                      std::span<const int32_t> figures);
// THE FIGURES SEEN THROUGH WALLS (client/tv/xray.hpp, demo_xray): the game's figures of the last
// frame, in either look, as world triangles (m, nine floats a triangle) and a body each.
void materials_bodies(const WorldMaterials& w, const double eye_m[3], std::vector<float>& triangles,
                      std::vector<ge::render::XrayBody>& bodies);
// The classic picture's depth of its last frame, for them; false in the modern look (the frame's
// own depth is theirs) or before a frame.
bool materials_classic_depth(const WorldMaterials& w, ge::render::XrayDepth& depth);
wgpu::TextureView materials_depth(const WorldMaterials& w);  // that picture's, 1 where nothing is
// Then, after the frame's uniforms are written (`staged`) and the map prepared: what is played
// over the frame from the same `eye`, the things with it, and the view through the portal.
// `white_share`: bsp_draw.hpp's `Options::brightness`. A frame that began nothing has no things.
// `fog_volume`: the frame's fog in areas (render/fog.hpp's `Fog::volume_view`), which every stage
// stands in as the frame's own surfaces do; null: none. `glass`: the pane that mirrors who stands
// before it this frame (render/glass.hpp), null or off: none.
void prepare_materials_over(ge::gpu::Device& device, WorldMaterials& w, const ge::bsp::Map& map,
                            const ge::bsp::app::MaterialView& eye,
                            const ge::render::FrameUniforms& staged, double white_share,
                            const wgpu::TextureView* fog_volume = nullptr,
                            const ge::render::GlassMirror* glass = nullptr);
// The game's figures as a pane of glass mirrors them, into its picture (after the engine's own).
void encode_materials_mirror(ge::gpu::Device& device, WorldMaterials& w,
                             const ge::gpu::PipelineSet& pipelines, ge::render::FrameRecorder& rec,
                             wgpu::CommandEncoder& encoder, const ge::render::GlassMirror& glass,
                             const ge::render::FrameGroup& frame);
// The frame's living fog over them, once `staged` has it (bsp/app/material_draw.hpp's
// `material_living_fog`).
void materials_living_fog(ge::gpu::Device& device, WorldMaterials& w,
                          const ge::render::FrameUniforms& staged);
// The view through a portal, before the map's own passes.
// Before that: what lies behind the map's own sky this frame (bsp/app/sky_behind.hpp), the scene
// of `fog` (null: none), its clouds `clouds_away` map units off, and the flat fog's colour; nothing
// for a map that plays no sky.
void prepare_materials_behind(ge::gpu::Device& device, WorldMaterials& w,
                              const ge::bsp::app::SkyBehindRoom& room,
                              const ge::render::FrameUniforms& staged,
                              const ge::bsp::app::FrameFog* fog, float brightening, bool sky_shown,
                              float clouds_away);
void encode_materials_portal(ge::gpu::Device& device, WorldMaterials& w,
                             const ge::bsp::app::BspDraw& bsp,
                             const ge::gpu::PipelineSet& pipelines, ge::render::FrameRecorder& rec,
                             wgpu::CommandEncoder& encoder, const ge::render::FrameGroup& frame,
                             const ge::render::Sky& sky);
// Whether that scene holds the engine's sky (`sky` above) this frame: the frame's own draws none.
bool materials_sky_in_scene(const WorldMaterials& w);
// What stands behind the map's sky (sky_behind.hpp), where the frame has no surface: before its
// sky faces are closed (bsp_sky_wall.hpp).
void encode_materials_behind(const WorldMaterials& w, const ge::gpu::PipelineSet& pipelines,
                             ge::render::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                             const ge::render::FrameTargets& targets,
                             const ge::render::FrameGroup& frame);
// Whether `encode_materials_over` draws anything this frame.
bool materials_over_drawn(const WorldMaterials& w);
// The stages over the frame, after its surfaces and its sky. `turn`: the game's figures, items and
// solid surfaces alone, or what is seen through (material_over.hpp's `encode_over`).
void encode_materials_over(ge::gpu::Device& device, WorldMaterials& w,
                           const ge::gpu::PipelineSet& pipelines, ge::render::FrameRecorder& rec,
                           wgpu::CommandEncoder& encoder, const ge::render::FrameTargets& targets,
                           const ge::render::FrameGroup& frame, ge::bsp::app::OverTurn turn);

// The map's own brush models where its entities built them: where each stands until a game's
// frame names it.
std::span<const ge::bsp::app::PlacedModel> materials_rest(const WorldMaterials& w);

// THE CLASSIC PICTURE. A frame from `eye` (its portals empty: the map's own at rest are stood),
// brightened by the display's `gamma`, then drawn and shown in `target` (in `box` of it). With `fx`
// the game's things of that frame stand in it (null: the map alone). `placed`: the eye's brush
// models are the game's own of this frame, so none it does not list is drawn; false, with none
// listed, the map's own stand at rest.
void prepare_materials_classic(ge::gpu::Device& device, WorldMaterials& w, const ge::bsp::Map& map,
                               ge::bsp::app::MaterialView eye, double gamma,
                               const FxFrame* fx = nullptr, bool placed = false);
void encode_materials_classic(ge::gpu::Device& device, WorldMaterials& w,
                              const ge::gpu::PipelineSet& pipelines, ge::render::FrameRecorder& rec,
                              wgpu::CommandEncoder& encoder, const wgpu::TextureView& target,
                              const ge::bsp::app::ShowBox& box = {});

// Labs and tests: the classic picture's own target (before the display's brightening), and what
// the last frame drew.
struct MaterialsStats {
  uint32_t runs = 0;       // of the scene drawn (classic) or played (modern)
  uint32_t played = 0;     // textures of the map played over the modern frame
  uint32_t sky_faces = 0;  // the classic picture's or the played sky's
  uint32_t fog_passes = 0;
  bool own_sky = false, own_sun = false, portal = false;
  bool looked_through = false;  // the last frame drew a portal's view
  // The last frame's meshes and moving lights of the game's things, in either look.
  uint32_t things = 0, things_lights = 0;
  // The classic picture shown as it is made (bsp/app/material_lines.hpp): the line ends drawn
  // over it and the times its pixels were painted, while the view asks.
  uint32_t line_ends = 0;
  double overdraw = 0;
};
MaterialsStats materials_stats(const WorldMaterials& w);

}  // namespace shooters_edge::client
