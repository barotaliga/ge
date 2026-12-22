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

// Whether `slot` is the player on this machine, whose window started the server: a kick passes
// them by, and one that named them tells everyone so (`all` passes them by quietly).
bool host_player(const Q3ServerSlot& slot, bool all, Game& g) {
  if (!q3_this_machine(slot.address)) return false;
  if (!all) sv::q3_send(*g.serve.game, -1, "print \"Cannot kick host player\n\"");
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
      out.push_back({i == 0 ? "q1" : "q2", client::resolve_basedir(g.installs[i], ""),
                     client::Edition::full});
  return out;
}

// The map `name` read out of the packs, else (`cr_enabled`) out of another game's; null with why,
// in a player's words.
std::unique_ptr<Q3ServeLevel> read_map(const Game& g, const std::string& name, std::string& why) {
  std::vector<uint8_t> store;
  const bool plain = !name.empty() && name.find_first_of("/\\.") == std::string::npos;
  std::span<const uint8_t> bytes =
      plain ? gc::content::find_file(g.files, "maps/" + name + ".bsp", store)
            : std::span<const uint8_t>();
  const bool foreign =
      plain && bytes.empty() && client::find_other_map(other_games(g), g.remix_packs, name, store);
  if (foreign) bytes = store;
  if (bytes.empty()) {
    why = "There is no map \"" + name + "\" in the game's packs.";
    return nullptr;
  }
  auto level = std::make_unique<Q3ServeLevel>();
  if (!q3_serve_read_level(bytes, name, *level, why, foreign)) return nullptr;
  level->file_checksum = int32_t(ge::brush::md4_word(bytes));
  return level;
}

// The settings only the server writes: what map file it holds and whether a match runs.
void told_state(Game& g) {
  const auto tell = [&g](const char* name, const std::string& value) {
    g.cvars.set(name, value, con::Source::code);
  };
  tell("sv_mapchecksum", g.level ? std::to_string(g.level->file_checksum) : std::string());
  tell("sv_running", g.serve.running ? "1" : "0");
}

// The level's map played out of its map pack (genres/shooter/map_pack_slot.hpp), when nothing the
// server mounted holds the map: a zip pack is listed last under its alias in the game folder's
// top (q3_packs.hpp), wanted, so a client that lacks it fetches it and mounts it as its own; our
// client is told its path too (`sv_mapPack`) and keeps it beside the map. A pack of another kind
// is no pack to a client of this game, and is not told.
void tell_map_pack(Game& g, ge::gen3::PackList& list, const std::string& map) {
  list.map_pack.clear();
  std::string file = "maps/" + map + ".bsp";
  for (char& c : file) c = char(std::tolower(uint8_t(c)));
  if (ge::vfs::find(g.files.vfs, file) != nullptr) return;
  const gc::content::MapPackOpen open = gc::content::open_map_pack_of(g.files);
  if (open.map != file || open.name.empty()) return;
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes = gc::content::find_file(g.files, open.name, store);
  const std::string folder = g.mod.empty() ? std::string(g.content->base_dir) : g.mod;
  ge::gen3::Pack pack;
  if (!q3_pack_of_zip(ge::gen3::map_pack_alias(folder, map), bytes, pack)) return;
  pack.wanted = true;
  const std::string alias = pack.name + ".pk3";
  auto kept = std::find_if(g.map_packs.begin(), g.map_packs.end(),
                           [&](const auto& p) { return p.first == alias; });
  if (kept == g.map_packs.end())
    g.map_packs.emplace_back(alias, std::vector<uint8_t>(bytes.begin(), bytes.end()));
  else if (!std::equal(bytes.begin(), bytes.end(), kept->second.begin(), kept->second.end()))
    kept->second.assign(bytes.begin(), bytes.end());
  list.map_pack = open.name;
  list.packs.push_back(std::move(pack));
}

// `fresh` served to whoever is in; the level before it is let go once the match has left it.
// The packs clients are told for the level on `map`, and whether they must prove them.
void tell_packs(Game& g, const std::string& map) {
  ge::gen3::PackList& list = g.serve.host.end.packs;
  list.packs = q3_packs_mounted(g.files.vfs);
  q3_packs_want_read(list.packs, g.files.vfs, map, g.read, g.content->base_dir);
  list.sends = g.sends;
  list.pure = g.pure && ge::gen3::packs_checkable(list.packs);
  if (g.pure && !list.pure && !g.pure_said) {
    g.pure_said = true;
    g.said.emplace_back(
        "No pk3 under the game folder holds the game's two programs (vm/cgame.qvm and "
        "vm/ui.qvm), so clients' files are not checked. Set sv_pure 0 to say so yourself.");
  }
  tell_map_pack(g, list, map);
  list.map_repo = g.repo_told;
  if (!g.serve.host.end.pack_bytes) {
    Game* game = &g;
    g.serve.host.end.pack_bytes = [game](std::string_view name) -> std::span<const uint8_t> {
      for (const auto& [alias, bytes] : game->map_packs)
        if (ge::vfs::same_name(alias, name)) return bytes;
      return ge::gen3::pack_file(game->files.vfs, name);
    };
  }
}

bool serve_level(Game& g, std::unique_ptr<Q3ServeLevel> fresh) {
  g.cvars.apply_latched();
  g.serve.host.end.game_folder = g.mod;
  sv::q3_read_item_settings(g.cvars, g.serve.game->set);
  if (!g.serve.game->module)
    sv::q3_read_physics(g.cvars, g.serve.game->set);  // a mod moves its own
  g.serve.game->set.keeps_log = !g.log.name.empty();  // the file is opened as the match logs
  g.read.clear();  // the level's packs are those it reads from here on
  tell_packs(g, fresh->name);
  g.serve.config.frame_ms = std::clamp(1000 / std::max(g.fps, 1), 8, 100);
  const bool started = q3_serve_start(g.serve, *fresh);
  if (!g.read.empty()) {  // what the rules read as the level began: told with the level
    tell_packs(g, fresh->name);
    q3_serve_settings_told(g.serve);
  }
  g.level = std::move(fresh);
  told_state(g);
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
  if (!g.rotation.empty()) {
    const std::string name = g.rotation[g.rotation_at % g.rotation.size()];
    g.rotation_at++;
    const auto change = [name](Game& in) {
      if (!change_map(in, name)) same_map(in);
    };
    if (repo_waits(g, name, change)) return;  // the change waits on its map
    if (change_map(g, name)) return;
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

void set_or_say(Game& g, const con::Cvar& setting, const std::vector<std::string>& words,
                size_t value_at) {
  if (words.size() <= value_at) {
    g.said.push_back(setting.name + " is \"" + setting.value + "\"");
    return;
  }
  const std::string name = setting.name;
  g.cvars.set(name, words[value_at], con::Source::local);
  if (const con::Cvar* now = g.cvars.find(name); now != nullptr && now->has_latched)
    g.said.push_back(name + " will be \"" + now->latched + "\" from the next map on.");
}

// THE SERVER EMPTIED: every client let go with `told` as the last word. A server of ours always
// holds a map, so it stays up on this one for whoever comes next.
void empty_server(Game& g, const std::string& told) {
  Q3ServerEnd& end = g.serve.host.end;
  for (size_t n = 0; n < end.slots.size(); n++)
    if (end.slots[n].state >= Q3SlotState::connected) q3_server_drop(end, int(n), told);
  g.said.push_back("Everyone was let go: " + told);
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
  const bool single = ge::gen3::same_word(word, "spmap") || ge::gen3::same_word(word, "spdevmap");
  if (single || ge::gen3::same_word(word, "map") || ge::gen3::same_word(word, "devmap")) {
    if (words.size() < 2) {
      g.said.push_back("The map is " + g.level->name + ". Name another after the word.");
      return true;
    }
    if (g.closing && ge::gen3::same_word(words[1], g.level->name))
      return true;  // the same: no reload
    // Classic remix's part of the line says whose maps there are, so it is set before the map is
    // looked for.
    for (size_t i = 2; i + 1 < words.size(); i += 2)
      if (words[i].starts_with("cr_") || words[i].starts_with("fs_basedir_"))
        g.cvars.set(words[i], words[i + 1], con::Source::local, true);
    // A map the server lacks: fetched from its map repositories first, the line run again then.
    if (repo_waits(g, words[1], [again = std::string(line)](Game& in) { run_own(in, again); }))
      return true;
    // `cheats 1` among the settings after the map's name asks for `devmap`.
    bool dev = ge::gen3::same_word(word, "devmap");
    for (size_t i = 2; i + 1 < words.size() && !single; i += 2)
      dev = dev || (ge::gen3::same_word(words[i], "cheats") && words[i + 1] == "1");
    // Settings after the map's name, each with its value, are the match's and are set before it
    // starts: a launcher's one line, read whole however the lines before it reach the rules.
    for (size_t i = 2; i + 1 < words.size(); i += 2)
      if (!ge::gen3::same_word(words[i], "cheats"))
        g.cvars.set(words[i], words[i + 1], con::Source::local, true);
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
    if (change_map(g, words[1]) && g.serve.game != nullptr) {
      // Told with the level's settings; the console's own sv_cheats holds on every map.
      g.serve.game->set.cheats = dev || (g.told.cheats != 0 && !single);
      g.map_start_due = !single;  // a ladder's arena seats its own bots
    }
    return true;
  }
  if (ge::gen3::same_word(word, "heartbeat")) {
    g.beat_asked = true;
    return true;
  }
  if (ge::gen3::same_word(
          word,
          "say")) {  // a chat line to everyone from the console; none said, none sent
    if (words.size() > 1)
      q3_server_command(g.serve.host.end, -1, "chat \"console: " + rest_of(words, 1) + "\n\"");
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
  if (ge::gen3::same_word(word, "killserver")) {
    empty_server(g, "killserver");
    g.cvars.set("ui_singleplayeractive", "0", con::Source::code);  // the server is shut down
    return true;
  }
  const bool whole_info =
      ge::gen3::same_word(word, "systeminfo") || ge::gen3::same_word(word, "serverinfo");
  if (whole_info || ge::gen3::same_word(word, "dumpuser")) {
    // An info string a key a line: the level's server or system settings, or one player's own.
    const Q3ServerEnd& end = g.serve.host.end;
    std::string_view info;
    if (whole_info) {
      const bool system = ge::gen3::same_word(word, "systeminfo");
      info = end.game.strings[size_t(system ? kQ3CsSystemInfo : kQ3CsServerInfo)];
      g.said.push_back(system ? "System info settings:" : "Server info settings:");
    } else if (words.size() < 2) {
      g.said.push_back("dumpuser shows what a player told the server. Name the player.");
      return true;
    } else {
      const std::string wanted = ge::gen3::clean_text(rest_of(words, 1));
      for (const Q3ServerSlot& slot : end.slots)
        if (slot.state >= Q3SlotState::connected &&
            ge::gen3::same_word(ge::gen3::clean_text(slot.name), wanted))
          info = slot.info;
      if (info.empty()) {
        g.said.push_back("No player here is named " + wanted + ".");
        return true;
      }
      g.said.push_back("userinfo");
      g.said.push_back("--------");
    }
    for (size_t at = 0; at < info.size();) {
      const size_t key = at + 1;
      const size_t mid = std::min(info.find('\\', key), info.size());
      const size_t stop = std::min(info.find('\\', mid + 1), info.size());
      std::string row(info.substr(key, mid - key));
      row.resize(std::max<size_t>(row.size() + 1, 20), ' ');
      g.said.push_back(row + std::string(info.substr(std::min(mid + 1, info.size()),
                                                     stop - std::min(mid + 1, stop))));
      at = stop;
    }
    return true;
  }
  if (ge::gen3::same_word(word, "kick")) {  // by name, as a vote asks it; `all` empties the server
    if (words.size() < 2) {
      g.said.push_back("kick drops a player by name; clientkick drops one by slot number.");
      return true;
    }
    Q3ServerEnd& end = g.serve.host.end;
    const bool all = ge::gen3::same_word(words[1], "all");
    const std::string wanted = ge::gen3::clean_text(rest_of(words, 1));
    int dropped = 0;
    for (size_t n = 0; n < end.slots.size(); n++) {
      const Q3ServerSlot& slot = end.slots[n];
      if (slot.state < Q3SlotState::connected) continue;
      if (!all && !ge::gen3::same_word(ge::gen3::clean_text(slot.name), wanted)) continue;
      if (host_player(slot, all, g)) {
        dropped++;
        continue;
      }
      q3_server_drop(end, int(n), "was kicked");
      dropped++;
    }
    const bool all_bots = ge::gen3::same_word(words[1], "allbots");
    for (int n = 0; n < 64; n++) {
      if (!bot_in(g, n)) continue;
      const std::string held = ge::gen3::info_get(g.serve.game->user_info[n], "name");
      if (!all && !all_bots && !ge::gen3::same_word(ge::gen3::clean_text(held), wanted)) continue;
      drop_bot(g, n);
      dropped++;
    }
    if (dropped == 0 && !all && !all_bots)
      g.said.push_back("No player here is named " + wanted + ".");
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
    bool waits = false;
    for (const char* name : {"sv_maxclients", "g_gametype"})
      if (const con::Cvar* held = g.cvars.find(name); held != nullptr) waits |= held->has_latched;
    if (!waits) return false;
    g.said.push_back("A setting that waits for a map was changed: the map starts again.");
    same_map(g);
    return true;
  }
  if (ge::gen3::same_word(word, "clientkick") && words.size() > 1) {
    const int n = int(ge::gen3::read_int(words[1]));
    Q3ServerEnd& end = g.serve.host.end;
    const bool client = n >= 0 && size_t(n) < end.slots.size() &&
                        end.slots[size_t(n)].state >= Q3SlotState::connected;
    if (client && host_player(end.slots[size_t(n)], false, g)) return true;
    if (client)
      q3_server_drop(end, n, "was kicked");
    else if (!drop_bot(g, n))  // else a bot of the server's own or the mod's
      g.said.push_back("No client sits in slot " + words[1] + ".");
    return true;
  }
  const bool sets = ge::gen3::same_word(word, "set") || ge::gen3::same_word(word, "seta") ||
                    ge::gen3::same_word(word, "sets");
  if (sets && words.size() > 1) {
    const con::Cvar* setting = g.cvars.find(words[1]);
    if (words.size() > 2 && (setting == nullptr || words.size() > 3)) {
      // A setting of the config's own is made here, and a value of several words is one line: a
      // rotation keeps its lines in them (`set nextmap vstr d2`).
      std::string value = words[2];
      for (size_t i = 3; i < words.size(); ++i) value += " " + words[i];
      g.cvars.set(words[1], value, con::Source::local, true);
      return true;
    }
    if (setting == nullptr) return false;
    set_or_say(g, *setting, words, 2);
    return true;
  }
  if (const con::Cvar* setting = g.cvars.find(word); setting != nullptr) {
    set_or_say(g, *setting, words, 1);
    return true;
  }
  return false;
}

}  // namespace detail::q3_dedicated

}  // namespace shooters_edge::net
