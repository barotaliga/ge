// Quake III Arena's dedicated server, its maps and its own commands (q3_dedicated.hpp): the
// bots seated and let go, a map read and served, the next map by the rotation, and every command
// the server runs itself (map, devmap, kick, say, status words, the files' paths).
//
// ge:summary Quake III Arena's dedicated server: map changes, the rotation and the server's own
// ge:summary commands
// ge:keywords q3 dedicated map-change nextmap maprotation devmap spmap clientkick kick say path
// ge:keywords fdir whereis sv_map_repo map-repository sv_maprepo repo_waits
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include "shooters_edge/q3/net/q3_dedicated_internal.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"

namespace shooters_edge::net {

using namespace detail::q3_dedicated;

namespace detail::q3_dedicated {

// Whether slot `n` holds a bot: one of the server's own, or one a mod's own rules seated.
bool bot_in(const Game& g, int n) {
  if (n < 0 || n >= 64) return false;
  if (g.own_bots) return size_t(n) < g.bots.seats.bots.size() && g.bots.seats.bots[size_t(n)];
  return g.serve.game && g.serve.game->module && ((g.serve.host.end.bots >> n) & 1U) != 0;
}

// Bot `n` let go: the server's own through its seats, a mod's through the mod's rules.
bool drop_bot(Game& g, int n, const char* why) {
  if (!bot_in(g, n)) return false;
  if (g.own_bots) return q3_serve_bots_drop(g.bots, g.serve, n);
  sv::q3_mod_drop_bot(*g.serve.game, n, why);
  return true;
}

void say_lines(Game& g, std::string_view text) {
  for (size_t at = 0; at < text.size();) {
    const size_t stop = std::min(text.find('\n', at), text.size());
    if (stop > at) g.said.emplace_back(text.substr(at, stop - at));
    at = stop + 1;
  }
}

std::vector<client::KnownGame> other_games(const Game& g) {
  std::vector<client::KnownGame> out;
  if (!g.remix) return out;
  for (size_t i = 0; i < std::size(g.installs); i++)
    if (!g.installs[i].empty())
      out.push_back({std::string(kRemixInstalls[i]), client::resolve_basedir(g.installs[i], ""),
                     client::Edition::full});
  return out;
}

// The map `name` read out of the packs, else (`cr_enabled`) out of another game's; null with why,
// in a player's words.
std::unique_ptr<Q3ServeLevel> read_map(const Game& g, const std::string& name, std::string& why) {
  std::vector<uint8_t> store;
  std::string script;
  const bool plain = !name.empty() && name.find_first_of("/\\.") == std::string::npos;
  std::span<const uint8_t> bytes =
      plain ? gc::content::find_file(g.files, "maps/" + name + ".bsp", store)
            : std::span<const uint8_t>();
  const bool foreign = plain && bytes.empty() &&
                       client::find_other_map(other_games(g), g.remix_packs, name, store, &script);
  if (foreign) bytes = store;
  if (bytes.empty()) {
    why = "There is no map \"" + name + "\" in the game's packs.";
    return nullptr;
  }
  auto level = std::make_unique<Q3ServeLevel>();
  if (!q3_serve_read_level(bytes, name, *level, why, foreign, script)) return nullptr;
  level->file_checksum = int32_t(ge::brush::md4_word(bytes));
  return level;
}

// The packs clients are told for the level on `map`, and whether they must prove them.
void tell_packs(Game& g, const std::string& map) {
  const std::string_view base = g.content->base_dir;
  gen3_tell_packs(
      g.told_packs,
      {.game = kQ3PackGame,
       .base = base,
       .folder = g.mod.empty() ? base : std::string_view(g.mod),
       .map = map,
       .read = g.read,
       .pure = g.set.pure,
       .sends = g.set.sends,
       .map_repo = g.repo_told,
       .unchecked =
           "No pk3 under the game folder holds the game's two programs (vm/cgame.qvm and "
           "vm/ui.qvm), so clients' files are not checked. Set sv_pure 0 to say so yourself."},
      g.files, g.serve.host.end.packs, g.said);
  if (!g.serve.host.end.pack_bytes)
    g.serve.host.end.pack_bytes = [game = &g](std::string_view name) {
      return gen3_told_bytes(game->told_packs, game->files, name);
    };
}

// `fresh` served to whoever is in; the level before it is let go once the match has left it.
bool serve_level(Game& g, std::unique_ptr<Q3ServeLevel> fresh) {
  take_remix_words(g);
  g.cvars.apply_latched();
  g.serve.host.end.game_folder = g.mod;
  sv::q3_read_item_settings(g.cvars, g.serve.game->set);
  if (!g.serve.game->module)
    sv::q3_read_physics(g.cvars, g.serve.game->set);  // a mod moves its own
  g.serve.game->set.keeps_log = !g.log.name.empty();  // the file is opened as the match logs
  g.read.clear();  // the level's packs are those it reads from here on
  tell_packs(g, fresh->name);
  g.serve.config.frame_ms = std::clamp(1000 / std::max(g.set.fps, 1), 8, 100);
  const bool started = q3_serve_start(g.serve, *fresh);
  if (!g.read.empty()) {  // what the rules read as the level began: told with the level
    tell_packs(g, fresh->name);
    q3_serve_settings_told(g.serve);
  }
  g.level = std::move(fresh);
  ge::gen3::server_state_told(g.cvars, g.serve.running, std::to_string(g.level->file_checksum));
  g.maps_served++;
  if (started) g.said.push_back("Serving the map " + g.level->name + ".");
  return started;
}

// THE MAP REPOSITORIES (net/map_repo_host.hpp). One step of the fetch of `name`: false when the
// change may go on now (the server holds the map, or it has just come); true while it waits, and
// when no repository gave it, which is said and lets the change go.
bool repo_holds_now(Game& g, const std::string& name) {
  const auto say = [&g](const std::string& line) {
    g.said.push_back(line);
    q3_server_command(g.serve.host.end, -1, "print \"" + line + "\n\"");
  };
  std::string failed;
  if (!repo_holds(g.repo, g.files, name, g.now_s, say, failed)) return false;
  if (!failed.empty() || g.repo.map.empty()) g.repo_then = nullptr;  // over: the level stays
  return true;
}

bool repo_waits(Game& g, const std::string& name, std::function<void(Game&)> then) {
  if (g.repo.repos.empty() || name.empty() || name.find_first_of("/\\.") != std::string::npos)
    return false;
  // Another installed game's map is played before one of the name is fetched.
  if (std::vector<uint8_t> store;
      g.remix && gc::content::find_file(g.files, "maps/" + name + ".bsp", store).empty() &&
      client::find_other_map(other_games(g), g.remix_packs, name, store))
    return false;
  if (!g.repo.map.empty() && g.repo.map != name) {  // another map asked: that fetch let go
    ge::shooter::map_repo_cancel(g.repo.fetch);
    g.repo.fetch = {};
    g.repo.map.clear();
  }
  g.repo_then = std::move(then);
  if (repo_holds_now(g, name)) return true;
  g.repo_then = nullptr;
  return false;
}

// Each pass: the fetch a change waits on moved on, the change run once its map is in.
void repo_step(Game& g) {
  if (!g.repo_then || g.repo.map.empty()) return;
  if (repo_holds_now(g, std::string(g.repo.map))) return;  // a copy: the fetch clears it
  std::exchange(g.repo_then, nullptr)(g);
}

bool change_map(Game& g, const std::string& name) {
  std::string why;
  std::unique_ptr<Q3ServeLevel> fresh = read_map(g, name, why);
  if (!fresh) {
    g.said.push_back(why);
    return false;
  }
  return serve_level(g, std::move(fresh));
}

// The same map from its file's start: a new match, not a restart in place.
void same_map(Game& g) {
  g.cvars.apply_latched();
  sv::q3_read_item_settings(g.cvars, g.serve.game->set);
  if (!g.serve.game->module)
    sv::q3_read_physics(g.cvars, g.serve.game->set);  // a mod moves its own
  g.serve.game->set.keeps_log = !g.log.name.empty();  // the file is opened as the match logs
  g.read.clear();
  tell_packs(g, g.level->name);
  if (q3_serve_start(g.serve, *g.level)) g.said.push_back("Serving the map " + g.level->name + ".");
  if (!g.read.empty()) {
    tell_packs(g, g.level->name);
    q3_serve_settings_told(g.serve);
  }
  g.maps_served++;
}

// A setting's text for `vstr` ("" when there is none by the name).
std::string text_of(const Game& g, std::string_view name) {
  const con::Cvar* held = g.cvars.find(name);
  return held != nullptr ? held->value : std::string();
}

// A match ended: the rotation's next map, else whatever the rules' `nextmap` line comes to (a
// map named, a config's chain of its own settings run by `vstr`, gen3/lines.hpp), else this one.
void next_map(Game& g) {
  if (const std::string following = ge::gen3::rotation_next(g.rotation); !following.empty()) {
    const auto change = [following](Game& in) {
      if (!change_map(in, following)) same_map(in);
    };
    if (repo_waits(g, following, change)) return;  // the change waits on its map
    if (change_map(g, following)) return;
  } else {
    const uint64_t before = g.maps_served;
    g.closing = true;
    const std::string line = g.serve.game->set.next_map;  // a command of it may set it anew
    const bool ended = ge::gen3::run_line(
        line, [&g](std::string_view name) { return text_of(g, name); },
        [&g](std::string_view one) { run_own(g, one); });
    g.closing = false;
    if (!ended) g.said.push_back("nextmap runs itself without end. The rest of it was dropped.");
    if (g.maps_served != before || g.repo_then) return;  // changed, or waits on its map
  }
  same_map(g);
}

// Words `from` on as one value, a space between.
std::string rest_of(const std::vector<std::string>& words, size_t from) {
  std::string value;
  for (size_t i = from; i < words.size(); i++) value += (i > from ? " " : "") + words[i];
  return value;
}

// A line that is the server's own to run, whoever asked (the console or the rules); false when
// it is none of them.
bool run_own(Game& g, std::string_view line) {
  std::vector<std::string> words;
  ge::gen3::line_words(line, words);
  if (words.empty()) return true;
  const std::string& word = words[0];
  if (ge::gen3::MapLine asked; ge::gen3::read_map_line(words, asked)) {
    if (asked.name.empty()) {
      g.said.push_back("The map is " + g.level->name + ". Name another after the word.");
      return true;
    }
    if (g.closing && ge::gen3::same_word(asked.name, g.level->name))
      return true;  // the same: no reload
    // Classic remix's part of the line says whose maps there are, so it is set before the map is
    // looked for.
    for (const auto& [name, value] : asked.settings)
      if (name.starts_with("cr_") || name.starts_with("fs_basedir_"))
        g.cvars.set(name, value, con::Source::local, true);
    // A map the server lacks: fetched from its map repositories first, the line run again then.
    if (repo_waits(g, asked.name, [again = std::string(line)](Game& in) { run_own(in, again); }))
      return true;
    // The single-player words never turn the cheats on here, `cheats 1` after the name or not.
    const bool single = asked.single, dev = asked.dev && !single;
    // Settings after the map's name are the match's and are set before it starts: a launcher's one
    // line, read whole however the lines before it reach the rules.
    for (const auto& [name, value] : asked.settings)
      g.cvars.set(name, value, con::Source::local, true);
    // The single-player words play the ladder's game: no warm-up, cheats off (the seats stay the
    // server's, which the core opened). The other words leave it for free for all; each takes
    // effect with the map.
    if (single) {
      g.cvars.set("g_gametype", std::to_string(gc::kQ3GameSinglePlayer), con::Source::code);
      g.cvars.set("g_dowarmup", "0", con::Source::code);
    } else if (const con::Cvar* type = g.cvars.find("g_gametype");
               type != nullptr && type->integer() == gc::kQ3GameSinglePlayer) {
      g.cvars.set("g_gametype", "0", con::Source::code);
    }
    // A new game: the single-player words and `devmap` let every bot go first, so an arena seats
    // only its own (a bot that sat through an earlier match would play it twice); `map` keeps them.
    if (single || dev)
      for (int n = 0; n < 64; n++) drop_bot(g, n, "a new game");
    if (change_map(g, asked.name) && g.serve.game != nullptr) {
      // Told with the level's settings; the console's own sv_cheats holds on every map.
      g.serve.game->set.cheats = dev || (g.told.cheats != 0 && !single);
      g.map_start_due = !single;  // a ladder's arena seats its own bots
    }
    return true;
  }
  g.desk.map = g.level->name;
  if (ge::gen3::server_line(g.serve.host.end, g.desk, words, g.said)) {
    if (ge::gen3::same_word(word, "killserver"))  // the server is shut down: the ladder's over
      g.cvars.set("ui_singleplayeractive", "0", con::Source::code);
    return true;
  }
  if (ge::gen3::same_word(word, "path")) {  // the search path, the source searched first at the top
    say_lines(g, gc::content::search_path_text(g.files));
    return true;
  }
  if (ge::gen3::same_word(word, "dir") || ge::gen3::same_word(word, "fdir") ||
      ge::gen3::same_word(word, "whereis")) {
    std::vector<std::string> asked = words;  // the words answer in any case
    for (char& c : asked[0]) c = char(c | 0x20);
    std::string out;
    gc::content::fs_command(g.files, asked, out);
    say_lines(g, out);
    return true;
  }
  if (ge::gen3::same_word(word, "vminfo") ||
      ge::gen3::same_word(word, "vmprofile")) {  // q3_vm_words.hpp
    sv::Q3ModuleCore* module = g.serve.game ? sv::q3_mod_core(*g.serve.game) : nullptr;
    for (std::string& row : ge::gen3::same_word(word, "vminfo")
                                ? sv::q3_vm_info("qagame", module)
                                : sv::q3_vm_profile("qagame", module))
      g.said.push_back(std::move(row));
    return true;
  }
  if (g.own_bots && ge::gen3::same_word(word, "addbot")) {
    // No name: a bot of the list no one plays yet, at the skill a bot is given when none is
    // named (a skill alone picks one: q3/bots/q3_module.cpp).
    std::string why;
    if (!q3_serve_bots_add(g.bots, g.serve, words.size() < 2 ? "4" : rest_of(words, 1), why))
      say_lines(g, why);  // a line each; nothing with bot_enable 0
    return true;
  }
  if (g.own_bots && ge::gen3::same_word(word, "botlist")) {
    for (std::string& row : q3_serve_bots_list(g.bots)) g.said.push_back(std::move(row));
    return true;
  }
  if (ge::gen3::same_word(word, "map_restart")) {
    // A restart in place cannot seat more players or play another game: with either waiting for
    // a map, the map is started again from its file. Otherwise the line is the match's own.
    if (!ge::gen3::waits_for_map(g.cvars, {"sv_maxclients", "g_gametype"})) return false;
    g.said.push_back("A setting that waits for a map was changed: the map starts again.");
    same_map(g);
    return true;
  }
  return ge::gen3::setting_line(g.cvars, words, g.said);
}

}  // namespace detail::q3_dedicated

}  // namespace shooters_edge::net
