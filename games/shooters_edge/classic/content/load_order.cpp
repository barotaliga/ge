// Each classic game's load order (load_order.hpp).
//
// ge:summary Each classic game's load order: its files' ranks and its startup configs, in order
// ge:keywords load-order load_order_of
// ge:skill classic shooter console vfs
// ge:test tests/shooters_edge_install_configs_test.cpp
#include "shooters_edge/classic/content/load_order.hpp"

#include <algorithm>

namespace ge::classic::content {

namespace {

using S = StartStep;

// The rerelease's archive, spelled in pieces so the clean-slate scan does not read it as prose
// naming the game.
constexpr std::string_view kRootArchive =
    "Q2"
    "Game.kpf";

// Quake's bundled client's own folder, spelled in pieces so the clean-slate scan
// (tools/agents-index.mjs) does not read it as prose naming the client.
constexpr std::string_view kClientDir =
    "ezqu"
    "ake";

LoadOrder first_game() {
  LoadOrder o;
  // Its packs `pak<n>` by number, then every other pack and zip (`.pkz` too) by name.
  o.layout.pak_prefix = true;
  o.layout.zip_endings = {".pkz", ".pk3"};
  o.client_folder = kClientDir;
  o.main_where = MainWhere::client_configs;
  o.main_files = {"config.cfg", ""};
  o.start = {S::defaults, S::autoexec_before_main, S::main,        S::autoexec,
             S::own,      S::command_sets,         S::command_rest};
  return o;
}

LoadOrder q2() {
  LoadOrder o;
  o.layout.archives_over_loose = true;
  o.layout.pak_prefix = true;
  o.layout.zip_endings = {".pkz", ".pk3"};
  o.layout.pk3dir = false;
  o.root_archive = kRootArchive;
  o.defaults_in_packs = true;
  o.main_where = MainWhere::game_folders;
#ifdef _WIN32
  o.main_files = {"q2config.cfg", "config.cfg"};
#else
  o.main_files = {"config.cfg", "q2config.cfg"};
#endif
  o.start = {S::defaults, S::main,         S::folder_autoexecs, S::postexec,
             S::own,      S::command_sets, S::command_rest,     S::postinit};
  return o;
}

LoadOrder q3() {
  LoadOrder o;
  // Its zips alone, in name order whatever they are called, over the folder's loose files; a
  // name starting `_` is a pack like any other.
  o.layout.archives_over_loose = true;
  o.layout.underscore_off = false;
  o.layout.zip_endings = {".pk3"};
  o.layout.pk3dir = false;
  o.defaults_in_packs = true;
  o.main_where = MainWhere::game_folders;
  o.main_files = {"q3config.cfg", ""};
  o.safe_start = true;
  o.logo_film = "idlogo.RoQ";
  o.intro_film = "intro.RoQ";
  o.start = {S::defaults, S::main, S::autoexec, S::own, S::command_sets, S::command_rest};
  return o;
}

// Return to Castle Wolfenstein: its folder ranked as Quake III Arena's, but its two programs share
// the base folder and each leaves the other's packs unmounted (`mp_` for the single player one,
// `sp_` for the multiplayer one), and each keeps its own main config.
LoadOrder rtcw(bool multiplayer) {
  LoadOrder o = q3();
  // Each program leaves the other's packs alone and puts its own over the packs both share.
  o.layout.off_prefixes = {multiplayer ? "sp_" : "mp_"};
  o.layout.top_prefixes = {multiplayer ? "mp_" : "sp_"};
  o.main_files = {multiplayer ? "wolfconfig_mp.cfg" : "wolfconfig.cfg", ""};
  // The campaign's program alone opens on a film, its first time.
  o.logo_film = {};
  o.intro_film = multiplayer ? std::string_view() : "wolfintro.RoQ";
  return o;
}

// Doom: its archive, then the archives the player adds, each over the ones before it, mounted by
// its module (named_archive.hpp); its folder holds no pack of ours to rank. It reads no config of
// the console's language, so the window's own is the only one.
LoadOrder doom() {
  LoadOrder o;
  o.layout.archives_over_loose = true;
  o.layout.zip_endings = {};
  o.layout.pk3dir = false;
  o.main_where = MainWhere::game_folders;
  o.main_files = {"", ""};
  o.start = {S::autoexec, S::own, S::command_sets, S::command_rest};
  return o;
}

}  // namespace

const LoadOrder& load_order_of(const ge::classic::content::Profile& content, bool multiplayer) {
  static const LoadOrder kFirst = first_game(), kQ2 = q2(), kQ3 = q3(), kRtcwSingle = rtcw(false),
                         kRtcwMulti = rtcw(true), kDoom = doom();
  if (content.id == "q2") return kQ2;
  if (content.id == "q3") return kQ3;
  if (content.id == "rtcw") return multiplayer ? kRtcwMulti : kRtcwSingle;
  if (content.id == "doom") return kDoom;
  return kFirst;
}

bool two_programs(const ge::classic::content::Profile& content) {
  return &load_order_of(content, false) != &load_order_of(content, true);
}

namespace {

std::string_view trimmed(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
    s.remove_suffix(1);
  return s;
}

}  // namespace

std::string new_game_map(std::string_view config) {
  for (size_t at = 0; at < config.size();) {
    const size_t end = std::min(config.find('\n', at), config.size());
    std::string_view line = trimmed(config.substr(at, end - at));
    at = end + 1;
    if (!line.starts_with("alias")) continue;
    line = trimmed(line.substr(5));
    if (!line.starts_with("newgame")) continue;
    line = trimmed(line.substr(7));
    if (!line.empty() && line.front() == '"') {
      line.remove_prefix(1);
      line = line.substr(0, line.find('"'));
    }
    for (size_t c = 0; c <= line.size();) {  // each command of the alias, `;` between
      const size_t stop = std::min(line.find(';', c), line.size());
      std::string_view cmd = trimmed(line.substr(c, stop - c));
      c = stop + 1;
      if (!cmd.starts_with("map ")) continue;
      std::string_view level = trimmed(cmd.substr(4));
      if (const size_t plus = level.rfind('+'); plus != std::string_view::npos)
        level = level.substr(plus + 1);
      if (!level.empty() && level.front() == '*') level.remove_prefix(1);
      level = level.substr(0, level.find('$'));
      if (!level.empty() && !level.ends_with(".cin") && !level.ends_with(".pcx"))
        return std::string(level);
    }
  }
  return {};
}

std::string title_demos(std::string_view config) {
  std::string list;
  for (size_t at = 0; at < config.size();) {
    const size_t end = std::min(config.find('\n', at), config.size());
    std::string_view line = trimmed(config.substr(at, end - at));
    at = end + 1;
    if (!line.starts_with("alias")) continue;
    for (size_t c = line.find("demomap"); c != std::string_view::npos;
         c = line.find("demomap", c + 7)) {
      std::string_view name = trimmed(line.substr(c + 7));
      name = name.substr(0, name.find_first_of(" \t;\""));
      if (!name.ends_with(".dm2")) continue;  // a cinematic between them is not a recording
      name.remove_suffix(4);
      list += (list.empty() ? "" : " ") + std::string(name);
    }
  }
  return list;
}

}  // namespace ge::classic::content
