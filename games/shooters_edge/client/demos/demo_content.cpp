// The files a demo draws from, read off its precache lists (demo_content.hpp).
//
// ge:summary A demo read through once for its maps, models and sounds
// ge:keywords q2 wal textures content_needs
// ge:keywords demo content files precache
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#include "shooters_edge/client/demos/demo_content.hpp"

#include <set>

#include "audio/sound_file.hpp"
#include "bsp/material.hpp"
#include "bsp/read.hpp"
#include "bsp/wal.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/map_look.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/client/module/adapter_parts.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

namespace {

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// The file of the model `name`, or its folder where a model brings that. A map listed among the
// models (Quake II's first one is the level) is its file alone: its folder is every map.
std::string model_file(const PageFiles* page, std::string_view name) {
  const size_t slash = name.rfind('/');
  const bool folder = page != nullptr && page->model_folders && slash != std::string_view::npos &&
                      !name.ends_with(".bsp");
  return std::string(folder ? name.substr(0, slash + 1) : name);
}

}  // namespace

void game_basics(const GameAdapter& game, std::vector<std::string>& out) {
  const PageFiles* page = game.page_files;
  if (page != nullptr) out.insert(out.end(), page->basics.begin(), page->basics.end());
  // Every weapon a player may hold: a set with one missing is not drawn at all, and a recording
  // lists only the map's.
  if (game.game == nullptr) return;
  for (const std::string_view held : game.game->held_weapons) out.push_back(model_file(page, held));
}

bool demo_files(std::span<const uint8_t> demo, std::vector<std::string>& names,
                std::string& error) {
  names.clear();
  Demo d;
  if (!open_demo({demo.begin(), demo.end()}, d, error)) return false;
  const GameAdapter& game = d.state.module != nullptr && d.state.module->adapter != nullptr
                                ? d.state.module->adapter()
                                : home_adapter();
  const PageFiles* page = game.page_files;
  std::set<std::string> out;
  std::vector<std::string> found;
  game_basics(game, found);
  int levels = -1;
  size_t models = 0, sounds = 0;
  const auto take = [&] {  // at each level's start, and whenever its lists grow
    const DemoState& s = d.state;
    if (s.levels == levels && s.models.size() == models && s.sounds.size() == sounds) return;
    levels = s.levels;
    models = s.models.size();
    sounds = s.sounds.size();
    if (!s.map.empty()) found.push_back("maps/" + s.map + ".bsp");
    for (const std::string& m : s.models)
      if (!m.empty() && m[0] != '*' && m[0] != '#') found.push_back(model_file(page, m));
    for (const std::string& snd : s.sounds)  // `*name`: a player's own, with his figure
      if (!snd.empty() && snd[0] != '*') found.push_back("sound/" + snd);
    if (page != nullptr && page->recorded != nullptr) page->recorded(s, found);
  };
  std::string why;
  while (next_frame(d, why) == DemoRead::frame) take();
  take();
  for (std::string& name : found)
    for (std::string& held : ge::audio::sound_names(lower(std::move(name))))
      out.insert(std::move(held));  // a sound under whichever ending the game's files keep it
  names.assign(out.begin(), out.end());
  return true;
}

namespace {

// The pictures the materials a map names are drawn with, by its own game's scripts read as that
// game reads them, whichever games the program holds (a name with no script is the picture of that
// name), as the packs hold them.
void material_pictures(const ge::bsp::Map& map, std::string_view path,
                       const ge::vfs::SearchPath& packs, std::vector<std::string>& more) {
  namespace br = ge::bsp;
  SearchPath files;
  files.vfs = packs;
  br::MaterialOptions options;
  parts::material_reading(adapter_of(ge::classic::map_look(map).game), files, path, options);
  const ge::classic::content::MaterialSet set =
      ge::classic::content::open_materials(files, options, path);
  const auto held = [&](std::string_view f) { return ge::vfs::find(files.vfs, f) != nullptr; };
  const auto picture = [&](std::string_view n) {
    if (std::string f = br::picture_file(n, held); !f.empty()) more.push_back(std::move(f));
  };
  std::set<std::string> asked;
  const auto material = [&](const auto& self, std::string_view n) -> void {
    if (n.empty() || !asked.insert(br::material_key(n)).second) return;
    const br::Material* m = set.book.find(n);
    if (m == nullptr) {
      picture(n.find('.') == std::string_view::npos ? std::string(n) + ".tga" : std::string(n));
      return;
    }
    for (const br::Stage& stage : m->stages)
      for (const br::Layer& layer : stage.layers)
        for (const br::Picture& p : layer.frames)
          if (p.kind == br::PictureKind::file) picture(p.name);
    for (const std::string& sky : {m->sky_outer, m->sky_inner})
      for (int side = 0; side < 6 && !sky.empty(); side++) picture(br::sky_side(sky, side));
    // The pictures a light's colour is taken from.
    for (const std::string& light : {m->light_image, m->editor_image})
      if (!light.empty()) picture(light.find('.') == std::string::npos ? light + ".tga" : light);
    self(self, m->sun_material);
  };
  for (const br::Texture& t : map.textures) material(material, t.name);
  for (const br::Fog& f : map.fogs) material(material, f.material);
  // What the game itself draws (an item, a weapon, a hit) lies in the folders its row names whole
  // (page_files.hpp), but for the walls' pictures its scripts borrow.
  for (const br::Material& m : set.book.materials()) {
    if (m.name.starts_with("textures/")) continue;
    for (const br::Stage& stage : m.stages)
      for (const br::Layer& layer : stage.layers)
        for (const br::Picture& p : layer.frames)
          if (p.kind == br::PictureKind::file && lower(p.name).starts_with("textures/"))
            picture(p.name);
  }
}

}  // namespace

void content_needs(std::string_view name, std::span<const uint8_t> bytes,
                   const ge::vfs::SearchPath& files, std::vector<std::string>& more) {
  if (name.size() < 4 || name.substr(name.size() - 4) != ".bsp") return;
  ge::bsp::Map map;
  std::string error;
  if (!ge::bsp::read_bsp(bytes, &map, &error)) return;
  if (map.family == ge::bsp::Family::v38)
    for (const ge::bsp::Texture& t : map.textures)
      if (!t.name.empty()) more.push_back(ge::bsp::wal_path(t.name));
  if (map.family == ge::bsp::Family::v46) material_pictures(map, name, files, more);
  // Its own sky box (world_draw.cpp's `sky_box_files`): the six faces under env/, in the two
  // forms a game keeps them (the window takes the first it finds).
  if (map.entities.empty()) return;
  const ge::bsp::Entity& world = map.entities[0];
  std::string sky = world.get("sky");
  if (sky.empty()) sky = world.get("_sky");
  if (sky.empty()) sky = world.get("skyname");
  if (sky.empty() || sky.find_first_of("./\\") != std::string::npos) return;
  for (const char* side : {"rt", "bk", "lf", "ft", "up", "dn"})
    for (const char* ext : {".tga", ".pcx"}) more.push_back("env/" + sky + side + ext);
}

}  // namespace shooters_edge::client
