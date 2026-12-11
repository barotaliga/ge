// ge:summary Quake III Arena's dedicated server: the served match as the server core's game
// ge:keywords q3 dedicated server-game map-change nextmap maprotation clientkick settings status
// ge:keywords devmap spmap spdevmap sv_cheats kick sv_lanforcerate say path fdir whereis
// ge:keywords vminfo vmprofile sv_mapstart map-start-lines
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_dedicated_test.cpp
#include "shooters_edge/q3/net/q3_dedicated.hpp"
#include "shooters_edge/q3/net/q3_pov_record.hpp"
#include "shooters_edge/q3/net/q3_serve_tv.hpp"

#include <algorithm>
#include <bit>
#include <cstring>
#include <ctime>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "console/cvar.hpp"
#include "net/address.hpp"
#include "net/transport.hpp"
#include "net/tunnel.hpp"
#include "net/udp_socket.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/fs_words.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/hot_append.hpp"
#include "shooters_edge/net/native.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/q3/net/q3_serve.hpp"
#include "shooters_edge/q3/net/q3_serve_bots.hpp"
#include "shooters_edge/q3/net/q3_serve_level.hpp"
#include "shooters_edge/q3/server/q3_lines.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_oob.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"
#include "shooters_edge/q3/server/q3_vm_words.hpp"
#include "shooters_edge/server/game_module.hpp"
#include "shooters_edge/server/md4.hpp"

namespace shooters_edge::net {
namespace {

namespace gc = ge::classic;
namespace gs = ge::server;
namespace con = ge::console;
namespace sv = shooters_edge::server;

constexpr int64_t kPassUs = 5000;  // the core's frame: how often the port is read
bool ship_masters = false;         // q3_ship_masters: sv_master1..3 default to the community's
constexpr const char* kFirstMap = "q3dm1";

// What the core registers for this game: who may join. The rules' own settings are the game's
// (`Game::cvars`), set through its console.
constexpr gs::GameRule kRules[] = {
    {"sv_protocol", kProtocolHelp, "hybrid", kProtocolValues},
    shooters_edge::client::kHotRules[0],
    {"sv_packrules", sv::kPackRulesHelp, "0", sv::kPackRulesValues, false},
};

// The match log kept as a file (g_log under the base folder; "" keeps none), each write pushed
// to the disk at once when g_logsync is on.
struct MatchLog {
  std::string name = "games.log";
  std::string folder;  // where it is written: the root's base folder
  std::string open;    // the path `file` is open on
  std::ofstream file;
  const sv::Q3Game* of = nullptr;  // the match `at` counts in
  size_t at = 0;                   // how much of its log is written
  bool sync = false;
};

struct Game {
  con::Cvars cvars{true};
  gc::content::SearchPath files;
  const gc::content::Profile* content = nullptr;
  Q3Serve serve;
  Q3ServeConfig config;
  std::unique_ptr<Q3ServeLevel> level;
  ge::net::Transport idle;  // an offline game's port: nothing comes, nothing leaves
  bool open = false;
  int32_t fps = 20;
  std::vector<std::string> rotation;  // sv_maprotation's maps, after the first
  size_t rotation_at = 0;
  std::string first_map;
  std::vector<std::string> said;          // the console's lines the core has not printed yet
  std::string fault_told;                 // the rules' fault the core was told of
  std::string masters[5];                 // sv_master1..5: "host[:port]" each, "" none
  std::string masters_read;               // the five as last resolved
  std::vector<std::string> master_names;  // each resolved one's name, beside `beats.masters`
  Q3Beats beats;
  int32_t max_rate = 0;     // sv_maxrate
  bool pure = true;         // sv_pure, from the next map
  bool listed = true;       // sv_public: the masters told it is up
  bool sends = false;       // sv_allowdownload
  bool lan_unpaced = true;  // sv_lanforcerate
  bool flood_protect = true;
  // sv_minping, sv_maxping (ms); sv_timeout, sv_zombietime, sv_reconnectlimit (s); sv_floodprotect
  int32_t min_ping = 0, max_ping = 0, timeout_s = 200, zombie_s = 2, reconnect_s = 3;
  bool beat_asked = false;     // `heartbeat`: the masters told at the next pass
  bool kill = false;           // sv_killserver: everyone is let go at the next pass
  bool single_player = false;  // ui_singlePlayerActive: no challenge and no info ask answered
  // sv_mapstart: the lines run once a match a `map` line (or the server's start) began is up, the
  // bots a hosting page seats by name; due from that line until the level's first pass.
  std::string map_start;
  bool map_start_due = false;
  bool show_packets = false, show_drop = false;  // showpackets, showdrop
  int32_t pad_packets = 0;                       // sv_padpackets
  bool pure_said = false;  // the console was told why the packs are not checked
  bool closing = false;    // the line a match's end runs is being run: a map it names is the next
  int32_t reserved = 0;    // sv_privateclients
  std::string reserved_password;  // sv_privatepassword
  std::string keywords;           // sv_keywords
  std::string mod;                // the mod folder ("" the base game alone)
  int64_t clock_us = 0;           // an offline game's
  uint64_t maps_served = 0;
  // The broadcast (q3_serve_tv.hpp): written through the core's hooks, which hold the game
  // const, so it is reached by pointers (`serve_ptr` is `&serve`).
  std::unique_ptr<Q3ServeTv> tv = std::make_unique<Q3ServeTv>();
  Q3Serve* serve_ptr = &serve;
  bool reported = false;  // this match's report was handed to the core
  MatchLog log;
  // The server's own bots (q3_serve_bots.hpp), on the server's own rules only: a mod's compiled
  // rules seat theirs themselves.
  Q3ServeBots bots;
  bool own_bots = false;
  Q3PovRecorder pov;              // sv_demo_pov: every player's own recording (q3_pov_record.hpp)
  std::vector<std::string> read;  // the files the rules read since the level began (its packs)
};

// The game's files as the rules and their bots read them, each name read kept for the level's
// packs (`tell_packs`).
std::function<bool(std::string_view, std::string&)> recorded_reader(Game& g) {
  return [&g, files = gc::content::file_reader(g.files)](std::string_view name, std::string& out) {
    if (!files(name, out)) return false;
    if (std::find(g.read.begin(), g.read.end(), name) == g.read.end()) g.read.emplace_back(name);
    return true;
  };
}

Game& of(void* g) { return *static_cast<Game*>(g); }
const Game& of(const void* g) { return *static_cast<const Game*>(g); }

// Whether slot `n` holds a bot: one of the server's own, or one a mod's own rules seated.
bool bot_in(const Game& g, int n) {
  if (n < 0 || n >= 64) return false;
  if (g.own_bots) return size_t(n) < g.bots.seats.bots.size() && g.bots.seats.bots[size_t(n)];
  return g.serve.game && g.serve.game->module && ((g.serve.host.end.bots >> n) & 1U) != 0;
}

// Bot `n` let go: the server's own through its seats, a mod's through the mod's rules.
bool drop_bot(Game& g, int n) {
  if (!bot_in(g, n)) return false;
  if (g.own_bots) return q3_serve_bots_drop(g.bots, g.serve, n);
  sv::q3_mod_drop_bot(*g.serve.game, n, "was kicked");
  return true;
}

void say_lines(Game& g, std::string_view text) {
  for (size_t at = 0; at < text.size();) {
    const size_t stop = std::min(text.find('\n', at), text.size());
    if (stop > at) g.said.emplace_back(text.substr(at, stop - at));
    at = stop + 1;
  }
}

// The map `name` read out of the packs; null with why, in a player's words.
std::unique_ptr<Q3ServeLevel> read_map(const Game& g, const std::string& name, std::string& why) {
  std::vector<uint8_t> store;
  const bool plain = !name.empty() && name.find_first_of("/\\.") == std::string::npos;
  const std::span<const uint8_t> bytes =
      plain ? gc::content::find_file(g.files, "maps/" + name + ".bsp", store)
            : std::span<const uint8_t>();
  if (bytes.empty()) {
    why = "There is no map \"" + name + "\" in the game's packs.";
    return nullptr;
  }
  auto level = std::make_unique<Q3ServeLevel>();
  if (!q3_serve_read_level(bytes, name, *level, why)) return nullptr;
  level->file_checksum = int32_t(shooters_edge::server::md4_word(bytes));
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

// `fresh` served to whoever is in; the level before it is let go once the match has left it.
// The packs clients are told for the level on `map`, and whether they must prove them.
void tell_packs(Game& g, const std::string& map) {
  Q3PackList& list = g.serve.host.end.packs;
  list.packs = q3_packs_mounted(g.files.vfs);
  q3_packs_want_read(list.packs, g.files.vfs, map, g.read, g.content->base_dir);
  list.sends = g.sends;
  list.pure = g.pure && q3_packs_checkable(list.packs);
  if (g.pure && !list.pure && !g.pure_said) {
    g.pure_said = true;
    g.said.emplace_back(
        "No pk3 under the game folder holds the game's two programs (vm/cgame.qvm and "
        "vm/ui.qvm), so clients' files are not checked. Set sv_pure 0 to say so yourself.");
  }
  if (!g.serve.host.end.pack_bytes) {
    const gc::content::SearchPath* files = &g.files;
    g.serve.host.end.pack_bytes = [files](std::string_view name) {
      return q3_pack_file(files->vfs, name);
    };
  }
}

bool serve_level(Game& g, std::unique_ptr<Q3ServeLevel> fresh) {
  g.cvars.apply_latched();
  g.serve.host.end.game_folder = g.mod;
  sv::q3_read_item_settings(g.cvars, g.serve.game->set);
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

bool run_own(Game& g, std::string_view line);

// A setting's text for `vstr` ("" when there is none by the name).
std::string text_of(const Game& g, std::string_view name) {
  const con::Cvar* held = g.cvars.find(name);
  return held != nullptr ? held->value : std::string();
}

// A match ended: the rotation's next map, else whatever the rules' `nextmap` line comes to (a
// map named, a config's chain of its own settings run by `vstr`, q3_lines.hpp), else this one.
void next_map(Game& g) {
  if (!g.rotation.empty()) {
    const std::string name = g.rotation[g.rotation_at % g.rotation.size()];
    g.rotation_at++;
    if (change_map(g, name)) return;
  } else {
    const uint64_t before = g.maps_served;
    g.closing = true;
    const std::string line = g.serve.game->set.next_map;  // a command of it may set it anew
    const bool ended = sv::q3_run_line(
        line, [&g](std::string_view name) { return text_of(g, name); },
        [&g](std::string_view one) { run_own(g, one); });
    g.closing = false;
    if (!ended) g.said.push_back("nextmap runs itself without end. The rest of it was dropped.");
    if (g.maps_served != before) return;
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

constexpr int32_t kClockEndMs = 0x70000000;  // about 21 days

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
  q3_words(line, words);
  if (words.empty()) return true;
  const std::string& word = words[0];
  const bool single = q3_same_word(word, "spmap") || q3_same_word(word, "spdevmap");
  if (single || q3_same_word(word, "map") || q3_same_word(word, "devmap")) {
    if (words.size() < 2) {
      g.said.push_back("The map is " + g.level->name + ". Name another after the word.");
      return true;
    }
    if (g.closing && q3_same_word(words[1], g.level->name)) return true;  // the same: no reload
    // Settings after the map's name, each with its value, are the match's and are set before it
    // starts: a launcher's one line, read whole however the lines before it reach the rules.
    for (size_t i = 2; i + 1 < words.size(); i += 2)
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
    if (change_map(g, words[1]) && g.serve.game != nullptr) {
      g.serve.game->set.cheats = q3_same_word(word, "devmap");  // told with the level's settings
      g.map_start_due = !single;  // a ladder's arena seats its own bots
    }
    return true;
  }
  if (q3_same_word(word, "heartbeat")) {
    g.beat_asked = true;
    return true;
  }
  if (q3_same_word(word,
                   "say")) {  // a chat line to everyone from the console; none said, none sent
    if (words.size() > 1)
      q3_server_command(g.serve.host.end, -1, "chat \"console: " + rest_of(words, 1) + "\n\"");
    return true;
  }
  if (q3_same_word(word, "path")) {  // the search path, the source searched first at the top
    say_lines(g, gc::content::search_path_text(g.files));
    return true;
  }
  if (q3_same_word(word, "dir") || q3_same_word(word, "fdir") || q3_same_word(word, "whereis")) {
    std::vector<std::string> asked = words;  // the words answer in any case
    for (char& c : asked[0]) c = char(c | 0x20);
    std::string out;
    gc::content::fs_command(g.files, asked, out);
    say_lines(g, out);
    return true;
  }
  if (q3_same_word(word, "vminfo") || q3_same_word(word, "vmprofile")) {  // q3_vm_words.hpp
    sv::Q3ModuleCore* module = g.serve.game ? sv::q3_mod_core(*g.serve.game) : nullptr;
    for (std::string& row : q3_same_word(word, "vminfo") ? sv::q3_vm_info("qagame", module)
                                                         : sv::q3_vm_profile("qagame", module))
      g.said.push_back(std::move(row));
    return true;
  }
  if (q3_same_word(word, "killserver")) {
    empty_server(g, "killserver");
    g.cvars.set("ui_singleplayeractive", "0", con::Source::code);  // the server is shut down
    return true;
  }
  const bool whole_info = q3_same_word(word, "systeminfo") || q3_same_word(word, "serverinfo");
  if (whole_info || q3_same_word(word, "dumpuser")) {
    // An info string a key a line: the level's server or system settings, or one player's own.
    const Q3ServerEnd& end = g.serve.host.end;
    std::string_view info;
    if (whole_info) {
      const bool system = q3_same_word(word, "systeminfo");
      info = end.game.strings[size_t(system ? kQ3CsSystemInfo : kQ3CsServerInfo)];
      g.said.push_back(system ? "System info settings:" : "Server info settings:");
    } else if (words.size() < 2) {
      g.said.push_back("dumpuser shows what a player told the server. Name the player.");
      return true;
    } else {
      const std::string wanted = sv::q3_clean_text(rest_of(words, 1));
      for (const Q3ServerSlot& slot : end.slots)
        if (slot.state >= Q3SlotState::connected &&
            q3_same_word(sv::q3_clean_text(slot.name), wanted))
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
  if (q3_same_word(word, "kick")) {  // by name, as a vote asks it; `all` empties the server
    if (words.size() < 2) {
      g.said.push_back("kick drops a player by name; clientkick drops one by slot number.");
      return true;
    }
    Q3ServerEnd& end = g.serve.host.end;
    const bool all = q3_same_word(words[1], "all");
    const std::string wanted = sv::q3_clean_text(rest_of(words, 1));
    int dropped = 0;
    for (size_t n = 0; n < end.slots.size(); n++) {
      const Q3ServerSlot& slot = end.slots[n];
      if (slot.state < Q3SlotState::connected) continue;
      if (!all && !q3_same_word(sv::q3_clean_text(slot.name), wanted)) continue;
      q3_server_drop(end, int(n), "was kicked");
      dropped++;
    }
    const bool all_bots = q3_same_word(words[1], "allbots");
    for (int n = 0; n < 64; n++) {
      if (!bot_in(g, n)) continue;
      const std::string held = sv::q3_info_get(g.serve.game->user_info[n], "name");
      if (!all && !all_bots && !q3_same_word(sv::q3_clean_text(held), wanted)) continue;
      drop_bot(g, n);
      dropped++;
    }
    if (dropped == 0 && !all && !all_bots)
      g.said.push_back("No player here is named " + wanted + ".");
    return true;
  }
  if (g.own_bots && q3_same_word(word, "addbot")) {
    // No name: a bot of the list no one plays yet, at the skill a bot is given when none is
    // named (a skill alone picks one: q3/bots/q3_module.cpp).
    std::string why;
    if (!q3_serve_bots_add(g.bots, g.serve, words.size() < 2 ? "4" : rest_of(words, 1), why))
      g.said.push_back(why);
    return true;
  }
  if (g.own_bots && q3_same_word(word, "botlist")) {
    for (std::string& row : q3_serve_bots_list(g.bots)) g.said.push_back(std::move(row));
    return true;
  }
  if (q3_same_word(word, "map_restart")) {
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
  if (q3_same_word(word, "clientkick") && words.size() > 1) {
    const int n = int(sv::q3_read_int(words[1]));
    Q3ServerEnd& end = g.serve.host.end;
    const bool client = n >= 0 && size_t(n) < end.slots.size() &&
                        end.slots[size_t(n)].state >= Q3SlotState::connected;
    if (client)
      q3_server_drop(end, n, "was kicked");
    else if (!drop_bot(g, n))  // else a bot of the server's own or the mod's
      g.said.push_back("No client sits in slot " + words[1] + ".");
    return true;
  }
  const bool sets =
      q3_same_word(word, "set") || q3_same_word(word, "seta") || q3_same_word(word, "sets");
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

// A line as the console runs one (q3_lines.hpp): each command the server's own to run is run,
// each other one goes to `other`. The line a match's end runs is the next map's.
template <class Other>
void run_line(Game& g, std::string_view line, Other&& other) {
  std::vector<std::string> words;
  q3_words(line, words);
  if (words.size() == 2 && q3_same_word(words[0], "vstr") && q3_same_word(words[1], "nextmap")) {
    next_map(g);
    return;
  }
  const bool ended = sv::q3_run_line(
      line, [&g](std::string_view name) { return text_of(g, name); },
      [&](std::string_view one) {
        if (!run_own(g, one)) other(one);
      });
  if (!ended)
    g.said.push_back("The line \"" + std::string(line) +
                     "\" runs itself without end. What was left of it was dropped.");
}

// What the served match left for its owner since the last look.
void drain(Game& g) {
  // A line run may ask for more (a map's start runs frames); each is taken once.
  for (int rounds = 0; rounds < 4 && !g.serve.asked.empty(); rounds++) {
    const std::vector<std::string> asked = std::move(g.serve.asked);
    g.serve.asked.clear();
    for (const std::string& lines : asked)  // a vote's line may hold several
      run_line(g, lines, [&g](std::string_view one) {
        if (q3_serve_rules_take(g.serve, one)) return;
        g.said.push_back("The rules asked for \"" + std::string(one) +
                         "\", which this server does not run.");
      });
  }
  say_lines(g, g.serve.printed);
  g.serve.printed.clear();
  q3_serve_settings_told(g.serve);
}

int seats_taken(const Game& g) {
  int n = 0;
  for (const Q3ServerSlot& slot : g.serve.host.end.slots)
    n += slot.state >= Q3SlotState::connected ? 1 : 0;
  return n;
}

// The masters named now, resolved when the names moved; then a heartbeat to each when one is due.
void beat(Game& g, int64_t now_us, bool force) {
  std::string named;
  for (const std::string& m : g.masters) named += m + "\n";
  if (named != g.masters_read) {
    g.masters_read = named;
    g.beats.masters.clear();
    g.master_names.clear();
    g.beats.next_ms = 0;
    for (const std::string& m : g.masters) {
      if (m.empty()) continue;
      ge::net::Address to;
      std::string why;
      g.said.push_back("Looking up the master " + m + ".");
      if (ge::net::parse_address(m, to) || ge::net::resolve_ipv4(m, kQ3MasterPort, to, &why)) {
        g.beats.masters.push_back(to);
        g.master_names.push_back(m);
        g.said.push_back("The master " + m + " is at " + ge::net::to_string(to) + ".");
      } else {
        g.said.push_back("The master " + m + " was not found.");
      }
    }
  }
  if (g.serve.host.socket == &g.idle || !g.listed) return;
  const std::string_view text = q3_heartbeat_text();
  const std::vector<uint8_t> packet = q3_oob_text(text);
  for (const ge::net::Address& to : q3_beats_due(g.beats, now_us / 1000, seats_taken(g),
                                                 g.config.host.server.max_clients, force)) {
    for (size_t i = 0; i < g.beats.masters.size(); i++)
      if (g.beats.masters[i] == to)
        g.said.push_back("Telling the master " + g.master_names[i] + " this server is up.");
    ge::net::transport_send(*g.serve.host.socket, to, packet.data(), packet.size(), now_us);
  }
}

bool console_line(void* game, const std::string& line);

// The server end's lines for this console; then the remote console's lines that passed the
// password: each run as the server's console runs one, what it printed sent back to its sender.
void run_rcons(Game& g) {
  Q3ServerEnd& end = g.serve.host.end;
  for (std::string& note : std::exchange(end.rcon_notes, {})) g.said.push_back(std::move(note));
  for (std::string& note : std::exchange(end.notes, {})) g.said.push_back(std::move(note));
  for (const Q3RconAsk& ask : std::exchange(end.rcon_asked, {})) {
    const size_t before = g.said.size();
    std::vector<std::string> words;
    q3_words(ask.line, words);
    if (!words.empty() && !console_line(&g, ask.line) && g.said.size() == before)
      g.said.push_back("Unknown command \"" + words[0] + "\"");
    std::string answer;
    for (size_t i = before; i < g.said.size(); i++) answer += g.said[i] + "\n";
    q3_server_rcon_answer(end, ask.from, answer);
  }
}

// THE MATCH LOG ON DISK: whatever the rules logged since the last pass is added to the file's
// end, so a file kept across matches holds them one after another. A file that cannot be opened
// is said once and asked for again only under another name.
void keep_log(Game& g) {
  MatchLog& log = g.log;
  const sv::Q3Game& game = *g.serve.game;
  if (log.of != &game || game.log.size() < log.at) {
    log.of = &game;
    log.at = 0;
  }
  const std::string path = log.name.empty() ? std::string() : log.folder + "/" + log.name;
  if (path != log.open) {
    if (log.file.is_open()) log.file.close();
    log.file.clear();
    log.open = path;
    if (!path.empty()) {
      log.file.open(path, std::ios::app | std::ios::binary);
      if (!log.file) g.said.push_back("The match log " + path + " could not be opened.");
    }
  }
  const std::string_view fresh = std::string_view(game.log).substr(log.at);
  log.at = game.log.size();
  if (fresh.empty() || !log.file.is_open()) return;
  log.file.write(fresh.data(), std::streamsize(fresh.size()));
  if (log.sync) log.file.flush();
}

void pass(Game& g, int64_t now_us) {
  Q3ServerConfig& told = g.serve.host.end.config;  // the settings the end reads as they stand
  told.max_rate = g.max_rate;
  told.lan_force_rate = g.lan_unpaced;
  told.min_ping = g.min_ping;
  told.max_ping = g.max_ping;
  // Standing under a window's menu, nobody's silence counts against them (q3_serve.hpp).
  told.timeout_ms = g.serve.paused ? std::numeric_limits<int32_t>::max() : g.timeout_s * 1000;
  told.zombie_ms = g.zombie_s * 1000;
  told.reconnect_ms = g.reconnect_s * 1000;
  told.flood_protect = g.flood_protect;
  told.private_clients = std::min(g.reserved, told.max_clients);
  told.private_password = g.reserved_password;
  told.show_packets = g.show_packets;
  told.show_drop = g.show_drop;
  told.single_player_active = g.single_player;
  g.serve.config.keywords = g.keywords;
  g.serve.host.end.game_folder = g.mod;
  g.serve.host.end.config.pad_packets = g.pad_packets;
  // The level clock is 32 bits of milliseconds: well before it runs out everyone is let go and
  // the next map starts it from nothing.
  if (g.serve.running && g.serve.time > kClockEndMs) {
    empty_server(g, "Restarting server due to time wrapping");
    g.serve.time = 0;
    next_map(g);
  }
  if (g.kill) {
    empty_server(g, "Server was killed.");
    g.cvars.set("sv_killserver", "0", con::Source::local);
  }
  // Resting or standing under a window's menu, no brain runs either.
  const bool bots_think = g.own_bots && !g.serve.resting && !g.serve.paused;
  g.bots.commands.clear();
  if (bots_think) q3_serve_bots_before(g.bots, g.serve, now_us);
  q3_serve_frame(g.serve, now_us);
  if (bots_think) {
    q3_serve_bots_after(g.bots, g.serve);
    for (std::string& line : std::exchange(g.bots.said, {})) g.said.push_back(std::move(line));
  }
  if (std::exchange(g.map_start_due, false) && g.serve.running && !g.map_start.empty()) {
    const std::string lines = g.map_start;  // a line of it may set it anew
    run_line(g, lines, [&g](std::string_view one) { q3_serve_console(g.serve, std::string(one)); });
  }
  if (g.serve.game) sv::q3_settle_settings(g.cvars, g.serve.game->set);
  if (g.serve.paused != (g.cvars.find("sv_paused")->integer() != 0))
    g.cvars.set("sv_paused", g.serve.paused ? "1" : "0", con::Source::code);
  keep_log(g);
  drain(g);
  run_rcons(g);
  for (std::string& line : std::exchange(g.serve.host.end.channel_notes, {}))
    g.said.push_back(std::move(line));
  beat(g, now_us, std::exchange(g.beat_asked, false));
}

bool open_on(Game& g, ge::net::Transport& port, std::string& error) {
  if (!q3_serve_open(g.serve, port, g.config, error)) {
    error = "Quake III Arena's server did not open on its port: " + error +
            ". Set sv_protocol to classic, native or hybrid.";
    return false;
  }
  g.open = true;
  q3_pov_attach(g.pov, g.serve.host.end);  // sv_demo_pov
  std::unique_ptr<Q3ServeLevel> first = std::move(g.level);
  if (!serve_level(g, std::move(first))) {
    error = "Quake III Arena's rules cannot play the map " + g.level->name + ": " + g.serve.fault +
            ". Name another map in sv_map.";
    return false;
  }
  g.map_start_due = true;
  drain(g);
  return true;
}

void* create(const gs::ServerConfig& c, std::string& error) {
  auto g = std::make_unique<Game>();
  g->content = gc::content::find_profile("q3");
  if (g->content == nullptr) {
    error =
        "this build has no content row for Quake III Arena, so its game folder is unknown; "
        "build it with q3 among its games";
    return nullptr;
  }
  // THE MOD FOLDER: the top of `sv_mod`'s folders is searched over the base game's, and told to
  // browsers (`game`) and to clients (the system info's `fs_game`), who switch to theirs.
  std::string mod =
      c.mod.substr(c.mod.find_last_of(',') == std::string::npos ? 0 : c.mod.find_last_of(',') + 1);
  while (!mod.empty() && mod.front() == ' ') mod.erase(0, 1);
  while (!mod.empty() && mod.back() == ' ') mod.pop_back();
  std::string refused;
  gc::content::game_folder_check(mod, g->content->base_dir, refused);
  if (!refused.empty())
    g->said.push_back("The mod folder's name may hold letters, digits, _ and - only.");
  if (!gc::content::open_game_dir(c.root, mod, g->files, error, *g->content)) return nullptr;
  g->mod = mod;
  // The rules' settings, bound to the match the port will serve.
  g->serve.game = std::make_unique<sv::Q3Game>();
  sv::Q3Settings& set = g->serve.game->set;
  sv::q3_bind_settings(g->cvars, set);
  // A mod folder's own compiled rules play in place of ours, reading its files and writing under
  // its folder (q3/server/q3_mod_host.hpp); the base game's own module is never taken, nor Team
  // Arena's unless `sv_packrules` asks: our rules play its game.
  const auto pack_rules = c.rules.find("sv_packrules");
  const bool team_arena =
      sv::q3_team_arena_folder(mod) && (pack_rules == c.rules.end() || pack_rules->second != "1");
  set.team_arena = team_arena;
  if (team_arena)
    g->said.push_back(
        "Team Arena plays on this server's own rules (sv_packrules 1 plays the pack's own).");
  if (std::vector<uint8_t> rules;
      !team_arena &&
      gc::content::mod_file(g->files, "vm/qagame.qvm", g->content->base_dir, rules)) {
    sv::Q3ModHost host;
    host.cvars = &g->cvars;
    host.read = recorded_reader(*g);
    host.list = [files = &g->files](std::string_view dir, std::string_view ext) {
      std::string folder = std::string(dir);
      while (!folder.empty() && (folder.back() == '/' || folder.back() == '\\')) folder.pop_back();
      std::vector<std::string> names = gc::content::files_in(*files, folder + "/", ext);
      for (std::string& name : names) name.erase(0, folder.size() + 1);
      return names;
    };
    host.folder = c.root + "/" + mod;
    Game* held = g.get();  // its bots sit in slots no client is given
    host.seat_bot = [held]() -> int32_t {
      Q3ServerEnd& end = held->serve.host.end;
      const int most = std::min({held->serve.game->set.max_clients, int(end.slots.size()), 64});
      for (int n = 0; n < most; n++) {
        if (end.slots[size_t(n)].state != Q3SlotState::free || ((end.bots >> n) & 1U) != 0)
          continue;
        end.bots |= uint64_t{1} << n;
        return n;
      }
      return -1;
    };
    host.free_bot = [held](int32_t n) { held->serve.host.end.bots &= ~(uint64_t{1} << n); };
    if (!sv::q3_mod_take(*g->serve.game, rules, std::move(host), error)) {
      error = "the mod's own rules vm/qagame.qvm do not load: " + error;
      return nullptr;
    }
    g->said.push_back("The mod's own rules play.");
  } else {
    q3_serve_bots_open(
        g->bots, g->serve, g->cvars, recorded_reader(*g),
        [files = &g->files](std::string_view dir, std::string_view ext) {
          return gc::content::files_as_listed(*files, dir, ext);
        },
        c.root + "/" + (mod.empty() ? std::string(g->content->base_dir) : mod));
    g->own_bots = true;
  }
  g->cvars.bind({.name = "sv_fps",
                 .fallback = "20",
                 .flags = con::kServer | con::kLatch,
                 .help = "The rules' frames a second, from the next map on.",
                 .min = 10,
                 .max = 125,
                 .values = "20 by default",
                 .related = "sv_maxclients"},
                &g->fps);
  g->log.folder = c.root + "/" + std::string(g->content->base_dir);
  g->pov.files.name_template = c.demo_name_pov;
  g->pov.map_name = [held = g.get()] { return held->serve.map_name; };
  g->pov.unix_time = [] { return static_cast<int64_t>(std::time(nullptr)); };
  g->cvars.bind({.name = "g_log",
                 .fallback = "games.log",
                 .flags = con::kServer,
                 .help = "The file the match log is added to, in the game's base folder: every "
                         "start, join, kill, item, chat line and score with the match clock.",
                 .kind = con::CvarKind::text,
                 .values = "games.log by default; empty: no file",
                 .related = "g_logsync"},
                &g->log.name);
  g->cvars.bind({.name = "g_logsync",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Whether each line of the match log reaches the disk as it is written.",
                 .values = "0: when the system writes it (the default); 1: at once",
                 .related = "g_log"},
                &g->log.sync);
  g->cvars.bind({.name = "sv_pure",
                 .fallback = "1",
                 .flags = con::kServer | con::kLatch,
                 .help = "Whether clients must prove they play out of the server's own pk3 "
                         "files, from the next map on.",
                 .values = "1: checked (the default); 0: any files",
                 .related = "sv_allowdownload"},
                &g->pure);
  g->cvars.bind({.name = "sv_allowdownload",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Whether a client is sent a pk3 the level needs and it lacks. The "
                         "game's own pk3 files are never sent.",
                 .values = "0: not sent (the default); 1: sent",
                 .related = "sv_pure"},
                &g->sends);
  g->cvars.bind({.name = "sv_maxrate",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "The most bytes a second any client is sent, whatever rate it asks for.",
                 .min = 0,
                 .max = 100000,
                 .values = "0: each client's own rate (the default); else a ceiling, 1000 at "
                           "least",
                 .related = "sv_fps"},
                &g->max_rate);
  g->cvars.bind({.name = "sv_lanforcerate",
                 .fallback = "1",
                 .flags = con::kServer,
                 .help = "Sends players on the server's own network every frame, whatever rate "
                         "and snaps they ask for.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: every frame (the default); 0: paced like any other player",
                 .related = "sv_maxrate sv_fps"},
                &g->lan_unpaced);
  g->cvars.bind(
      {.name = "sv_minping",
       .fallback = "0",
       .flags = con::kServer,
       .help = "The least ping a player may join with, by the time the join's first answer took.",
       .min = 0,
       .max = 999,
       .values = "0: no limit (the default); else milliseconds",
       .related = "sv_maxping"},
      &g->min_ping);
  g->cvars.bind(
      {.name = "sv_maxping",
       .fallback = "0",
       .flags = con::kServer,
       .help = "The most ping a player may join with, by the time the join's first answer took.",
       .min = 0,
       .max = 999,
       .values = "0: no limit (the default); else milliseconds",
       .related = "sv_minping"},
      &g->max_ping);
  g->cvars.bind({.name = "sv_timeout",
                 .fallback = "200",
                 .flags = con::kServer,
                 .help = "How long a player may send nothing before the server lets go of them.",
                 .min = 1,
                 .max = 3600,
                 .values = "seconds; 200 by default",
                 .related = "sv_zombietime"},
                &g->timeout_s);
  g->cvars.bind(
      {.name = "sv_zombietime",
       .fallback = "2",
       .flags = con::kServer,
       .help =
           "How long a slot is kept after its player was dropped, so the last word reaches them.",
       .min = 1,
       .max = 60,
       .values = "seconds; 2 by default",
       .related = "sv_timeout"},
      &g->zombie_s);
  g->cvars.bind({.name = "sv_reconnectlimit",
                 .fallback = "3",
                 .flags = con::kServer,
                 .help = "The least time before the same player may connect again.",
                 .min = 0,
                 .max = 60,
                 .values = "seconds; 3 by default",
                 .related = "sv_timeout"},
                &g->reconnect_s);
  g->cvars.bind({.name = "sv_floodprotect",
                 .fallback = "1",
                 .flags = con::kServer,
                 .help = "Holds a player in the match to one command for the game a second.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: held (the default); 0: every command taken at once",
                 .related = "sv_maxrate"},
                &g->flood_protect);
  g->cvars.bind({.name = "sv_privateclients",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "How many of the slots are kept for players who join with "
                         "sv_privatepassword as their password.",
                 .min = 0,
                 .max = 64,
                 .values = "0: none (the default)",
                 .related = "sv_privatepassword sv_maxclients"},
                &g->reserved);
  g->cvars.bind({.name = "sv_privatepassword",
                 .fallback = "",
                 .flags = con::kServer,
                 .help = "The password that seats a player in a slot kept by sv_privateclients.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": nobody is seated there (the default)",
                 .related = "sv_privateclients"},
                &g->reserved_password);
  g->cvars.bind({.name = "sv_keywords",
                 .fallback = "",
                 .flags = con::kServer,
                 .help = "Free words about this server, told to server lists that filter on them.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": none (the default)",
                 .related = "sv_hostname"},
                &g->keywords);
  g->cvars.bind({.name = "sv_killserver",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Set to 1, every player is let go; it then reads 0.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: nothing (the default); 1: empty the server now",
                 .related = "sv_timeout"},
                &g->kill);
  g->cvars.bind({.name = "ui_singleplayeractive",
                 .fallback = "0",
                 .help = "1 while the single-player ladder plays on this server: it answers no "
                         "challenge and no info ask, so it is never found or joined from outside.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: an ordinary server (the default); 1: the ladder's own; killserver "
                           "sets it back to 0",
                 .related = "g_gametype killserver"},
                &g->single_player);
  g->cvars.bind({.name = "sv_mapstart",
                 .fallback = "",
                 .help = "Lines run once a match the map command started is up, as typed at the "
                         "console: the bots a hosting page seats by name, their skill and team.",
                 .kind = con::CvarKind::text,
                 .values = "\"\": nothing (the default); else lines apart by ;",
                 .related = "map addbot"},
                &g->map_start);
  g->cvars.bind({.name = "sv_padpackets",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Adds this many operations that do nothing to every snapshot, to test "
                         "how players' rates hold.",
                 .min = 0,
                 .max = 1000,
                 .values = "0: none (the default)",
                 .related = "sv_maxrate showpackets"},
                &g->pad_packets);
  g->cvars.add({.name = "sv_mapchecksum",
                .fallback = "",
                .flags = con::kServer | con::kReadOnly,
                .help = "The checksum of the map file being served.",
                .kind = con::CvarKind::text,
                .values = "written by the server",
                .related = "sv_pure"});
  g->cvars.add({.name = "sv_running",
                .fallback = "0",
                .flags = con::kServer | con::kReadOnly,
                .help = "1 while a match runs on this server.",
                .kind = con::CvarKind::boolean,
                .values = "written by the server",
                .related = "sv_paused"});
  g->cvars.add({.name = "sv_paused",
                .fallback = "0",
                .flags = con::kServer | con::kReadOnly,
                .help =
                    "1 while the match stands under the menu of the one person in, who plays on "
                    "this machine.",
                .kind = con::CvarKind::boolean,
                .values = "written by the server",
                .related = "sv_running"});
  g->cvars.add({.name = "com_errormessage",
                .fallback = "",
                .flags = con::kServer | con::kReadOnly,
                .help = "The last error that dropped the match's players.",
                .kind = con::CvarKind::text,
                .values = "written by the server",
                .related = "lasterror"});
  g->cvars.bind({.name = "showpackets",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Prints every datagram of a player's channel, in and out, on the console.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: quiet (the default); 1: a line a datagram",
                 .related = "showdrop"},
                &g->show_packets);
  g->cvars.bind({.name = "showdrop",
                 .fallback = "0",
                 .flags = con::kServer,
                 .help = "Prints every datagram a player's channel lost or got out of its order.",
                 .kind = con::CvarKind::boolean,
                 .values = "0: quiet (the default); 1: a line a loss",
                 .related = "showpackets"},
                &g->show_drop);
  g->cvars.bind({.name = "sv_public",
                 .fallback = "1",
                 .flags = con::kServer,
                 .help = "Whether the server tells the masters it is up, so the internet's server "
                         "lists show it; else only this network's lists find it.",
                 .kind = con::CvarKind::boolean,
                 .values = "1: told (the default); 0: this network only",
                 .related = "sv_master1"},
                &g->listed);
  for (size_t i = 0; i < std::size(g->masters); i++) {
    static constexpr const char* kNames[] = {"sv_master1", "sv_master2", "sv_master3", "sv_master4",
                                             "sv_master5"};
    g->cvars.bind(
        {.name = kNames[i],
         .fallback =
             i < std::size(kQ3CommunityMasters) && ship_masters ? kQ3CommunityMasters[i] : "",
         .flags = con::kServer,
         .help = "A master server this server tells it is up, so server lists find it.",
         .kind = con::CvarKind::text,
         .values = "\"\": none (a debug build's default; a release build's first three "
                   "are the community's masters); else a host name or an address, with "
                   "a port when it is not 27950",
         .related = "sv_hostname"},
        &g->masters[i]);
  }
  // A name nobody registered is kept as the config's own: `vstr` runs such a setting's text.
  for (const auto& [name, value] : c.created) g->cvars.set(name, value, con::Source::local, true);
  g->cvars.apply_latched();
  set.dedicated = true;
  if (!c.password.empty()) set.password = c.password;
  g->config.host.server.rcon_password = c.rcon_password;
  g->config.host.server.max_clients = std::clamp(c.maxclients, 1, int(gc::kQ3MaxClients));
  g->config.host.server.seed = c.seed * 2654435761u + 5;
  g->config.host.node_seed = uint64_t(c.seed) + 1;
  if (const auto mode = c.rules.find("sv_protocol"); mode != c.rules.end())
    g->config.host.protocol = mode->second;
  g->config.seed = c.seed;
  g->config.host_name = c.hostname;
  g->config.version = kProgramVersion;
  for (size_t at = 0; at < c.maprotation.size();) {
    const size_t stop = std::min(c.maprotation.find(' ', at), c.maprotation.size());
    if (stop > at) g->rotation.push_back(c.maprotation.substr(at, stop - at));
    at = stop + 1;
  }
  g->first_map = c.map.empty() ? std::string(kFirstMap) : c.map;
  std::string why;
  g->level = read_map(*g, g->first_map, why);
  if (!g->level) {
    error = why + " Name one of the maps under " + c.root + "/" +
            std::string(g->content->base_dir) + " in sv_map.";
    return nullptr;
  }
  if (c.offline && !open_on(*g, g->idle, error)) return nullptr;
  return g.release();
}

void destroy(void* g) { delete static_cast<Game*>(g); }

bool serve(void* game, ge::net::Transport& port, std::string& error) {
  Game& g = of(game);
  if (g.open) return true;
  return open_on(g, port, error);
}

double frame_seconds(const void*) { return double(kPassUs) / 1e6; }

void net_frame(void* game, int64_t now_us) {
  Game& g = of(game);
  if (g.open) pass(g, now_us);
}

void frame(void* game) {
  Game& g = of(game);
  if (!g.open) return;
  g.clock_us += kPassUs;
  pass(g, g.clock_us);
}

// Players and bots: the bots (the server's own and a mod's) sit in slots no client holds.
int seated(const void* game) {
  const Game& g = of(game);
  return seats_taken(g) + std::popcount(g.serve.host.end.bots);
}

// The people: every connected client is one (a bot holds no client's slot).
int people(const void* game) { return seats_taken(of(game)); }

// ONLY BOTS LEFT (the core's `sv_bots_rest`): the match stands until a person connects.
void rest(void* game, bool resting) { of(game).serve.resting = resting; }

// The core's game speed: its `timescale` told to the clients in the system info when it moves.
void speed(void* game, const ge::loop::GameSpeed& now) {
  Q3Serve& serve = of(game).serve;
  if (serve.timescale == now.timescale) return;
  serve.timescale = now.timescale;
  q3_serve_settings_told(serve);
}

// `sv_maxclients` taken at a map change: the end's slots, the rules' count and the server info.
bool set_seats(void* game, int seats, std::string& error) {
  Game& g = of(game);
  if (!q3_server_set_seats(g.serve.host.end, seats, error)) return false;
  g.config.host.server.max_clients = seats;
  g.serve.config.host.server.max_clients = seats;
  if (g.serve.game != nullptr) g.serve.game->set.max_clients = seats;
  g.cvars.set("sv_maxclients", std::to_string(seats), con::Source::code);  // what a mod reads
  q3_serve_settings_told(g.serve);
  return true;
}

uint64_t hash(const void* game) {
  const Game& g = of(game);
  uint64_t h = 1469598103934665603ull;
  const auto fold = [&h](const void* bytes, size_t size) {
    const auto* p = static_cast<const uint8_t*>(bytes);
    for (size_t i = 0; i < size; i++) h = (h ^ p[i]) * 1099511628211ull;
  };
  const Q3Serve& s = g.serve;
  fold(&s.time, sizeof s.time);
  fold(&s.frames, sizeof s.frames);
  fold(&g.maps_served, sizeof g.maps_served);
  if (!s.running) return h;
  for (int n = 0; n < s.game->set.max_clients; n++) {
    const sv::Q3Client& c = s.game->clients[n];
    if (c.pers.connected == sv::Q3Connected::no) continue;
    fold(c.ps.origin, sizeof c.ps.origin);
    fold(c.ps.velocity, sizeof c.ps.velocity);
    fold(c.ps.stats, sizeof c.ps.stats);
    fold(c.ps.persistant, sizeof c.ps.persistant);
  }
  return h;
}

const char* mode_of(int32_t game_type) {
  switch (game_type) {
    case gc::kQ3GameTournament:
      return "duel";
    case gc::kQ3GameTeam:
      return "tdm";
    case gc::kQ3GameCaptureTheFlag:
      return "ctf";
    case gc::kQ3GameOneFlag:
      return "oneflag";
    case gc::kQ3GameObelisk:
      return "overload";
    case gc::kQ3GameHarvester:
      return "harvester";
    default:
      return "ffa";
  }
}

// Every match here is of Quake III: the hub files its recordings under it.
std::string variant(const void*) { return "q3"; }

void fill_status(const void* game, ge::net::Status& st) {
  const Game& g = of(game);
  const Q3Serve& s = g.serve;
  st.map = g.level ? g.level->name : g.first_map;
  st.keys.emplace_back("*game", "q3");
  st.mode = mode_of(s.game->set.game_type);
  st.max_players = g.config.host.server.max_clients;
  st.locked = !s.game->set.password.empty();
  if (!s.running) return;
  const Q3ServerEnd& end = s.host.end;
  for (size_t n = 0; n < end.slots.size() && int(n) < s.game->set.max_clients; n++) {
    const sv::Q3Client& c = s.game->clients[n];
    if (end.slots[n].state < Q3SlotState::connected || c.pers.connected == sv::Q3Connected::no)
      continue;
    ge::net::StatusPlayer p;
    p.name = c.pers.name;
    p.score = c.ps.persistant[gc::kQ3PersScore];
    p.ping_ms = uint16_t(std::clamp(c.ps.ping, 0, 999));
    st.players.push_back(std::move(p));
  }
}

// Warm-up until the rules start the match, the scores once they end it: what the core's features
// act on (sv_autorecord keeps each match from its first frame to its last).
gs::LobbyPhase phase(const void* game) { return q3_serve_phase(of(game).serve); }

// The match's report, once, at the frame its scores come up: everyone who played with their
// score and deaths, the sides' scores in a team game.
bool match_report(void* game, ge::net::MatchReport& out) {
  Game& g = of(game);
  const Q3Serve& s = g.serve;
  const bool over = s.running && s.game->level.intermission_time != 0;
  if (!over) g.reported = false;
  if (!over || g.reported) return false;
  g.reported = true;
  const sv::Q3Game& rules = *s.game;
  const bool teams = rules.set.game_type >= gc::kQ3GameTeam;
  out.mode = mode_of(rules.set.game_type);
  out.map = g.level ? g.level->name : g.first_map;
  out.duration_ms = rules.level.intermission_time - rules.level.start_time;
  if (teams) {
    out.teams.push_back({"red", rules.level.team_scores[gc::kQ3TeamRed], 0});
    out.teams.push_back({"blue", rules.level.team_scores[gc::kQ3TeamBlue], 0});
  }
  for (int n = 0; n < rules.set.max_clients; n++) {
    const sv::Q3Client& c = rules.clients[size_t(n)];
    if (c.pers.connected != sv::Q3Connected::yes || c.sess.team == gc::kQ3TeamSpectator) continue;
    ge::net::ReportPlayer p;
    p.name = c.pers.name;
    if (teams) p.team = c.sess.team == gc::kQ3TeamRed ? "red" : "blue";
    p.score = p.frags = c.ps.persistant[gc::kQ3PersScore];
    p.deaths = c.ps.persistant[gc::kQ3PersKilled];
    p.seconds = (rules.level.intermission_time - c.pers.enter_time) / 1000;
    p.ping_avg = std::clamp(c.ps.ping, 0, 999);
    out.players.push_back(std::move(p));
  }
  return true;
}

std::string status(const void* game) {
  const Q3Serve& s = of(game).serve;
  return "frames=" + std::to_string(s.frames) + " snapshots=" + std::to_string(s.snapshots);
}

// `status`: the map and every client held, a line each: its slot, score, ping (CNCT while it
// loads, ZMBI once dropped), name, the time since it last sent, its address, qport and rate.
void say_status(Game& g) {
  const Q3Serve& s = g.serve;
  g.said.push_back("map: " + g.level->name);
  g.said.push_back("num score ping name            lastmsg address               qport rate");
  g.said.push_back("--- ----- ---- --------------- ------- --------------------- ----- -----");
  const Q3ServerEnd& end = s.host.end;
  const auto cell = [](std::string& row, const std::string& text, size_t width, bool right) {
    const size_t pad = width > text.size() ? width - text.size() : 0;
    row += right ? std::string(pad, ' ') + text : text + std::string(pad, ' ');
    row += ' ';
  };
  for (size_t n = 0; n < end.slots.size() && int(n) < s.game->set.max_clients; n++) {
    const Q3ServerSlot& slot = end.slots[n];
    if (slot.state == Q3SlotState::free) continue;
    const sv::Q3Client& c = s.game->clients[n];
    std::string row;
    cell(row, std::to_string(n), 3, true);
    cell(row, std::to_string(c.ps.persistant[gc::kQ3PersScore]), 5, true);
    cell(row,
         slot.state == Q3SlotState::zombie  ? "ZMBI"
         : slot.state < Q3SlotState::active ? "CNCT"
                                            : std::to_string(std::min(c.ps.ping, 9999)),
         4, true);
    cell(row, slot.name, 15, false);
    cell(row, std::to_string(std::max(0, end.now_ms - slot.last_packet_ms)), 7, true);
    cell(row, ge::net::to_string(slot.address), 21, false);
    cell(row, std::to_string(slot.channel.qport), 5, true);
    cell(row, std::to_string(slot.rate), 5, true);
    row.pop_back();
    g.said.push_back(std::move(row));
  }
  for (int n = 0; n < 64; n++) {
    if (!bot_in(g, n)) continue;  // a bot of the server's own or the mod's: no address
    std::string row;
    cell(row, std::to_string(n), 3, true);
    cell(row, std::to_string(s.game->clients[n].ps.persistant[gc::kQ3PersScore]), 5, true);
    cell(row, "0", 4, true);
    cell(row, sv::q3_info_get(s.game->user_info[n], "name"), 15, false);
    cell(row, "0", 7, true);
    cell(row, "bot", 21, false);
    cell(row, "0", 5, true);
    cell(row, "0", 5, true);
    row.pop_back();
    g.said.push_back(std::move(row));
  }
}

bool console_line(void* game, const std::string& line) {
  Game& g = of(game);
  if (!g.open) return false;
  if (std::vector<std::string> words; q3_words(line, words), !words.empty()) {
    if (q3_same_word(words[0], "status")) {
      say_status(g);
      return true;
    }
  }
  if (std::vector<std::string> words; q3_words(line, words), words.size() > 1) {
    if (q3_same_word(words[0], "vstr")) {  // a setting's text run: its commands, one by one
      run_line(g, line, [&g](std::string_view one) {
        if (g.serve.running) q3_serve_console(g.serve, std::string(one));
      });
      drain(g);
      return true;
    }
  }
  if (run_own(g, line)) {
    drain(g);
    return true;
  }
  if (!g.serve.running) return false;
  // The rules' own words (a say, a ban, a forced team); a line they do not take comes back asked.
  const size_t before = g.serve.asked.size();
  q3_serve_console(g.serve, line);
  bool taken = true;
  if (g.serve.asked.size() > before && g.serve.asked[before] == line) {
    g.serve.asked.erase(g.serve.asked.begin() + std::ptrdiff_t(before));
    taken = false;
  }
  drain(g);
  return taken;
}

void console_lines(void* game, std::vector<std::string>& out) {
  Game& g = of(game);
  for (std::string& line : g.said) out.push_back(std::move(line));
  g.said.clear();
  for (std::string& line : g.pov.files.errors) out.push_back(std::move(line));  // sv_demo_pov
  g.pov.files.errors.clear();
}

std::string drop_error(void* game) {
  Game& g = of(game);
  if (g.serve.fault.empty() || g.serve.fault == g.fault_told) return {};
  g.fault_told = g.serve.fault;
  g.cvars.set("com_errormessage", g.fault_told, con::Source::code);  // the last one, kept
  return g.fault_told;
}

void crash(void* game, const std::string& text) {
  Game& g = of(game);
  Q3ServerEnd& end = g.serve.host.end;
  for (size_t n = 0; n < end.slots.size(); n++)
    if (end.slots[n].state >= Q3SlotState::connected) q3_server_drop(end, int(n), text);
}

void quit(void* game, const std::string& reason, bool restart) {
  Game& g = of(game);
  if (!g.open) return;
  const std::string told = !reason.empty() ? reason : restart ? "Server restarted" : "Server quit";
  crash(game, told);
  beat(g, g.serve.last_us < 0 ? 0 : g.serve.last_us, true);  // the masters ask, and hear nothing
  q3_host_flush(g.serve.host, g.serve.last_us < 0 ? 0 : g.serve.last_us);
}

void maps(const void* game, std::vector<std::string>& out) {
  const Game& g = of(game);
  out = gc::content::map_names(g.files, *g.content);
}

const gs::ServerGame& make() {
  static const gs::ServerGame game = [] {
    gs::ServerGame s;
    s.binary = "sesv";
    s.title = "Shooter's Edge on Quake III Arena's protocol";
    s.version_text = kProgramVersion;
    s.protocol = ge::net::protocol_id("shooters_edge", 1);
    s.default_port = kPortQ3;
    s.max_clients = std::min(int(gc::kQ3MaxClients), gs::kMaxClients);
    s.default_map = kFirstMap;
    s.default_hostname = "noname";  // the game's own name for a server nobody named
    s.base_dir = "baseq3";
    s.rules = kRules;
    s.rule_count = int(std::size(kRules));
    static constexpr gs::SettingName kNames[] = {{"rconpassword", "rcon_password"}};
    s.names = kNames;
    s.name_count = int(std::size(kNames));
    s.create = create;
    s.destroy = destroy;
    s.frame_seconds = frame_seconds;
    s.frame = frame;
    s.seated = seated;
    s.people = people;
    s.rest = rest;
    // The core's `timescale` and `fixedtime` (cheats): the server's frames at the game's speed.
    s.game_speed = true;
    s.speed = speed;
    // The game's spelling of the core's `resetall`.
    static constexpr gs::CommandName kCommands[] = {{"cvar_restart", "resetall"}};
    s.command_names = kCommands;
    s.command_name_count = int(std::size(kCommands));
    s.set_seats = set_seats;
    s.hash = hash;
    s.console_lines = console_lines;
    s.console = console_line;
    s.quit = quit;
    s.drop_error = drop_error;
    s.crash = crash;
    s.maps = maps;
    s.status = status;
    s.fill_status = fill_status;
    s.variant = variant;
    s.serve = serve;
    s.net_frame = net_frame;
    s.native_node = [](void* g) -> ge::net::Node* {
      const Q3Host& host = of(g).serve.host;
      return host.tunnel ? host.tunnel->node.get() : nullptr;
    };
    s.listing = listing_protocol("q3");
    s.tv_frame = [](const void* state, std::vector<uint8_t>& out) {
      const Game& g = of(state);
      q3_serve_tv_frame(*g.tv, *g.serve_ptr, out);
    };
    s.tv_keyframe = [](const void* state, std::vector<uint8_t>& out) {
      const Game& g = of(state);
      q3_serve_tv_keyframe(*g.tv, *g.serve_ptr, out);
    };
    s.player_view = [](const void* state, int player, std::vector<uint8_t>& out) {
      q3_serve_player_view(of(state).serve, player, out);
    };
    // The players' commands the last frame handed the rules (the clients', then the server's own
    // bots'), for the recording's commands track.
    s.tv_commands = [](const void* state, std::vector<ge::replay::PlayerCommand>& out) {
      const Game& g = of(state);
      out.insert(out.end(), g.serve.commands.begin(), g.serve.commands.end());
      out.insert(out.end(), g.bots.commands.begin(), g.bots.commands.end());
    };
    // The weapons a command names (`PlayerCommand::weapon`, `fired`), numbered as the game's own.
    s.command_weapons =
        "gauntlet machinegun shotgun grenade_launcher rocket_launcher lightning railgun plasma "
        "bfg grappling_hook";
    s.command_buttons =
        "attack talk use_holdable gesture walking affirmative negative get_flag guard_base "
        "patrol follow_me any";
    s.command_move = "a 127th of full speed: forward, right, up (up jumps, down crouches)";
    s.phase = phase;
    s.match_report = match_report;
    s.recorded = [](void*, const gs::ServerConfig& c, const std::string& path) {
      return shooters_edge::client::hot_recorded(c, "baseq3", path);  // sv_hotspots
    };
    s.demo_pov = [](void* g, bool on, const std::string& folder, std::string&) {
      Q3PovRecorder& r = of(g).pov;  // sv_demo_pov, the core's
      if (!on) q3_pov_end_all(r);
      r.on = on;
      r.files.dir = folder;
      return true;
    };
    s.recording_done = [](void* g, std::string& path) {  // every player's own, packed
      return q3_pov_take(of(g).pov, path);
    };
    q3_watch_hooks(s);
    return s;
  }();
  return game;
}

}  // namespace

// The masters the community's server lists read (UDP 27950), as the players' browsers ask them.
const char* const kQ3CommunityMasters[3] = {"master.quake3arena.com", "master.ioquake3.org",
                                            "dpmaster.deathmask.net"};

void q3_ship_masters(bool on) { ship_masters = on; }

const gs::ServerGame& q3_dedicated_game() { return make(); }

Q3Serve& q3_dedicated_serve(void* game) { return of(game).serve; }

}  // namespace shooters_edge::net
