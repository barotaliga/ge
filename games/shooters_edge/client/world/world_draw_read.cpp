// The world read off the thread of the window (world_draw.hpp): the map's scene, its sky box and
// night, its grade and light probe, the rays' faces, its materials, models and far land.
//
// ge:summary The world read behind the window: scene, sky box, grade, probe, materials, models
// ge:keywords world-draw read_world sky-box far-land light-probe
// ge:skill render bsp shooter
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/client/tv/xray.hpp"
#include "shooters_edge/client/world/own_maps_job.hpp"
#include "shooters_edge/client/world/world_draw.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <future>
#include <numbers>
#include <optional>
#include <sstream>
#include <vector>

#include "assets/pcx.hpp"
#include "bsp/app/bsp_draw.hpp"
#include "bsp/app/bsp_fog.hpp"
#include "bsp/app/bsp_sky.hpp"
#include "bsp/app/bsp_views.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/app/sky_box.hpp"
#include "bsp/app/sky_moods.hpp"
#include "bsp/app/world_rays.hpp"
#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/survey.hpp"
#include "camera/pose.hpp"
#include "console/cvar.hpp"
#include "core/output.hpp"
#include "prof/zones.hpp"
#include "render/ao.hpp"
#include "render/beams.hpp"
#include "render/bloom.hpp"
#include "render/clouds.hpp"
#include "render/explosions.hpp"
#include "render/far_land.hpp"
#include "render/frame.hpp"
#include "render/haze.hpp"
#include "render/mirror.hpp"
#include "render/particles.hpp"
#include "render/post.hpp"
#include "render/sky.hpp"
#include "render/taa.hpp"
#include "render/ui_pass.hpp"
#include "render/viewmodel.hpp"
#include "render/xray.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance/cache.hpp"
#include "shooters_edge/classic/enhance/cached.hpp"
#include "shooters_edge/classic/enhance/replace.hpp"
#include "shooters_edge/classic/flash_blend.hpp"
#include "shooters_edge/classic/own_arsenal.hpp"
#include "shooters_edge/classic/own_figure.hpp"
#include "shooters_edge/classic/own_items.hpp"
#include "shooters_edge/classic/own_weapons.hpp"
#include "shooters_edge/client/content/picture_files.hpp"
#include "shooters_edge/client/effects/burning.hpp"
#include "shooters_edge/client/hud/screen_2d.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/remix/both_palettes.hpp"
#include "shooters_edge/client/sound/room_ear.hpp"
#include "shooters_edge/client/window/gpu_busy.hpp"
#include "shooters_edge/client/world/hung_lamps.hpp"
#include "shooters_edge/client/world/world_draw_internal.hpp"
#include "shooters_edge/client/world/world_extras.hpp"
#include "shooters_edge/client/world/world_materials.hpp"
#include "viewmodel/light.hpp"

namespace shooters_edge::client {

namespace ba = ge::bsp::app;
namespace sv = shooters_edge::server;
namespace gr = ge::render;

using namespace detail::world_draw;

namespace {

// The pack's textures as classic-enhance left them in its cache (`user` its folder's path):
// upscaled, with their glow; the map's own where the cache has none.
bool from_cache(void* user, std::string_view name, uint32_t w, uint32_t h,
                std::span<const uint8_t> /*indexed*/, std::span<const uint8_t> /*palette*/,
                std::vector<uint8_t>* rgba) {
  const auto& from = *static_cast<const std::filesystem::path*>(user);
  return ge::classic::cached_texture(from, name, w, h, rgba);
}

// Their relief (normal, height, roughness) beside them, for the modern look to light them by.
bool surface_from_cache(void* user, std::string_view name, uint32_t w, uint32_t h,
                        std::vector<uint8_t>* rgba) {
  const auto& from = *static_cast<const std::filesystem::path*>(user);
  return ge::classic::cached_surface(from, name, w, h, rgba);
}

// The name of the map's own sky: its box's, else its sky texture's, no folder of textures before
// it. Empty: it has none.
std::string own_sky_name(const ba::Scene& scene) {
  if (!scene.sky_box_name.empty()) return scene.sky_box_name;
  if (scene.sky_texture >= scene.map.textures.size()) return {};
  std::string name = ge::console::lower(scene.map.textures[scene.sky_texture].name);
  if (name.starts_with("textures/")) name.erase(0, 9);
  return name;
}

// THE MAP'S WINDOWS by its own game's table (ClientModule::window_rows), planned as panes of glass,
// and its teleporters, planned as water (no table needed).
ge::bsp::WindowPlan read_windows(const ge::bsp::Map& map,
                                 std::span<const ge::bsp::MapPicture> pictures,
                                 std::span<const uint8_t> palette, const GameAdapter& game) {
  for (const ClientModule* m : client_modules())
    if (m->window_rows != nullptr && m->adapter != nullptr && m->adapter().game == game.game)
      return ge::bsp::plan_windows(map, pictures, palette, m->window_rows());
  return ge::bsp::plan_windows(map, pictures, palette, {});
}

// THE SKY THE MAP STANDS UNDER in the modern look (bsp/app/sky_moods.hpp): the mood of
// its own game's row for it or for the sky it asks for, else one dealt to suit its sky's colours.
void read_map_sky(WorldRead& r, const std::string& map, const GameAdapter& game) {
  std::span<const ge::bsp::SkyRow> rows;
  for (const ClientModule* m : client_modules()) {
    if (m->sky_rows == nullptr || m->adapter == nullptr || m->adapter().game != game.game) continue;
    rows = m->sky_rows();
    r.sky_rows = true;
  }
  r.sky = ba::pick_sky(r.scene.sky_colours, map);
  r.classic = r.sky;
  if (ba::dark_sky(r.sky)) ba::night_over(r.classic, map);
  const ge::bsp::SkyRow row = ge::bsp::row_for(rows, map, own_sky_name(r.scene));
  const ba::SkyMood* mood = ba::mood_named(row.mood);
  if (mood == nullptr) mood = ba::mood_named(ba::mood_for(r.sky, map));
  r.own = ba::mood_over(r.sky, *mood);
  ba::turn_mood(r.own, row.light_yaw);
  ba::with_type(r.sky, r.own.type);  // the server's hour keeps the mood's air
  r.night = r.sky;
  ba::night_over(r.night, map);
}

// The box's pictures in the game's own colours, for the software look: read where all six are there
// and hold; without them that look draws the full colours.
void read_flat_sky(const SkyBoxFiles& found, std::span<const uint8_t> palette, ba::Scene& scene) {
  if (palette.size() < 768) return;
  std::array<ge::assets::Image, 6> pictures;
  for (size_t i = 0; i < 6; ++i) {
    ge::assets::IndexedImage indexed;
    if (found.flat[i].empty() ||
        !ge::assets::decode_pcx(found.flat[i], found.paths[i], &indexed, nullptr))
      return;
    ge::assets::Image& p = pictures[i];
    p.width = indexed.width;
    p.height = indexed.height;
    p.rgba.reserve(indexed.indices.size() * 4);
    for (const uint8_t index : indexed.indices) {
      const uint8_t* rgb = &palette[size_t(index) * 3];
      p.rgba.insert(p.rgba.end(), {rgb[0], rgb[1], rgb[2], 255});
    }
  }
  ba::add_flat_sky(pictures, &scene);
}

// THE MAP'S OWN SKY BOX: the one `sky` typed for this map (shooters_edge/classic/sky_typed.hpp,
// turned as typed), else `r_skyname`, else the worldspawn's `sky` (or `_sky`, or `skyname`), names
// six pictures (files.hpp's `sky_box_files`), read and built into the scene's box
// (bsp/app/sky_box.hpp), drawn where the pack's sky is drawn. A box with a picture missing or
// unreadable is not drawn: the sky texture's layers are, with a status line saying why. A Quake II
// map's sky is the one its server sends (`q2_sky`: the world's `sky`, else the server's own),
// turned by its `skyaxis` and `skyrotate`. A map in a sky group (`skygroup`,
// shooters_edge/classic/content/map_groups.hpp) draws the box named after its group in place of any
// other. True: the box drawn is the player's, by a name they gave or a picture of theirs in the
// place of the game's. `named`: a box the player names, its pictures handed on as well, for a map
// whose materials draw its sky.
bool read_sky_box(const SearchPath& files, std::span<const uint8_t> palette, ba::Scene& scene,
                  const look::Picture& picture, std::string_view map,
                  std::optional<std::array<ge::assets::Image, 6>>& named) {
  const bool typed = picture.sky_typed.for_map(map);
  std::string name = typed ? picture.sky_typed.name : picture.sky_name;
  // The map's own game may say its sky (ClientModule::map_sky), and how it turns.
  if (const ClientModule* m = client_module(ge::classic::map_look(scene.map).game);
      m != nullptr && m->map_sky != nullptr) {
    std::string sky, sky_axis, sky_rotate;
    m->map_sky(scene.map, sky, sky_axis, sky_rotate);
    if (name.empty()) name = sky;
    std::istringstream axis(sky_axis);
    for (double& a : scene.sky_axis)
      if (!(axis >> a)) a = 0;
    scene.sky_rotate = std::strtod(sky_rotate.c_str(), nullptr);
  }
  if (name.empty() && !scene.map.entities.empty()) {
    const ge::bsp::Entity& world = scene.map.entities[0];
    name = world.get("sky");
    if (name.empty()) name = world.get("_sky");
    if (name.empty()) name = world.get("skyname");
  }
  if (typed) {
    std::copy(picture.sky_typed.axis.begin(), picture.sky_typed.axis.end(), scene.sky_axis);
    scene.sky_rotate = picture.sky_typed.rotate;
  }
  bool players = typed || !picture.sky_name.empty();
  if (files.groups && !typed)
    if (std::string group = ge::classic::content::group_of(files.groups->skies, map);
        !group.empty()) {
      name = std::move(group);
      players = true;
    }
  if (name.empty()) return false;
  scene.sky_box_name = ge::console::lower(name);
  GE_ZONE("world.sky_box");
  SkyBoxFiles found;
  std::string missing;
  if (!sky_box_files(files, name, &found, &missing)) {
    ge::core::output::status("shooters_edge: the sky box " + name + " has no " + missing +
                             " picture under env/ or gfx/env/; the map's sky is drawn");
    return false;
  }
  std::array<ge::assets::Image, 6> pictures;
  for (size_t i = 0; i < 6; ++i) {
    const std::string& at = found.paths[i];
    const std::span<const uint8_t> bytes = found.bytes[i];
    std::string why;
    std::optional<ge::assets::Image> img = decode_picture(bytes, at, palette, &why);
    if (!img || img->width <= 0 || img->height <= 0) {
      std::string line = "shooters_edge: " + at + " did not read";
      if (!why.empty()) line.append(" (").append(why).append(")");
      ge::core::output::status(line + "; the map's sky is drawn");
      return false;
    }
    pictures[i] = std::move(*img);
  }
  std::string why;
  if (!ba::build_sky_box(pictures, &scene, &why)) {
    ge::core::output::status("shooters_edge: " + why + "; the map's sky is drawn");
    return false;
  }
  read_flat_sky(found, palette, scene);
  ge::core::output::status("shooters_edge: the sky box " + name + " from " + found.paths[0] +
                           " and its five fellows");
  if (players) named = std::move(pictures);
  return players || std::ranges::any_of(found.paths, [&](const std::string& at) {
           return ge::classic::content::stands_for_game_file(files, at);
         });
}

// The read's parts as load.read.* zones (the timedemo lab's load line splits load.read by them).
uint32_t read_zone(int part) {
  static const uint32_t ids[] = {
      ge::prof::zone_id("load.read.palette"), ge::prof::zone_id("load.read.textures"),
      ge::prof::zone_id("load.read.scene"),   ge::prof::zone_id("load.read.sky"),
      ge::prof::zone_id("load.read.trace"),   ge::prof::zone_id("load.read.models")};
  return ids[part];
}

// A map's rebaked light from the cache: `found` none there; `sourced` under r_light_sources 2,
// where the cache has the light made from the real sources: its brightness against the plain
// bake's carried luxel by luxel (fold_source_gain). Megabytes each, so the two are read side by
// side.
struct CachedLight {
  bool found = false, sourced = false;
  ge::bsp::Rebaked baked;
};
CachedLight cached_light(const std::filesystem::path& cache, const std::string& map,
                         bool by_sources) {
  CachedLight out;
  ge::bsp::Rebaked sourced;
  std::future<bool> beside;
  if (by_sources)
    beside = std::async(std::launch::async,
                        [&] { return ge::classic::cached_rebake(cache, map, 0, &sourced, true); });
  out.found = ge::classic::cached_rebake(cache, map, 0, &out.baked);
  const bool in = beside.valid() && beside.get();
  out.sourced = out.found && in && sourced.lm.size() == out.baked.lm.size() &&
                ge::bsp::fold_source_gain(&sourced, out.baked);
  if (out.sourced) out.baked = std::move(sourced);
  return out;
}

}  // namespace

void WorldReadDeleter::operator()(WorldRead* r) const { delete r; }

WorldReadPtr read_world(const SearchPath& files, const LoadedMap& map, const look::Picture& picture,
                        const ModelLoad& models, std::string& error, const GameAdapter& game) {
  GE_ZONE("world.read");
  // The read writes nothing to the game folder: its listings are taken once for the whole read.
  const ge::classic::content::HoldFolderListings listings;
  WorldReadPtr r(new WorldRead);
  r->picture = picture;
  r->classic_grade =
      std::async(std::launch::deferred, [] { return look::palette_grade({}); });  // the identity
  if (!map.from_file) return r;
  ge::prof::ZoneParts parts;
  // Each part's zone, and the share of the read behind it (a loading bar's: about its time).
  const auto part = [&](int zone, float share) {
    parts.begin(read_zone(zone));
    if (models.share != nullptr) models.share->store(share);
  };
  part(0, 0.0f);  // the palettes, the grade, the enhanced cache's place
  std::vector<uint8_t> store;
  const ge::classic::content::Profile& content = profiles::content_of(*game.game);
  std::span<const uint8_t> palette = game_palette(files, store, content);
  std::vector<uint8_t> grey;
  if (palette.size() < 768) {  // no palette in the packs (Quake III's): a made one, so the map
    // still shows and the models made here (the spent cases) keep their colours: a 6x6x6 cube of
    // colours, then a grey ramp.
    grey.resize(768);
    for (size_t i = 0; i < 256; i++) {
      uint8_t* c = &grey[i * 3];
      if (i < 216) {
        c[0] = static_cast<uint8_t>(i / 36 * 51);
        c[1] = static_cast<uint8_t>(i / 6 % 6 * 51);
        c[2] = static_cast<uint8_t>(i % 6 * 51);
      } else {
        c[0] = c[1] = c[2] = static_cast<uint8_t>((i - 216) * 255 / 39);
      }
    }
    palette = grey;
    if (!content.palette.empty())  // a game with none of its own lacks nothing
      ge::core::output::status("shooters_edge: no palette in " + std::string(content.palette) +
                               " in the game's files; drawing with a made one");
  }
  const std::vector<uint8_t> palette_copy(palette.begin(), palette.end());
  // Another game's map (classic remix): its textures and sky in its own game's palette, the
  // played game's models in the played game's.
  std::vector<uint8_t> map_palette = palette_copy;
  if (const ge::classic::content::Profile* from = ge::classic::content::find_profile(map.from_game);
      from != nullptr && !map.from_game.empty()) {
    std::vector<uint8_t> other_store;
    const std::span<const uint8_t> other = game_palette(files, other_store, *from);
    if (other.size() >= 768) map_palette.assign(other.begin(), other.end());
  }
  // The classic specks' colours (classic_particles.hpp). Their numbers are always Quake's, so
  // with another game's files open beside (classic remix) they are painted by Quake's. A game of
  // no palette with none of Quake's files has none of its specks.
  r->speck_palette = read_both_palettes(files).first;
  r->lent_specks = !r->speck_palette.empty();
  if (!r->lent_specks && (grey.empty() || !content.palette.empty()))
    r->speck_palette = palette_copy;
  if (grey.empty() && game.game->palette_look) r->grade_palette = palette_copy;
  if (!r->grade_palette.empty())
    r->classic_grade =
        std::async(std::launch::async, look::palette_grade,
                   std::vector<uint8_t>(r->grade_palette));  // a copy: `r` may go before it is done
  // The enhanced cache, when this pack's were enhanced (the in-game menu's ENHANCE): keyed by the
  // packs' bytes, looked up once for the textures, the rebake and the skins. Another game's map
  // and things (classic remix) come from that game's own cache.
  const bool any = picture.ce.textures || picture.ce.rebake || picture.ce.models;
  ge::classic::GameCaches caches(files, content);
  const ge::classic::content::Profile* map_from =
      map.from_game.empty() ? nullptr : ge::classic::content::find_profile(map.from_game);
  std::filesystem::path cache =
      any ? caches.of_game(map_from != nullptr ? *map_from : content) : std::filesystem::path{};
  // The map's light rebaked into the cache too (r_rebake: its lightmaps stage; the modern look adds
  // its bounce under the live lights), on a thread of its own: taken once the map is read. Nobody
  // sees it under the living light, so it is not read there. A player's map in the packs' place has
  // its own light.
  const bool modern = look::look_of(picture) != look::Look::classic;
  const int sources = modern ? int(std::lround(std::clamp(picture.light_sources, 0.0, 2.0))) : 0;
  std::future<CachedLight> rebake;
  if (picture.ce.rebake && !cache.empty() && !living_wanted(look::look_of(picture), picture) &&
      !ge::classic::content::stands_for_game_file(files, "maps/" + map.name + ".bsp"))
    rebake = std::async(std::launch::async, cached_light, cache, map.name, sources >= 2);
  // The models first: their enhanced skins unpack beside the map's read (finish_models below).
  part(5, 0.05f);
  // r_models_upscale: the models' enhanced skins, when this pack's were enhanced.
  ModelLoad load = models;
  if (picture.ce.models) load.caches = &caches;
  std::string no_figure;  // r_player_model: a figure of our own for Quake's players
  load.own_figure = r->own_figure = ge::classic::own_figure(picture.player_model, &no_figure);
  if (!no_figure.empty())
    ge::core::output::status("shooters_edge: r_player_model: " + no_figure +
                             "; the game's own figure is drawn. next: set it to classic or warden");
  // What of ours only a mission pack or a later game has is read when one is played.
  const bool packs =
      content.pack_things || ge::classic::content::plays_mission_pack(files, content);
  std::string no_weapons;  // cr_items se: weapons and boxes of our own for the game's
  load.own_weapons = r->own_weapons =
      picture.own_things ? ge::classic::own_weapons(&no_weapons, packs) : nullptr;
  if (!no_weapons.empty())
    ge::core::output::status("shooters_edge: cr_items se: " + no_weapons +
                             "; the game's own weapons are drawn. next: put the content folder "
                             "beside the program");
  std::string no_items;  // and armour and health
  load.own_items = r->own_items =
      ge::classic::own_items(picture.own_things ? ge::classic::kOwnThings : "", &no_items, packs);
  if (!no_items.empty())
    ge::core::output::status("shooters_edge: cr_items se: " + no_items +
                             "; the game's own items are drawn. next: put the content folder "
                             "beside the program");
  // r_lamps: lamps of our own where the map's lights are unseen, under the light that needs them.
  const bool relit = living_wanted(look::look_of(picture), picture);
  const LampMode lamps = relit ? lamp_mode(picture.lamps) : LampMode::none;
  const ge::classic::LampRow& hung =
      ge::classic::map_look(ge::bsp::family_of(map.file), bsp_version(map.file)).lamps;
  std::string no_lamps;
  if (lamps != LampMode::none)
    load.lamps = r->lamp_set = ge::classic::own_items(hung.set, &no_lamps);
  load.game_torch = hung.own_torch;
  // Another game's rules stand no torch at the map's names for one: the window does.
  // Rules that do stand them list the models.
  load.map_torches =
      !map.from_game.empty() && std::ranges::none_of(models.names, [](const std::string& name) {
        return name == kGameTorch || name == kGameBowl;
      });
  if (!no_lamps.empty())
    ge::core::output::status(
        "shooters_edge: r_lamps: " + no_lamps +
        "; no lamps are hung. next: put the content folder beside the program");
  r->models_memo = std::make_unique<ModelMemo>();
  load.memo = r->models_memo.get();
  // The classic look under vid_ref gl: the models' skins and the sprites in the palette the
  // 3D-card renderer uploaded them in, raised to its gamma (the content row's gl_gamma), as the
  // map's textures are (`box_gamma`). The window reads the world again when vid_ref changes.
  std::vector<uint8_t> model_palette = palette_copy;
  if (look::read_for_gl(picture) && content.gl_gamma > 0 && content.gl_gamma != 1)
    for (uint8_t& c : model_palette)
      c = static_cast<uint8_t>(std::clamp(
          std::floor(std::pow((c + 1) / 256.0, content.gl_gamma) * 255.0 + 0.5), 0.0, 255.0));
  r->models = start_models(files, model_palette, load, game);
  r->models_enhanced = load.caches != nullptr;
  r->listed = models.names.size();
  // r_textures_upscale: the enhanced textures.
  ba::TextureSource source;
  if (picture.ce.textures && !cache.empty()) {
    source.replace = from_cache;
    source.surface = surface_from_cache;
    source.most_texels = picture.wall_texels;
    source.user = &cache;
    ge::core::output::status("shooters_edge: the enhanced textures from " + cache.string());
  }
  // The map's textures as the game's adapter reads them.
  part(1, 0.15f);
  std::vector<uint8_t> picture_store;
  // Another game's map (classic remix) reads its textures as its own game stores them.
  const GameAdapter& map_game = map.from_game.empty() ? game : adapter_of(map.from_game);
  // The loaded game's own things (world_things.hpp): its module's, found by its adapter.
  MakeThings make_things = nullptr;
  for (const ClientModule* m : client_modules()) {
    // By the game it plays, not by address: the window reads with its own copy of the adapter.
    if (m->adapter != nullptr && m->adapter().game == game.game) {
      make_things = fx_of(m->id).make_things;
    }
  }
  // A game with none, its rules wearing another's (`cr_items`): that game's, lent to them.
  const std::span<const std::string> listed = models.listed.empty() ? models.names : models.listed;
  const GameAdapter* lender = &game;
  for (const ClientModule* m : client_modules()) {
    const FxModule& fx = fx_of(m->id);
    if (make_things != nullptr || m->adapter == nullptr || fx.lends == nullptr) continue;
    if (fx.lends(listed)) make_things = fx.lend_things, lender = &m->adapter();
  }
  // A 46 map's come by its materials, made for the look the world is read in; one another game
  // plays has no classic picture (that game's figures are the engine's own to draw).
  const bool foreign = !map.from_game.empty();
  ba::MaterialLook material_look =
      q3_material_look(picture.q3fx, look::lights_coloured(picture, ge::bsp::Family::v46));
  material_look.most_side = std::min(material_look.most_side, picture.picture_side);
  material_look.mist_as_shown = map_game.game != nullptr && map_game.game->mist_as_shown;
  material_look.sky_as_shown = map_game.game != nullptr && map_game.game->sky_as_shown;
  r->materials = read_materials(files, map.name, map.file,
                                look::look_of(picture) == look::Look::classic && !foreign,
                                picture.q3fx.flame_pace, material_look, &map_game, &game);
  const bool by_materials = r->materials != nullptr;
  std::vector<ge::bsp::MapPicture> pictures =
      by_materials ? std::vector<ge::bsp::MapPicture>{}
                   : map_game.map_textures(map_game, files, map.name, map.file, picture_store);
  source.pictures = by_materials ? &materials_pictures(*r->materials) : &pictures;
  // The maps a player gives with his textures go with the enhanced textures' switch.
  {
    std::vector<ge::bsp::MapPicture>& read =
        by_materials ? materials_pictures(*r->materials) : pictures;
    if (picture.ce.textures)
      lay_own_maps(read);  // and those he left out, made from his pictures
    else
      for (ge::bsp::MapPicture& p : read) p.maps = {};
  }
  if (by_materials) source.picture_gamma = material_look.picture_gamma;
  if (!by_materials && make_things != nullptr)
    r->materials =
        read_things_materials(files, map.name, picture.q3fx.flame_pace, material_look, *lender);
  // The 3D-card renderers' own mips beside the map's, for the classic look under `vid_ref gl`
  // alone: a second set of every texture, asked for again by `world_reads_differ`.
  {
    const ge::classic::content::Profile* from =
        map.from_game.empty() ? nullptr : ge::classic::content::find_profile(map.from_game);
    if (look::read_for_gl(picture)) source.box_gamma = (from != nullptr ? *from : content).gl_gamma;
    source.box_stretch = (from != nullptr ? *from : content).gl_stretch;
    source.warp_grid = (from != nullptr ? *from : content).gl_warp_grid;
    source.warp_centre = (from != nullptr ? *from : content).gl_warp_centre;
    source.warp_reach = (from != nullptr ? *from : content).gl_warp_reach;
  }
  source.lamps =
      picture.ce.glow;  // r_glow: a lamp's bright texels glow (Quake II's surface lights)
  // The map's coloured light, a .lit file beside it or in lits/, over the light it carries.
  std::vector<uint8_t> lit_store;
  std::string lit_path, lit_refused;
  const std::span<const uint8_t> lit = picture.load_lit
                                           ? map_lit(files, map.name, lit_store, &lit_path, content)
                                           : std::span<const uint8_t>{};
  part(2, 0.3f);  // the coloured light and the scene reader
  ba::Pack pack;  // the map file alone, as the scene reader takes it
  pack.bytes = map.file;
  pack.files.push_back({"maps/" + map.name + ".bsp", 0, static_cast<uint32_t>(map.file.size())});
  // A 46 map's curves cut as finely as r_subdivisions asks (the classic look's switches).
  ge::bsp::ReadOptions read;
  read.patch_error = std::clamp(picture.q3fx.subdivisions, 1.0f, 64.0f);
  // Its teleporters' fields drawn as the modern look's shimmering field (r_teleports).
  read.portal_fields = picture.ce.teleports && look::look_of(picture) != look::Look::classic;
  // A player's own flames burn as he made them.
  read.flame_fires = picture.ce.flames && look::look_of(picture) != look::Look::classic &&
                     !ge::classic::flames_replaced(files);
  // A sky by its material, whatever the map marked.
  if (by_materials)
    read.sky_of = [&book = materials_book(*r->materials)](std::string_view name) {
      const ge::bsp::Material* m = book.find(name);
      return m != nullptr && !m->refused() && m->sky;
    };
  // Its lamps' faces (their materials' q3map_surfacelight) as a 38 map's light panels: the real
  // sources r_light_sources sorts its lights by, in the modern look.
  if (by_materials && look::look_of(picture) != look::Look::classic)
    read.lamp_of = [&book = materials_book(*r->materials)](std::string_view name) {
      const ge::bsp::Material* m = book.find(name);
      if (m == nullptr || m->refused() || m->sky || !(m->surface_light > 0)) return int32_t{0};
      return int32_t(std::lround(std::min(m->surface_light, 1e6f)));
    };
  if (!ba::load_scene(pack, pack.files[0].name, map_palette, &r->scene, &error, source, lit,
                      &lit_refused, read)) {
    error = "the map " + map.name + " cannot be drawn: " + error;
    return nullptr;
  }
  if (!lit.empty()) {
    ge::core::output::status(
        lit_refused.empty()
            ? "shooters_edge: the coloured light of " + map.name + " from " + lit_path
            : "shooters_edge: " + lit_path + " was made for another build of " + map.name +
                  "; drawn with the map's own light");
  }
  // The software look's colourmap: the map's own game's (a remixed map keeps its game's shades).
  {
    const ge::classic::content::Profile* map_content =
        ge::classic::content::find_profile(map.from_game);
    if (map_content == nullptr || map.from_game.empty()) map_content = &content;
    ba::set_colormap(r->scene, ge::classic::content::game_colormap(files, *map_content),
                     map_palette);
  }
  part(3, 0.55f);  // the sky box, the rebake, the sky's style, a 46 map's materials
  std::optional<std::array<ge::assets::Image, 6>> named_sky;
  r->players_sky = read_sky_box(files, map_palette, r->scene, picture, map.name, named_sky);
  if (load.map_torches) r->torches = map_torches(r->scene.map);
  // r_light_sources and r_light_accents: the lights sorted by the sources the player sees, the
  // fill lights handed to theirs under 2, and the bright details' own glows (light_sources.hpp).
  if (relit) {
    r->lamps = hang_lamps(r->scene, r->lamp_set != nullptr ? lamps : LampMode::none);
    if (!r->lamps.empty())
      ge::core::output::status("shooters_edge: r_lamps: " + std::to_string(r->lamps.size()) +
                               " lamps hung in " + map.name);
  }
  const bool accents = modern && picture.light_accents > 0.5;
  if (sources > 0 || accents) ba::sort_scene_lights(r->scene, sources >= 2, accents);
  if (rebake.valid()) {
    GE_ZONE("load.read.rebake");  // what is left of its read
    CachedLight light = rebake.get();
    if (light.found && light.baked.lm.size() == r->scene.map.vertices.size() * 2) {
      r->scene.rebake_gain = light.sourced;
      ba::attach_rebake(r->scene, std::move(light.baked));
      ge::core::output::status("shooters_edge: the rebaked light of " + map.name +
                               (light.sourced ? " (from its real sources)" : "") + " from " +
                               cache.string());
    }
  }
  r->has_map = true;
  // A sky that is its box: our sky's style is picked by what the box shows.
  if (ge::classic::map_look(r->scene.map).sky_by_box && r->scene.sky_box_face > 0)
    r->scene.sky_colours = ba::sky_box_colours(r->scene);
  read_map_sky(*r, map.name, map_game);
  if (by_materials && named_sky)  // what mirrors the sky mirrors the one drawn
    r->scene.sky_colours = ba::sky_box_colours(r->scene);
  {
    GE_ZONE("load.read.windows");
    r->windows = read_windows(r->scene.map, *source.pictures, map_palette, map_game);
  }
  r->water_lit = double(game.game->water_lit);
  r->top_y = r->scene.maxs[1];
  if (r->materials && !by_materials)  // what lights those things where the map stores no grid
    r->scene.map.light_grid =
        ge::bsp::floor_light_grid(ge::bsp::make_light_probe(r->scene.map), r->scene.map);
  if (living_wanted(look::look_of(picture), picture))
    r->lights = by_materials ? living_materials(r->scene.map, materials_book(*r->materials), files)
                             : living_skies(r->scene.map, pictures, map_palette);
  if (r->materials &&
      !read_materials_scene(*r->materials, files, r->scene.map, r->own, error, make_things,
                            models.figures, listed, picture.ce.models ? &caches : nullptr,
                            r->own_items, r->own_weapons, named_sky ? &*named_sky : nullptr)) {
    error = "the map " + map.name + " cannot be drawn by its materials: " + error;
    return nullptr;
  }
  if (by_materials) r->players_sky = materials_read_players_sky(*r->materials);
  bool known = true;
  // A painted sky holds its own land: one of ours stands round the map only where it is named.
  r->far_kind = ba::far_land_for(
      r->own, map.name, picture.far_land == "auto" ? "off" : std::string_view(picture.far_land),
      &known);
  if (!known) {
    ge::core::output::status("shooters_edge: r_farland " + picture.far_land +
                             " names no far land; next: set it to auto, off or a kind its help "
                             "lists");
  }
  if (r->far_kind != nullptr) {
    GE_ZONE("world.far_land");
    r->far_site = ba::far_site_of(r->scene, map.name);
    // Only the modern look draws it, at the skies' top stop (r_skies_quality high: r_quality 9
    // and 10), and never under a 46 map's own sky (its materials play that sky over the frame,
    // no land under it): read for any other picture, it waits for a frame that draws it.
    r->far_later = look::look_of(picture) == look::Look::classic ||
                   !look::far_land_at(look::custom_stops(picture).skies) ||
                   (r->materials && !r->sky_rows && materials_read_own_sky(*r->materials));
    if (!r->far_later) r->far_build.start(*r->far_kind, r->far_site);
  }
  part(4, 0.75f);  // the light probe and the world's ray tracer
  r->probe = ge::bsp::make_light_probe(r->scene.map);
  {
    GE_ZONE("world.rays");
    r->trace = ba::world_trace(r->scene.map);
  }
  part(5, 0.9f);
  finish_models(r->models, r->scene.map);
  return r;
}

}  // namespace shooters_edge::client
