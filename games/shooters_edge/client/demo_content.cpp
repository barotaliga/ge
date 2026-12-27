// The files a demo draws from, read off its precache lists (demo_content.hpp).
//
// ge:summary A demo read through once for its maps, models and sounds
// ge:keywords q2 wal textures content_needs
// ge:keywords demo content files precache
// ge:skill shooter net
// ge:test tests/shooters_edge_demo_content_test.cpp
#include "shooters_edge/client/demo_content.hpp"

#include <set>

#include "brush/read.hpp"
#include "brush/wal.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/game_adapter.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace shooters_edge::client {

namespace {

// What every picture of this game reads, whatever the demo holds.
constexpr const char* kBasics[] = {
    "gfx/palette.lmp",   "gfx/colormap.lmp", "progs/player.mdl",  "progs/h_player.mdl",
    "progs/gib1.mdl",    "progs/gib2.mdl",   "progs/gib3.mdl",    "progs/missile.mdl",
    "progs/grenade.mdl", "progs/spike.mdl",  "progs/s_spike.mdl", "particles/",
    "gfx.wad",  // the status bar's pictures and letters
};

// What every picture of Quake II reads.
constexpr const char* kQ2Basics[] = {
    "pics/colormap.pcx",
    "particles/",
    // The status bar's numbers and its letters; its icons are the recording's own list's.
    "pics/conchars.pcx",
    "pics/field_3.pcx",
    "pics/num_minus.pcx",
    "pics/anum_minus.pcx",
    "pics/num_0.pcx",
    "pics/num_1.pcx",
    "pics/num_2.pcx",
    "pics/num_3.pcx",
    "pics/num_4.pcx",
    "pics/num_5.pcx",
    "pics/num_6.pcx",
    "pics/num_7.pcx",
    "pics/num_8.pcx",
    "pics/num_9.pcx",
    "pics/anum_0.pcx",
    "pics/anum_1.pcx",
    "pics/anum_2.pcx",
    "pics/anum_3.pcx",
    "pics/anum_4.pcx",
    "pics/anum_5.pcx",
    "pics/anum_6.pcx",
    "pics/anum_7.pcx",
    "pics/anum_8.pcx",
    "pics/anum_9.pcx",
};

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

}  // namespace

void game_basics(bool q2, const profiles::GameProfile* game, std::vector<std::string>& out) {
  if (q2)
    out.insert(out.end(), std::begin(kQ2Basics), std::end(kQ2Basics));
  else
    out.insert(out.end(), std::begin(kBasics), std::end(kBasics));
  // Every weapon a player may hold: a set with one missing is not drawn at all, and a recording
  // lists only the map's (Quake II's sits in a folder with its skins).
  if (game == nullptr) return;
  for (const std::string_view held : game->held_weapons)
    out.emplace_back(q2 ? held.substr(0, held.rfind('/') + 1) : held);
}

bool demo_files(std::span<const uint8_t> demo, std::vector<std::string>& names,
                std::string& error) {
  names.clear();
  Demo d;
  if (!open_demo({demo.begin(), demo.end()}, d, error)) return false;
  const bool q2 = d.state.format == DemoFormat::q2;
  std::set<std::string> out;
  std::vector<std::string> basics;
  const GameAdapter& game = d.state.module != nullptr && d.state.module->adapter != nullptr
                                ? d.state.module->adapter()
                                : home_adapter();
  game_basics(q2, game.game, basics);
  out.insert(basics.begin(), basics.end());
  int levels = -1;
  size_t models = 0, sounds = 0;
  const auto take = [&] {  // at each level's start, and whenever its lists grow
    const DemoState& s = d.state;
    if (s.levels == levels && s.models.size() == models && s.sounds.size() == sounds) return;
    levels = s.levels;
    models = s.models.size();
    sounds = s.sounds.size();
    if (!s.map.empty()) {
      out.insert("maps/" + lower(s.map) + ".bsp");
      if (!q2) out.insert("maps/" + lower(s.map) + ".lit");
    }
    for (const std::string& m : s.models) {
      if (m.empty() || m[0] == '*' || m[0] == '#') continue;
      const size_t slash = m.rfind('/');
      // A Quake II's model sits in a folder of its own with its skins.
      if (q2 && m.rfind("models/", 0) == 0 && slash != std::string::npos)
        out.insert(lower(m.substr(0, slash + 1)));
      else
        out.insert(lower(m));
    }
    for (const std::string& snd : s.sounds)
      if (!snd.empty() && snd[0] != '*') out.insert("sound/" + lower(snd));
    if (!q2) return;
    for (const std::string& img : s.images)
      if (!img.empty()) out.insert("pics/" + lower(img) + ".pcx");
    for (const std::string& look : s.looks) {
      const size_t slash = look.find('/');
      if (slash != std::string::npos && slash > 0)
        out.insert("players/" + lower(look.substr(0, slash + 1)));
    }
  };
  std::string why;
  while (next_frame(d, why) == DemoRead::frame) take();
  take();
  names.assign(out.begin(), out.end());
  return true;
}

void content_needs(std::string_view name, std::span<const uint8_t> bytes,
                   std::vector<std::string>& more) {
  if (name.size() < 4 || name.substr(name.size() - 4) != ".bsp") return;
  ge::brush::Map map;
  std::string error;
  if (!ge::brush::read_bsp(bytes, &map, &error)) return;
  if (map.family == ge::brush::Family::v38)
    for (const ge::brush::Texture& t : map.textures)
      if (!t.name.empty()) more.push_back(ge::brush::wal_path(t.name));
  // Its own sky box (world_draw.cpp's `sky_box_files`): the six faces under env/, in the two
  // forms a game keeps them (the window takes the first it finds).
  if (map.entities.empty()) return;
  const ge::brush::Entity& world = map.entities[0];
  std::string sky = world.get("sky");
  if (sky.empty()) sky = world.get("_sky");
  if (sky.empty()) sky = world.get("skyname");
  if (sky.empty() || sky.find_first_of("./\\") != std::string::npos) return;
  for (const char* side : {"rt", "bk", "lf", "ft", "up", "dn"})
    for (const char* ext : {".tga", ".pcx"}) more.push_back("env/" + sky + side + ext);
}

}  // namespace shooters_edge::client
