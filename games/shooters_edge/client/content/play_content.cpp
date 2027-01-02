// The files a match on a map draws from, named (play_content.hpp).
//
// ge:summary The content paths a match on a map needs, named after a headless start
// ge:keywords play content files play_files precache
// ge:skill shooter net
// ge:test tests/shooters_edge_play_content_test.cpp
#include "shooters_edge/client/content/play_content.hpp"

#include <memory>
#include <set>
#include <utility>

#include "audio/sound_file.hpp"
#include "bsp/map.hpp"
#include "bsp/read.hpp"
#include "shooters_edge/classic/content/map_version_name.hpp"
#include "shooters_edge/client/demos/demo_content.hpp"
#include "shooters_edge/client/hud/page_files.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"

namespace shooters_edge::client {

namespace {

std::string lower(std::string s) {
  for (char& c : s)
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
  return s;
}

// Every figure a player of `game` may wear and every sound he and his things may make: a match is
// watched before its players are known.
void players(const GameAdapter& game, std::vector<std::string>& out) {
  if (game.page_files == nullptr) return;
  for (const std::span<const std::string_view> folders :
       {game.page_files->figures, game.page_files->heard})
    out.insert(out.end(), folders.begin(), folders.end());
}

}  // namespace

bool map_playable(std::string_view map) {
  // Neither a pickup's box nor a version of a map kept for the server that plays it.
  return map.substr(0, 2) != "b_" && !ge::classic::content::read_map_version_name(map);
}

bool play_files(const SearchPath& files, std::string_view map, const ListenOptions& opt,
                std::vector<std::string>& names, std::string& error, const GameAdapter& game) {
  names.clear();
  ge::quakec::Progs progs;
  if (!baseline_progs(progs, error)) return false;
  std::unique_ptr<LoadedMap> loaded = load_named_map(files, std::string(map), error);
  if (!loaded) return false;
  ListenOptions o = opt;
  o.files = &files;
  o.lobby = true;
  o.lobby_settings.min_players = 1;
  o.lobby_settings.countdown_s = 1;
  o.lobby_settings.warm_on_join = true;
  o.port = 0;
  o.transport = nullptr;
  Listen l;
  if (!listen_start(l, progs, std::move(loaded), o, error)) return false;
  listen_lobby(l, "warmup");
  listen_lobby(l, "ready");
  std::set<std::string> out;
  const auto take = [&] {
    if (l.server == nullptr) return;
    for (const std::string& m : l.server->models)
      if (!m.empty() && m[0] != '*') out.insert(lower(m));
    for (const std::string& s : l.server->sounds)
      if (!s.empty())
        for (std::string& held : ge::audio::sound_names("sound/" + lower(s)))
          out.insert(std::move(held));  // under whichever ending the game's files keep it
  };
  take();
  const auto frames = static_cast<int>(kPlayContentS / listen_tic(l));
  for (int i = 0; i < frames; i++) {
    listen_frame(l, {});
    take();
  }
  listen_stop(l);
  std::vector<std::string> basics;
  game_basics(game, basics);
  players(game, basics);
  out.insert(basics.begin(), basics.end());
  const std::string m = lower(std::string(map));
  out.insert("maps/" + m + ".bsp");
  out.insert("maps/" + m + ".lit");
  out.insert("gfx/");  // the menus and the scores, over the basics' status bar
  names.assign(out.begin(), out.end());
  return true;
}

bool watch_files(const SearchPath& files, std::string_view map, std::vector<std::string>& names,
                 std::string& error, const GameAdapter& game) {
  names.clear();
  const std::string path = "maps/" + lower(std::string(map)) + ".bsp";
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = find_file(files, path, store);
  if (bytes.empty()) {
    error = "the game's files do not hold " + path;
    return false;
  }
  ge::bsp::Map level;
  if (!ge::bsp::read_bsp(bytes, &level, &error)) return false;
  std::vector<std::string> found{path};
  game_basics(game, found);
  players(game, found);
  if (game.page_files != nullptr)
    found.insert(found.end(), game.page_files->match.begin(), game.page_files->match.end());
  for (const ge::bsp::Entity& e : level.entities) {
    for (const char* key : {"model", "model2"})
      if (const std::string m = e.get(key); !m.empty() && m[0] != '*') found.push_back(m);
    // A speaker's sound, by its name under sound/ or by its whole path.
    if (const std::string s = e.get("noise"); !s.empty() && s[0] != '*') {
      found.push_back("sound/" + s);
      found.push_back(s);
    }
  }
  std::set<std::string> out;
  for (std::string& name : found)
    for (std::string& held : ge::audio::sound_names(lower(std::move(name))))
      out.insert(std::move(held));  // a sound under whichever ending the game's files keep it
  names.assign(out.begin(), out.end());
  return true;
}

}  // namespace shooters_edge::client
