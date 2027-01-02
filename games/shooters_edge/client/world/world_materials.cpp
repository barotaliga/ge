// A 46 map's materials in the window (world_materials.hpp).
//
// ge:summary The window's 46 maps read and drawn: the classic picture, the stages over the frame
// ge:keywords world-materials q3 v46 read_materials create_materials classic-picture material-over
// ge:keywords material-rules material_options
// ge:skill render bsp classic
#include "shooters_edge/client/world/world_materials.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>

#include "assets/image.hpp"
#include "bsp/app/bsp_fog.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/app/material_over.hpp"
#include "bsp/app/material_portal.hpp"
#include "bsp/app/material_scene.hpp"
#include "bsp/app/material_show.hpp"
#include "bsp/material.hpp"
#include "bsp/material_face.hpp"
#include "bsp/read.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/app/q3_map_places.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/classic/content/own_pictures.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/world/own_thing_maps.hpp"
#include "shooters_edge/client/world/world_films.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace br = ge::bsp;
namespace cc = ge::classic::content;
namespace gr = ge::render;

namespace {

// A texture's played bits when none of its own stages is played but its runs are kept for the
// material a swap may put on it: a bit past any stage.
constexpr uint32_t kSwapOnly = 1u << 31;
// The game's lights against the frame's dynamic strength: with `r_fx_lights` where it stands by
// default (a fifth), a light of the game's adds to a wall what the game's own picture adds there
// (measured on q3dm6: a rocket's light on the wall beside it). The player's setting still
// scales it.
constexpr double kThingsLightBoost = 5;
// THE MODERN LOOK'S PACES (Material::pace): the classic look plays every material at its own
// pace; the modern look's frame is lit and smooth, and a few of Quake III Arena's materials read
// wrong at theirs there. The sky's clouds race across a sky lit as a real one (a fifth of their
// pace); a flame plays at the game's own flame pace (`flame`, r_fire_speed, in either look; its
// frames still crossfaded by its own waves); a fireball swells too slowly for a blast (a
// rocket's frames at 2.4 times their pace, a grenade's at 2, each ball's life the same share
// shorter: q3_effect_meshes.cpp); the plasma gun's glowing coil churns too fast (half its pace).
bool is_flame(const br::Material& m) {
  const std::string_view name = m.name;
  return name.starts_with("textures/sfx/") && name.find("flame") != std::string_view::npos;
}

// A FLAME'S PACE BY ITS SIZE: a fire flickers slower the bigger it is (as one over the root of
// its size), and the maps play the same eight pictures on a torch's flame and on a pit of fire
// five times as tall. `flame` is the pace of a flame kTorchTall units tall; a taller one is slowed
// by the root of the ratio, never below the scripted pace while `flame` is above it, so
// r_fire_speed 1 plays every flame as scripted.
constexpr float kTorchTall = 48;

float flame_pace_of(float flame, float tall) {
  if (!(tall > kTorchTall)) return flame;
  const float sized = flame * std::sqrt(kTorchTall / tall);
  return std::max(sized, std::min(flame, 1.0f));
}

// Each flame material's height on the map: the median of its faces' heights, units; a material
// on no face of the map is not listed.
std::unordered_map<std::string, float> flame_heights(std::span<const uint8_t> file) {
  std::unordered_map<std::string, float> out;
  br::Map map;
  std::string error;
  if (!br::read_bsp(file, &map, &error)) return out;
  std::unordered_map<std::string, std::vector<float>> tall;
  for (const br::Surface& s : map.surfaces) {
    if (s.texture >= map.textures.size() || s.count == 0) continue;
    std::string name = map.textures[s.texture].name;
    std::ranges::transform(name, name.begin(),
                           [](char c) { return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c; });
    if (!name.starts_with("textures/sfx/") || name.find("flame") == std::string::npos) continue;
    float low = 1e30f, high = -1e30f;
    for (uint32_t k = s.first; k < s.first + s.count && k < map.indices.size(); ++k) {
      const uint32_t v = map.indices[k];
      if (v >= map.vertices.size()) continue;
      low = std::min(low, map.vertices[v].pos[2]);
      high = std::max(high, map.vertices[v].pos[2]);
    }
    if (high >= low) tall[name].push_back(high - low);
  }
  for (auto& [name, heights] : tall) {
    std::ranges::nth_element(heights, heights.begin() + std::ptrdiff_t(heights.size() / 2));
    out[name] = heights[heights.size() / 2];
  }
  return out;
}

float modern_pace(const br::Material& m, float flame) {
  if (m.sky) return 0.2f;
  const std::string_view name = m.name;
  if (is_flame(m)) return flame;
  if (name == "rocketexplosion") return 2.4f;
  if (name == "grenadeexplosion") return 2.0f;
  if (name == "models/weapons2/plasma/plasma_glo") return 0.5f;
  return 1.0f;
}

}  // namespace

struct MaterialsRead {
  std::string map;  // its name: the player's textures for it go first
  bool classic = false;
  bool things_only = false;    // a map of another family: the game's things alone
  std::vector<uint8_t> store;  // the bytes of picture files read loose
  std::vector<br::MapPicture> pictures;
  cc::MaterialSet set;
  ba::MaterialLook look;
  // The classic picture's scene, or (in `over.scene`) the stages played over the modern frame.
  ba::MaterialScene scene;
  ba::OverDraw over;
  std::vector<uint32_t> played;  // a texture of the map each, a bit a stage
  bool plays = false;            // something is played, or a fog is laid, over the modern frame
  bool own_sky = false, own_sun = false, has_portal = false;
  bool players_sky = false;             // one of its pictures is the player's
  std::vector<ba::PlacedModel> models;  // the map's own, at rest
  std::vector<ba::PortalPlace> portals;
  std::unique_ptr<WorldThings> things;  // the game's own, in either look, or none
  WorldFilms films, over_films;         // the films the classic scene and the played-over one show
  std::vector<ge::render::FogVolume> brush_fogs;  // the modern look's: the frame's area fog
};

void MaterialsReadDeleter::operator()(MaterialsRead* r) const { delete r; }

struct WorldMaterials {
  MaterialsReadPtr read;  // the scenes the draws point into
  // The swaps the rules made, as last read (`materials_swaps`): the text and its rows.
  std::string swaps_text;
  std::vector<ba::MaterialSwap> swaps;
  ba::MaterialDraw draw;  // the classic picture
  ba::MaterialShow show;
  const ge::classic::look::Picture* picture = nullptr;  // the player's, for the game's things
  const Burning* burning = nullptr;                     // who burns, for the game's figures
  std::span<const FallenMover> movers;                  // the brushes that move, for its dead
  std::unique_ptr<ba::BspPortal> portal;                // the modern frame's view through a portal
  std::unique_ptr<ba::SkyBehind> behind;                // the modern frame's, under its own sky
  bool made_over = false;
  bool engine_sky = false;  // the modern frame's sky is the engine's this frame, not the map's
  bool looks_through = false;
  // The modern frame between its two halves (begin_materials_over, prepare_materials_over).
  bool begun = false;
  float near_units = 4;  // the classic picture's last view's near plane
  ba::PortalView through;
  ThingsDrawn over_things;
  const br::LightGrid* over_grid = nullptr;  // the map's own light where they stand
  std::vector<int32_t> over_figures;         // each mesh's number in the living light, -1 none
  std::vector<ba::DynamicLight> over_lit;
  std::vector<ba::DarkLight> over_dark;
  uint32_t things_meshes = 0, things_lights = 0;  // the last frame's
};

void WorldMaterialsDeleter::operator()(WorldMaterials* w) const { delete w; }

namespace {

// r_inGameVideo 0: a film on a wall holds the first frame it was read with.
bool films_play(const WorldMaterials& w) {
  return w.picture == nullptr || w.picture->q3fx.wall_films;
}

}  // namespace

MaterialsReadPtr read_materials(const SearchPath& files, std::string_view name,
                                std::span<const uint8_t> file, bool classic, float flame_pace,
                                const ba::MaterialLook& look, const GameAdapter* game,
                                const GameAdapter* played) {
  bool known = false;
  if (br::family_of(file, &known) != br::Family::v46 || !known) return nullptr;
  MaterialsReadPtr r(new MaterialsRead);
  r->map = name;
  r->classic = classic;
  r->look = look;
  // The modern look's pictures are made without the light its played stages add, from the scripts
  // as the map's own game reads them.
  // Another game's map (classic remix): the played game's scripts are read as the played game
  // reads them, the map's own game's, which lie under them, as that game does.
  const bool foreign = game != nullptr && played != nullptr && game->game != played->game;
  const auto read_as = [&](br::MaterialOptions& own, br::MaterialOptions& theirs) {
    if (foreign) parts::material_reading(*played, files, name, own);
    if (game != nullptr) parts::material_reading(*game, files, name, foreign ? theirs : own);
  };
  br::MaterialOptions reads, their_reads;
  read_as(reads, their_reads);
  r->pictures = cc::map_textures(files, name, file, r->store, !classic, reads,
                                 foreign ? &their_reads : nullptr);
  br::MaterialOptions options;
  options.merge_add = !classic;  // the classic renderer multiplies two layers, never adds them
  options.vertex_light = look.vertex_light;
  options.detail_stages = look.detail_stages;
  // Kept by the book's pace with it: a material may be looked up after this read.
  const auto heights = std::make_shared<const decltype(flame_heights(file))>(flame_heights(file));
  const auto flame_of = [heights, flame_pace](const br::Material& m) {
    const auto at = heights->find(m.name);
    return flame_pace_of(flame_pace, at == heights->end() ? 0.0f : at->second);
  };
  if (classic)
    options.pace_of = [flame_of](const br::Material& m) {
      return is_flame(m) ? flame_of(m) : 1.0f;
    };
  else
    options.pace_of = [flame_of](const br::Material& m) { return modern_pace(m, flame_of(m)); };
  br::MaterialOptions their_options = options;
  read_as(options, their_options);
  r->set = cc::open_materials(files, options, name, foreign ? &their_options : nullptr);
  return r;
}

MaterialsReadPtr read_things_materials(const SearchPath& files, std::string_view name,
                                       float flame_pace, const ba::MaterialLook& look,
                                       const GameAdapter& game) {
  MaterialsReadPtr r(new MaterialsRead);
  r->things_only = true;
  r->map = name;
  r->look = look;
  br::MaterialOptions options;
  options.merge_add = true;
  options.vertex_light = look.vertex_light;
  options.detail_stages = look.detail_stages;
  options.pace_of = [flame_pace](const br::Material& m) { return modern_pace(m, flame_pace); };
  parts::material_reading(game, files, name, options);
  r->set = cc::open_materials(files, options, name);
  return r;
}

ba::MaterialLook q3_material_look(const ge::classic::Q3FxSwitches& on, bool coloured) {
  // The frame is brightened past white by at most two bits; what the map's light asks beyond
  // that is shifted into its light as it is read, never below none.
  ba::MaterialLook look;
  look.display_bits = std::clamp(on.bright_bits, 0, 2);
  look.light_bits = std::max(0, on.map_bright_bits - look.display_bits);
  look.light_scale = 1.0f / float(1 << look.display_bits);
  look.picture_gamma = on.picture_gamma;
  look.patch_detail = on.curve_error;
  look.vertex_light = on.vertex_light;
  look.detail_stages = on.detail_stages;
  look.ambient_scale = on.ambient_scale;
  look.directed_scale = on.directed_scale;
  look.lod_scale = on.lod_scale;
  look.lod_bias = on.lod_bias;
  look.grey_light = !coloured;
  return look;
}

std::vector<br::MapPicture>& materials_pictures(MaterialsRead& r) { return r.pictures; }

const br::MaterialBook& materials_book(const MaterialsRead& r) { return r.set.book; }

bool materials_read_classic(const MaterialsRead& r) { return r.classic; }

bool materials_read_map(const MaterialsRead& r) { return !r.things_only; }

std::span<const ge::render::FogVolume> materials_brush_fogs(const WorldMaterials& w) {
  if (!w.read) return {};
  return w.read->brush_fogs;
}

// Whether a picture of the sky `m` (its box's sides, its clouds) is the player's.
static bool players_sky(const SearchPath& files, const br::Material& m) {
  const auto theirs = [&](const std::string& name) {
    return !name.empty() && !cc::theirs_of(files, name).empty() && cc::own_stands_in(files, name);
  };
  for (const std::string& box : {m.sky_outer, m.sky_inner})
    for (const char* side : {"_rt", "_lf", "_ft", "_bk", "_up", "_dn"})
      if (!box.empty() && theirs(box + side)) return true;
  for (const br::Stage& stage : m.stages)
    for (const br::Layer& layer : stage.layers)
      for (const br::Picture& p : layer.frames)
        if (p.kind == br::PictureKind::file && theirs(p.name)) return true;
  return false;
}

bool read_materials_scene(MaterialsRead& r, const SearchPath& files, const br::Map& map,
                          ba::SkyPick& sky, std::string& error, MakeThings make_things,
                          std::span<const std::string> figures, std::span<const std::string> models,
                          ge::classic::GameCaches* skins, const ge::classic::OwnItems* own_items,
                          const ge::classic::OwnWeapons* own_weapons,
                          const std::array<ge::assets::Image, 6>* sky_box) {
  constexpr std::string_view kNamedSky = "$sky";  // no file's name
  if (sky_box != nullptr) r.set.book.stand_sky(kNamedSky);
  const ba::PictureSource source = [&files, skins, &r, sky_box, kNamedSky](std::string_view name,
                                                                           ge::assets::Image* out) {
    if (sky_box != nullptr && name.starts_with(kNamedSky))
      for (int side = 0; side < 6; ++side)
        if (name == br::sky_side(kNamedSky, side)) {
          *out = (*sky_box)[size_t(side)];
          return true;
        }
    if (name.ends_with(".roq") || name.ends_with(".RoQ")) return film_first_frame(files, name, out);
    bool own = false;  // the player's: the cache holds the game's
    std::optional<ge::assets::Image> img =
        cc::open_picture(files, name, nullptr, nullptr, &own, r.map);
    if (!img) return false;
    // A model's enhanced picture in its place: its stages' coordinates are shares of the
    // picture, so a finer one wraps the model the same.
    ge::assets::Image big;
    if (skins != nullptr && !own && img->width > 0 && img->height > 0 &&
        ge::classic::cached_skin(skins->of_file(name), name, uint32_t(img->width),
                                 uint32_t(img->height), &big) > 0)
      *img = std::move(big);
    *out = std::move(*img);
    return true;
  };
  // The game's things join a scene as it is built: a draw takes no material later.
  const auto join = [&](ba::MaterialScene& scene) {
    if (make_things == nullptr) return;
    ThingsRead read;
    read.files = &files;
    read.scene = &scene;
    read.book = &r.set.book;
    read.pictures = &source;
    read.map = &map;
    read.figures = figures;
    read.models = models;
    read.caches = skins;
    read.own_items = own_items;
    read.own_weapons = own_weapons;
    r.things = make_things(read);
    if (skins != nullptr) dress_things(scene, files, r.map);
  };
  if (r.things_only) {
    r.over.scene = ba::things_scene(map, r.look);
    r.plays = make_things != nullptr;
    join(r.over.scene);
    return true;
  }
  r.models = ge::classic::app::q3_rest_models(map);
  r.portals = ge::classic::app::q3_rest_portals(map);
  // The team pictures the rules may put on the team textures: a team's name with a space is
  // scripted, the rest are pictures alone.
  const auto team_pictures = [&] {
    std::vector<std::string> teams = cc::files_in(files, ge::classic::app::kQ3TeamPictures, ".tga");
    for (const br::Material& m : r.set.book.materials())
      if (m.name.starts_with(ge::classic::app::kQ3TeamPictures)) teams.push_back(m.name);
    return teams;
  };
  if (r.classic) {
    if (!ba::build_material_scene(map, r.set.book, source, r.look, &r.scene, &error)) return false;
    join(r.scene);
    open_world_films(r.films, files, r.scene);
    // What the rules may swap in while the map plays: a draw takes no material later either.
    for (const std::string& name : ge::classic::app::q3_swap_targets(map, team_pictures()))
      ba::add_entity_material(r.scene, r.set.book, source, name);
    return true;
  }

  // A texture's stages as bits: a material with no picture whole, the map's own sky, and a
  // pictured face's later stages that add light.
  r.played = br::textures_played_over(map, r.set.book, {}, true);
  for (size_t i = 0; i < r.played.size() && i < r.pictures.size(); ++i) {
    if (i < r.pictures.size() && r.pictures[i].pane) r.played[i] = ~0u;
    const bool whole = r.played[i] == ~0u;
    const br::Material* m = r.set.book.find(map.textures[i].name);
    const bool is_sky = m != nullptr && m->sky;
    if (whole && !is_sky && !r.pictures[i].hidden) r.played[i] = 0;
    if (!whole && (r.pictures[i].hidden || r.pictures[i].rgba.empty())) r.played[i] = 0;
    // A teleporter's field (r_teleports) or a fire face (r_flames) the frame draws as its own:
    // none of its stages over it.
    if (i < map.textures.size() && (map.textures[i].portal || map.textures[i].fire))
      r.played[i] = 0;
    r.own_sky = r.own_sky || (r.played[i] != 0 && is_sky);
    if (r.played[i] != 0 && is_sky && !r.players_sky)
      r.players_sky = sky_box != nullptr || players_sky(files, *m);
    r.has_portal = r.has_portal || (r.played[i] != 0 && m != nullptr && br::looked_through(*m));
  }
  if (const br::Sun* sun = br::map_sun(map, r.set.book)) {
    r.own_sun = ba::sun_at_maps(sky, double(sun->degrees), double(sun->elevation));
  }
  // A texture the rules may swap keeps its runs in the played-over scene, none of its own stages
  // drawn there: where a swap puts another material on it, that one is drawn over the frame.
  const std::vector<uint32_t> swappable = ge::classic::app::q3_swap_sources(map);
  for (const uint32_t t : swappable)
    if (t < r.played.size() && r.played[t] == 0) r.played[t] = kSwapOnly;
  // The fog brushes go to the frame's area fog; only a thin one is laid over it here.
  ba::FogRows rows;
  rows.book = &r.set.book;
  r.brush_fogs = ba::brush_fogs(map, rows);
  const auto laid = [&](int32_t fog) {
    return fog >= 0 && size_t(fog) < map.fogs.size() && ba::thin_fog(map.fogs[size_t(fog)]);
  };
  const bool fogged = std::any_of(map.surfaces.begin(), map.surfaces.end(),
                                  [&](const br::Surface& s) { return laid(s.fog); });
  // A game with things of its own plays them over the frame, whatever the map plays.
  r.plays = fogged || make_things != nullptr ||
            std::any_of(r.played.begin(), r.played.end(), [](uint32_t b) { return b != 0; });
  if (!r.plays) return true;
  if (!ba::build_material_scene(map, r.set.book, source, r.look, &r.over.scene, &error, r.played)) {
    return false;
  }
  for (size_t f = 0; f < r.over.scene.fogs.size(); ++f)
    r.over.scene.fogs[f].laid = laid(int32_t(f));
  join(r.over.scene);
  open_world_films(r.over_films, files, r.over.scene);
  if (!swappable.empty()) {
    for (const std::string& name : ge::classic::app::q3_swap_targets(map, team_pictures()))
      ba::add_entity_material(r.over.scene, r.set.book, source, name);
  }
  return true;
}

WorldMaterialsPtr create_materials(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines,
                                   MaterialsReadPtr read, const ba::BspDraw& bsp,
                                   const wgpu::BindGroupLayout& layout, const gr::Sky& sky,
                                   wgpu::TextureFormat format) {
  WorldMaterialsPtr w(new WorldMaterials);
  w->read = std::move(read);
  MaterialsRead& r = *w->read;
  std::vector<br::MapPicture>().swap(r.pictures);  // in the map's atlas since the read
  if (r.classic) {
    ba::create_material_draw(device, pipelines, w->draw, r.scene, 1, 1,
                             r.things ? r.things->room() : ba::MeshRoom{});
    ba::free_uploaded(r.scene);
    ba::create_material_show(device, pipelines, w->show, format);
    ba::bind_material_show(device, w->show, w->draw.colour.view);
    return w;
  }
  if (!r.plays) return w;
  // A map with a portal or a mirror: that view's picture, made now for the draw to bind.
  if (r.has_portal) {
    w->portal = std::make_unique<ba::BspPortal>();
    ba::create_bsp_portal(device, *w->portal, layout, sky);
    ba::create_bsp_portal_targets(device, bsp, *w->portal, 1, 1);
  }
  ba::create_over(device, pipelines, r.played, r.over,
                  w->portal != nullptr ? &w->portal->view.colour_view : nullptr,
                  r.things ? r.things->room() : ba::MeshRoom{});
  ba::free_uploaded(r.over.scene);
  if (r.own_sky) {
    w->behind = std::make_unique<ba::SkyBehind>();
    ba::create_sky_behind(device, pipelines, *w->behind);
  }
  w->made_over = true;
  return w;
}

void size_materials(ge::gpu::Device& device, WorldMaterials& w, const ba::BspDraw& bsp,
                    uint32_t width, uint32_t height, uint32_t out_width, uint32_t out_height) {
  MaterialsRead& r = *w.read;
  if (r.classic) {
    ba::size_material_draw(device, w.draw, out_width, out_height);
    ba::bind_material_show(device, w.show, w.draw.colour.view);
    return;
  }
  if (w.portal == nullptr) return;
  ba::create_bsp_portal_targets(device, bsp, *w.portal, width, height);
  ba::set_over_window(r.over, w.portal->view.colour_view);
}

void materials_picture(WorldMaterials& w, const ge::classic::look::Picture* picture,
                       const Burning* burning) {
  w.picture = picture;
  w.burning = burning;
}

void materials_movers(WorldMaterials& w, std::span<const FallenMover> movers) { w.movers = movers; }

void materials_list(const WorldMaterials& w, std::vector<ge::render::AssetRow>* images,
                    std::vector<ge::render::AssetRow>* shaders,
                    std::vector<ge::render::AssetRow>* models,
                    std::vector<ge::render::AssetRow>* skins) {
  const MaterialsRead& r = *w.read;
  const ba::MaterialScene& scene = r.classic ? r.scene : r.over.scene;
  for (size_t i = 0; images != nullptr && i < scene.pictures.size(); ++i) {
    const ba::ScenePicture& p = scene.pictures[i];
    uint64_t bytes = 0;
    for (size_t k = 0; k < p.levels.size(); ++k)  // given back since they were uploaded
      bytes += uint64_t{std::max(p.width >> k, 1u)} * std::max(p.height >> k, 1u) * 4;
    images->push_back({p.name.empty() ? "(built in " + std::to_string(i) + ")" : p.name, bytes,
                       std::to_string(p.width) + " x " + std::to_string(p.height) +
                           (p.mipmaps ? ", mipmapped" : "") + (p.clamp ? ", clamped" : "")});
  }
  for (size_t i = 0; shaders != nullptr && i < scene.materials.size(); ++i) {
    const br::Material& m = scene.materials[i].material;
    shaders->push_back({m.name, 0,
                        std::to_string(m.drawn()) + (m.drawn() == 1 ? " stage" : " stages") +
                            (m.sky ? ", sky" : "")});
  }
  if (r.things == nullptr) return;
  if (models != nullptr) {
    std::vector<ThingRow> rows;
    r.things->list_models(rows);
    for (ThingRow& t : rows) models->push_back({std::move(t.name), t.bytes, std::move(t.detail)});
  }
  if (skins != nullptr) {
    std::vector<ThingRow> rows;
    r.things->list_skins(rows);
    for (ThingRow& t : rows) skins->push_back({std::move(t.name), t.bytes, std::move(t.detail)});
  }
}

bool materials_classic(const WorldMaterials& w) { return w.read->classic; }

bool materials_map(const WorldMaterials& w) { return !w.read->things_only; }

std::span<const ba::MaterialSwap> materials_swaps(WorldMaterials& w, std::string_view text) {
  // The classic picture's scene, or the one played over the modern frame.
  const MaterialsRead& r = *w.read;
  if (!r.classic && !w.made_over) return {};
  if (text != w.swaps_text) {
    w.swaps_text = std::string(text);
    w.swaps = ge::classic::app::q3_swap_rows(r.classic ? r.scene : r.over.scene,
                                             ge::classic::app::q3_read_swaps(text));
  }
  return w.swaps;
}

bool materials_stood_in(const WorldMaterials& w) {
  return w.read->things != nullptr && w.read->things->stood_in();
}

ThingsMuzzle materials_own_muzzle(const WorldMaterials& w) {
  return w.read->things != nullptr ? w.read->things->own_muzzle() : ThingsMuzzle{};
}

ThingsGun materials_glass_gun(const WorldMaterials& w) {
  return w.read->things != nullptr ? w.read->things->glass_gun() : ThingsGun{};
}

bool materials_beam_muzzle(const WorldMaterials& w, int entity, float at[3]) {
  return w.read->things != nullptr && w.read->things->beam_muzzle(entity, at);
}

bool materials_draw_model(const WorldMaterials& w, int modelindex) {
  return w.read->things != nullptr && w.read->things->draws_model(modelindex);
}

const WorldThings* materials_lent(const WorldMaterials& w) {
  const WorldThings* things = w.read->things.get();
  return things != nullptr && things->draws_hits() ? things : nullptr;
}

bool materials_draw_hand(const WorldMaterials& w, std::string_view model) {
  return w.read->things != nullptr && w.read->things->draws_hand(model);
}

const FallenBodies* materials_fallen(const WorldMaterials& w) {
  return w.read->things != nullptr ? w.read->things->fallen() : nullptr;
}

void materials_engine_sky(WorldMaterials& w, bool on) { w.engine_sky = on; }
bool materials_own_sky(const WorldMaterials& w) {
  return !w.engine_sky && materials_read_own_sky(*w.read);
}
bool materials_read_own_sky(const MaterialsRead& r) { return !r.classic && r.own_sky; }
bool materials_read_players_sky(const MaterialsRead& r) { return r.own_sky && r.players_sky; }

std::span<const ba::PlacedModel> materials_rest(const WorldMaterials& w) { return w.read->models; }

ba::MaterialView materials_view(const gr::FrameView& view, uint32_t width, uint32_t height) {
  constexpr double kDegrees = 180.0 / 3.14159265358979323846;
  ba::MaterialView eye;
  // The engine's x, y and z are the map's x, z and y, a unit kUnitM of its metres.
  eye.eye[0] = float(view.eye[0] / br::kUnitM);
  eye.eye[1] = float(view.eye[2] / br::kUnitM);
  eye.eye[2] = float(view.eye[1] / br::kUnitM);
  // A map's yaw turns from +x toward +y and its pitch is positive down; the world's heading
  // turns from +z clockwise and its pitch is positive up.
  eye.yaw = float(90.0 - view.heading * kDegrees);
  eye.pitch = float(-view.pitch * kDegrees);
  eye.roll = float(view.roll * kDegrees);
  eye.fov_y = float(view.fov_y * kDegrees);
  const double aspect = double(std::max(width, 1u)) / double(std::max(height, 1u));
  eye.fov_x = float(2.0 * std::atan(std::tan(view.fov_y * 0.5) * aspect) * kDegrees);
  eye.shift_y = float(view.shift_y);
  eye.seconds = float(view.time_s);
  eye.near_units = float(view.near_m / br::kUnitM);
  return eye;
}

namespace {

// A mesh's point `p` where its place puts it, the map's axes (z up, units) turned to the world's
// (y up, metres).
std::array<float, 3> in_world(const ba::ScenePlace& at, const float p[3]) {
  float map[3];
  for (int k = 0; k < 3; ++k)
    map[k] = at.origin[k] + p[0] * at.axis[0][k] + p[1] * at.axis[1][k] + p[2] * at.axis[2][k];
  return {float(map[0] * br::kUnitM), float(map[2] * br::kUnitM), float(map[1] * br::kUnitM)};
}

}  // namespace

void materials_figures(const WorldMaterials& w, bool (*near)(const void* ctx, const double at[3]),
                       const void* ctx, std::vector<FigureBox>& out) {
  thread_local std::vector<float> points;
  for (const ThingsCaster& c : w.over_things.casters) {
    const bool thing = c.entity < 0;
    if ((thing && c.thing < 0) || size_t(c.first) + c.count > w.over_things.meshes.size()) continue;
    points.clear();
    std::array<float, 3> place{};
    for (uint32_t m = c.first; m < c.first + c.count; ++m) {
      const ba::PlacedMesh& mesh = w.over_things.meshes[m];
      if (mesh.vertices.empty()) continue;
      if (points.empty()) {  // by its first point: a figure is a step or two about it
        const std::array<float, 3> p = in_world(mesh.place, mesh.vertices[0].pos);
        const double at[3] = {p[0], p[1], p[2]};
        if (!near(ctx, at)) break;
        const float middle[3] = {0, 0, 0};
        place = in_world(mesh.place, middle);
      }
      for (const ba::SceneVertex& v : mesh.vertices) {
        const std::array<float, 3> p = in_world(mesh.place, v.pos);
        points.insert(points.end(), p.begin(), p.end());
      }
    }
    FigureBox box{.entity = (thing ? c.thing : c.entity) + 1, .player = !thing, .crate = thing};
    if (thing) box.matter = c.matter;
    box.placed = true;
    std::copy(place.begin(), place.end(), box.place);
    box.foot_count = c.foot_count;
    box.foot = c.foot;
    box.stands_at = c.stands_at;
    if (measure_figure(points, box)) out.push_back(box);
  }
  for (const FigureBox& t : w.over_things.touches) {
    const double at[3] = {t.lo[0], t.lo[1], t.lo[2]};
    if (near(ctx, at)) out.push_back(t);
  }
}

std::span<const LiquidStrike> materials_strikes(const WorldMaterials& w) {
  return w.over_things.strikes;
}

std::span<const ThingsCaster> materials_things(const WorldMaterials& w) {
  return w.begun ? w.over_things.casters : std::span<const ThingsCaster>{};
}

ThingsCaster materials_held(const WorldMaterials& w) {
  // Asked for once the frame's draws are made, so after `begun` is over: the frame's list stands.
  if (!w.made_over) return {};
  return {.first = w.over_things.held_first,
          .count = w.over_things.held_solid,
          .powers = w.over_things.held_powers};
}

float materials_body(const WorldMaterials& w, const ThingsCaster& thing, std::vector<float>& world,
                     std::vector<float>& local) {
  constexpr float kApart = 7.3f;  // m, one mesh's space from the next one's
  world.clear();
  local.clear();
  if (size_t(thing.first) + thing.count > w.over_things.meshes.size()) return 0;
  double looks[2] = {0, 0};  // its meshes' own ways ahead, together
  for (uint32_t m = 0; m < thing.count; ++m) {
    const ba::PlacedMesh& mesh = w.over_things.meshes[thing.first + m];
    if (mesh.shown == 2) continue;  // through a mirror or a portal alone
    constexpr float kHere[3] = {0, 0, 0}, kAhead[3] = {1, 0, 0};
    const std::array<float, 3> here = in_world(mesh.place, kHere),
                               ahead = in_world(mesh.place, kAhead);
    looks[0] += double(ahead[0] - here[0]);
    looks[1] += double(ahead[2] - here[2]);
    for (size_t t = 0; t + 2 < mesh.indices.size(); t += 3) {
      const uint32_t* of = &mesh.indices[t];
      if (std::max({of[0], of[1], of[2]}) >= mesh.vertices.size()) continue;
      for (size_t c = 0; c < 3; ++c) {
        const float* p = mesh.vertices[of[c]].pos;
        const std::array<float, 3> at = in_world(mesh.place, p);
        world.insert(world.end(), at.begin(), at.end());
        local.push_back(p[0] * float(br::kUnitM) + kApart * float(m));
        local.push_back(p[2] * float(br::kUnitM));
        local.push_back(p[1] * float(br::kUnitM));
      }
    }
  }
  return float(std::atan2(looks[1], looks[0]));
}

void materials_casters(const WorldMaterials& w, const double eye_m[3], double reach_m,
                       std::vector<float>& triangles, std::vector<ba::CasterBox>& boxes,
                       std::vector<int>* keys) {
  if (!w.begun) return;
  thread_local std::vector<std::array<float, 3>> placed;  // a mesh's points in the world, once each
  const std::span<const ThingsCaster> casters = w.over_things.casters;
  for (size_t which = 0; which < casters.size(); ++which) {
    const ThingsCaster& c = casters[which];
    if (size_t(c.first) + c.count > w.over_things.meshes.size()) continue;
    const size_t first = triangles.size();
    ba::CasterBox box{{1e30f, 1e30f, 1e30f}, {-1e30f, -1e30f, -1e30f}};
    for (uint32_t m = c.first; m < c.first + c.count; ++m) {
      const ba::PlacedMesh& mesh = w.over_things.meshes[m];
      placed.resize(mesh.vertices.size());
      std::ranges::transform(mesh.vertices, placed.begin(),
                             [&](const ba::SceneVertex& v) { return in_world(mesh.place, v.pos); });
      size_t put = triangles.size();
      triangles.resize(put + mesh.indices.size() * 3);
      for (const uint32_t i : mesh.indices) {
        if (i >= placed.size()) continue;
        const std::array<float, 3>& world = placed[i];
        for (size_t k = 0; k < 3; ++k) {
          triangles[put++] = world[k];
          box.lo[k] = std::min(box.lo[k], world[k]);
          box.hi[k] = std::max(box.hi[k], world[k]);
        }
      }
      triangles.resize(put);  // less any index past its points
    }
    double near = 0;
    for (int k = 0; k < 3; ++k) {
      const double mid = 0.5 * (double(box.lo[k]) + double(box.hi[k])) - eye_m[k];
      near += mid * mid;
    }
    if (triangles.size() == first || near > reach_m * reach_m) {
      triangles.resize(first);
      continue;
    }
    box.first = uint32_t(first / 3);
    box.count = uint32_t((triangles.size() - first) / 3);
    box.owner = c.entity >= 0 ? c.entity : c.thing;
    boxes.push_back(box);
    if (keys != nullptr) keys->push_back(thing_key(casters, which));
  }
}

bool materials_living_due(const WorldMaterials& w, const gr::Relight& light) {
  return w.made_over && w.read->things != nullptr && w.read->over.draw.living.light != &light;
}

void add_materials_living(ge::gpu::Device& device, ge::gpu::PipelineSet& pipelines,
                          WorldMaterials& w, const gr::Relight& light) {
  if (materials_living_due(w, light))
    ba::add_material_living(device, pipelines, w.read->over.draw, light);
}

void materials_lit(const WorldMaterials& w, std::vector<LitThing>& out) {
  out.clear();
  if (w.begun && w.read->over.draw.living.light != nullptr)
    lit_things(w.over_things, w.read->over.scene, out);
  if (w.over_grid == nullptr) return;
  for (LitThing& t : out) own_light(*w.over_grid, w.read->over.scene.look, t);
}

void materials_lit_by(WorldMaterials& w, std::span<const LitThing> things,
                      std::span<const int32_t> figures) {
  w.over_figures.assign(w.over_things.meshes.size(), -1);
  for (size_t t = 0; t < things.size() && t < figures.size(); ++t)
    for (uint32_t m = things[t].first; m < things[t].first + things[t].count; ++m)
      if (!w.over_things.meshes[m].keeps_light) w.over_figures[m] = figures[t];
}

void materials_bodies(const WorldMaterials& w, const double eye_m[3], std::vector<float>& triangles,
                      std::vector<gr::XrayBody>& bodies) {
  std::vector<ba::CasterBox> boxes;
  materials_casters(w, eye_m, 1e9, triangles, boxes);
  for (const ba::CasterBox& b : boxes) bodies.push_back({b.first / 3, b.count / 3});
}

wgpu::TextureView materials_depth(const WorldMaterials& w) { return w.draw.depth_view; }

bool materials_classic_depth(const WorldMaterials& w, gr::XrayDepth& depth) {
  const ba::MaterialDraw& d = w.draw;
  if (!w.read->classic || !d.depth_view || d.far_units <= 0) return false;
  depth.view = d.depth_view;
  depth.width = d.width;
  depth.height = d.height;
  depth.near_m = w.near_units * br::kUnitM;
  depth.far_m = double(d.far_units) * br::kUnitM;
  return true;
}

// The model settings the picture holds now (light grid scales, level of detail), read each frame.
// `family`: the map they stand in, whose game's renderer says whether its light has a colour.
static void take_model_look(MaterialsRead& r, const ge::classic::look::Picture* picture,
                            br::Family family) {
  if (picture == nullptr) return;
  const ba::MaterialLook now =
      q3_material_look(picture->q3fx, ge::classic::look::lights_coloured(*picture, family));
  r.look.ambient_scale = now.ambient_scale, r.look.directed_scale = now.directed_scale;
  r.look.grey_light = now.grey_light;  // the grid's and the moving lights' (r_colored_lights)
  r.look.lod_scale = now.lod_scale, r.look.lod_bias = now.lod_bias;
}

ba::DynamicLight things_light(const ba::MovingLight& l) {
  ba::DynamicLight lit;
  br::to_engine(l.origin, lit.pos);
  lit.radius = double(l.radius) * br::kUnitM;
  for (int k = 0; k < 3; ++k) lit.colour[k] = l.colour[k];
  lit.boost = kThingsLightBoost;
  lit.of_wall = true;
  lit.casts = true;
  return lit;
}

void things_lit(std::span<const ba::MovingLight> lights, std::vector<ba::DynamicLight>& out,
                std::vector<ba::DarkLight>& dark) {
  out.clear();
  dark.clear();
  out.reserve(lights.size());
  for (const ba::MovingLight& l : lights) {
    if (!(l.radius > 0)) continue;
    if (!l.darkens) {
      out.push_back(things_light(l));
      continue;
    }
    ba::DarkLight d;
    br::to_engine(l.origin, d.pos);
    d.radius = double(l.radius) * br::kUnitM;
    for (int k = 0; k < 3; ++k) d.takes[k] = l.colour[k];
    d.fall = ba::DarkFall::pool;
    dark.push_back(d);
  }
}

std::span<const ba::DarkLight> materials_dark(const WorldMaterials& w) { return w.over_dark; }

std::span<const ba::DynamicLight> begin_materials_over(WorldMaterials& w, const br::Map& map,
                                                       const ba::MaterialView& eye,
                                                       const FxFrame* fx) {
  w.looks_through = false;
  w.over_things = {};
  w.over_grid = nullptr;
  w.over_figures.clear();
  w.over_lit.clear();
  w.over_dark.clear();
  w.begun = w.made_over;
  if (!w.made_over) return {};
  MaterialsRead& r = *w.read;
  ba::MaterialView from = eye;
  from.sight = &map;
  from.portals = r.portals;
  w.looks_through = w.portal != nullptr && ba::over_portal(r.over, from, &w.through);
  if (r.things == nullptr || fx == nullptr) return {};
  take_model_look(r, w.picture, map.family);
  ThingsFrame frame;
  frame.fx = fx;
  frame.map = &map;
  frame.look = &r.look;
  frame.picture = w.picture;
  frame.burning = w.burning;
  frame.movers = w.movers;
  frame.classic = materials_classic(w);
  frame.eye = &from;
  frame.through = w.looks_through ? &w.through.eye : nullptr;
  const ThingsDrawn drawn = r.things->frame(frame);
  w.over_things = drawn;
  w.over_grid = &map.light_grid;
  w.things_meshes = uint32_t(drawn.meshes.size());
  w.things_lights = uint32_t(drawn.lights.size());
  things_lit(drawn.lights, w.over_lit, w.over_dark);
  return w.over_lit;
}

void prepare_materials_over(ge::gpu::Device& device, WorldMaterials& w, const br::Map& map,
                            const ba::MaterialView& eye, const gr::FrameUniforms& staged,
                            double white_share, const wgpu::TextureView* fog_volume,
                            const gr::GlassMirror* glass) {
  if (!w.begun) begin_materials_over(w, map, eye, nullptr);
  w.begun = false;
  if (!w.made_over) return;
  MaterialsRead& r = *w.read;
  ba::material_fog_volume(device, r.over.draw,
                          fog_volume != nullptr ? *fog_volume : wgpu::TextureView{});
  ba::MaterialView from = eye;
  from.sight = &map;
  from.portals = r.portals;
  from.meshes = w.over_things.meshes;
  from.figures = w.over_figures;
  from.no_sky = w.engine_sky;
  if (w.looks_through) {
    float view_proj[16], inverse[16], at[3], plane[4];
    ba::portal_frame(staged, from, w.through, view_proj, inverse, at, plane);
    ba::prepare_bsp_portal(device, *w.portal, staged, view_proj, inverse, at, plane);
  } else if (w.portal != nullptr) {
    ba::prepare_bsp_portal(device, *w.portal, staged, nullptr, nullptr, nullptr, nullptr);
  }
  if (films_play(w))
    play_world_films(device, r.over_films, r.over.draw, r.over.scene.look, double(eye.seconds));
  ba::OverMirror pane;
  if (glass != nullptr && glass->on) {
    pane.view = &glass->view;
    std::copy_n(glass->normal, 3, pane.normal);
    pane.from = glass->from;
  }
  ba::prepare_over(device, r.over, from, staged, white_share,
                   w.looks_through ? &w.portal->view.staged : nullptr,
                   w.behind != nullptr ? ba::sky_scene_frame(*w.behind) : nullptr, &pane);
}

void encode_materials_mirror(ge::gpu::Device& device, WorldMaterials& w,
                             const ge::gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                             wgpu::CommandEncoder& encoder, const gr::GlassMirror& glass,
                             const gr::FrameGroup& frame) {
  if (!w.made_over || !glass.on) return;
  ba::encode_over_mirror(device, w.read->over, pipelines, rec, encoder, glass.colour_view,
                         glass.depth_view, frame);
}

void materials_living_fog(ge::gpu::Device& device, WorldMaterials& w,
                          const gr::FrameUniforms& staged) {
  if (w.made_over) ba::material_living_fog(device, w.read->over.draw, staged);
}

void prepare_materials_behind(ge::gpu::Device& device, WorldMaterials& w,
                              const ba::SkyBehindRoom& room, const gr::FrameUniforms& staged,
                              const ba::FrameFog* fog, float brightening, bool sky_shown,
                              float clouds_away) {
  if (w.behind == nullptr) return;
  // The engine's own sky, drawn in place of the materials', has the fog on it already.
  const bool stands = materials_own_sky(w) || (fog != nullptr && fog->scene.on);
  ba::prepare_sky_behind(device, *w.behind, room, staged, fog, brightening, sky_shown && stands,
                         clouds_away);
}

void encode_materials_portal(ge::gpu::Device& device, WorldMaterials& w, const ba::BspDraw& bsp,
                             const ge::gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                             wgpu::CommandEncoder& encoder, const gr::FrameGroup& frame,
                             const gr::Sky& sky) {
  if (w.behind != nullptr && ba::sky_scene_frame(*w.behind) != nullptr) {
    ba::encode_sky_scene(bsp, *w.behind, sky, pipelines, rec, encoder, frame);
    const ba::BspView& scene = w.behind->scene->view;
    ba::encode_over_scene(device, w.read->over, pipelines, rec, encoder, scene.colour_view,
                          scene.depth_view, scene.width, scene.height, frame);
  }
  if (!w.made_over || w.portal == nullptr) return;
  ba::encode_bsp_portal(bsp, *w.portal, pipelines, rec, encoder);
  ba::encode_over_portal(device, w.read->over, pipelines, rec, encoder, w.portal->view.colour_view,
                         w.portal->view.depth_view, frame);
}

bool materials_sky_in_scene(const WorldMaterials& w) {
  return w.behind != nullptr && ba::sky_in_scene(*w.behind);
}

void encode_materials_behind(const WorldMaterials& w, const ge::gpu::PipelineSet& pipelines,
                             gr::FrameRecorder& rec, wgpu::CommandEncoder& encoder,
                             const gr::FrameTargets& targets, const gr::FrameGroup& frame) {
  if (w.made_over && w.behind != nullptr)
    ba::encode_sky_behind(*w.behind, pipelines, rec, encoder, targets, frame);
}

bool materials_over_drawn(const WorldMaterials& w) {
  const ba::MaterialDraw& d = w.read->over.draw;
  return w.made_over && d.calls.size() > d.portal_calls;
}

void encode_materials_over(ge::gpu::Device& device, WorldMaterials& w,
                           const ge::gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                           wgpu::CommandEncoder& encoder, const gr::FrameTargets& targets,
                           const gr::FrameGroup& frame, ba::OverTurn turn) {
  if (!w.made_over) return;
  ba::encode_over(device, w.read->over, pipelines, rec, encoder, targets, frame, turn);
}

void prepare_materials_classic(ge::gpu::Device& device, WorldMaterials& w, const br::Map& map,
                               ba::MaterialView eye, double gamma, const FxFrame* fx, bool placed) {
  MaterialsRead& r = *w.read;
  eye.sight = &map;
  w.near_units = eye.near_units;
  if (!placed && eye.models.empty()) eye.models = r.models;
  if (eye.portals.empty()) eye.portals = r.portals;
  if (r.things != nullptr && fx != nullptr) {
    // The view the frame draws first, through a portal or a mirror, picks its own levels of
    // detail and is the only one the viewer's own figure stands in.
    ba::PortalView through;
    const bool looks = ba::material_portal(w.draw, eye, &through);
    take_model_look(r, w.picture, map.family);
    ThingsFrame frame;
    frame.fx = fx;
    frame.map = &map;
    frame.look = &r.look;
    frame.picture = w.picture;
    frame.burning = w.burning;
    frame.classic = materials_classic(w);
    frame.eye = &eye;
    frame.through = looks ? &through.eye : nullptr;
    const ThingsDrawn drawn = r.things->frame(frame);
    eye.meshes = drawn.meshes;
    eye.lights = drawn.lights;
    eye.cast.on = drawn.casts;
    eye.cast.batch = drawn.cast_batch;
    w.over_things.meshes = drawn.meshes;  // the figures seen through walls (materials_bodies)
    w.over_things.casters = drawn.casters;
    w.begun = true;
    w.things_meshes = uint32_t(drawn.meshes.size());
    w.things_lights = uint32_t(drawn.lights.size());
  }
  if (films_play(w)) play_world_films(device, r.films, w.draw, r.scene.look, double(eye.seconds));
  ba::prepare_material_draw(device, w.draw, eye);
  ba::set_material_show(device, w.show, r.look.display_bits, gamma);
}

void encode_materials_classic(ge::gpu::Device& device, WorldMaterials& w,
                              const ge::gpu::PipelineSet& pipelines, gr::FrameRecorder& rec,
                              wgpu::CommandEncoder& encoder, const wgpu::TextureView& target,
                              const ba::ShowBox& box) {
  ba::encode_material_draw(device, w.draw, pipelines, encoder);
  ba::encode_material_show(w.show, pipelines, rec, encoder, target, box);
}

MaterialsStats materials_stats(const WorldMaterials& w) {
  const MaterialsRead& r = *w.read;
  MaterialsStats s;
  const ba::MaterialDraw& draw = r.classic ? w.draw : r.over.draw;
  s.runs = uint32_t((r.classic ? r.scene : r.over.scene).runs.size());
  s.played = r.over.textures;
  s.sky_faces = draw.sky_faces_drawn;
  s.fog_passes = draw.fog_passes;
  s.own_sky = r.own_sky;
  s.own_sun = r.own_sun;
  s.portal = w.portal != nullptr;
  s.looked_through = w.looks_through;
  s.things = w.things_meshes;
  s.things_lights = w.things_lights;
  s.line_ends = draw.lines.count;
  s.overdraw = draw.overdraw;
  return s;
}

}  // namespace shooters_edge::client
