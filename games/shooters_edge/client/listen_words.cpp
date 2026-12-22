// The listen server's settings and words (listen.hpp): its options read, cheats, the lobby, the
// rules' and the campaign's words, admin lines, the voice and the microphone.
//
// ge:summary The listen server's settings and words: options, lobby, rules and campaign words,
// ge:summary voice
// ge:keywords listen-server listen_setting listen_lobby listen_say listen_rules_word
// ge:keywords listen_campaign_word listen_admin listen_mic
// ge:skill shooter progs
// ge:test tests/shooters_edge_listen_test.cpp
#include "prof/zones.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/remix.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <string_view>
#include <utility>
#include <vector>

#include "core/num.hpp"
#include "progs/layout.hpp"
#include "progs/vm.hpp"
#include "server/net_restart.hpp"
#include "shooter/client.hpp"
#include "shooters_edge/classic/app/q2_fx_switches.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/client_module.hpp"
#include "shooters_edge/server/announce.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace sb = ge::shooterbots;
#include "shooters_edge/client/listen_internal.hpp"

namespace shooters_edge::client {

namespace pg = ge::progs;

using namespace detail::listen;

bool search_path_model_bounds(void* ctx, const std::string& name, ge::shooter::Vec3f& mins,
                              ge::shooter::Vec3f& maxs) {
  std::vector<uint8_t> store;
  const std::span<const uint8_t> bytes =
      find_file(*static_cast<const SearchPath*>(ctx), name, store);
  if (name.ends_with(".spr")) {  // a sprite: half its widest frame across, its tallest up and down
    if (bytes.size() < 24 || std::memcmp(bytes.data(), "IDSP", 4) != 0) return false;
    const auto word = [&bytes](size_t at) {
      return static_cast<int32_t>(static_cast<uint32_t>(bytes[at]) | uint32_t{bytes[at + 1]} << 8 |
                                  uint32_t{bytes[at + 2]} << 16 | uint32_t{bytes[at + 3]} << 24);
    };
    const float across = static_cast<float>(word(16)) / 2, up = static_cast<float>(word(20)) / 2;
    mins = {-across, -across, -up};
    maxs = {across, across, up};
    return true;
  }
  std::string why;
  return !bytes.empty() && sv::bsp_file_bounds(bytes, mins, maxs, why);
}

bool single_player(const pg::Progs& progs) {
  return progs.layout != nullptr && progs.layout->single_player;
}

std::string listen_setting(const ListenOptions& opt, std::string_view name,
                           std::string_view fallback) {
  std::string out(fallback);
  for (const std::string& line : opt.console) {
    const std::string_view s = line;
    if (s.size() > name.size() && s.substr(0, name.size()) == name && s[name.size()] == ' ')
      out = std::string(s.substr(name.size() + 1));
  }
  return out;
}

namespace {

std::string unquoted(std::string value) {
  if (value.size() > 1 && value.front() == '"' && value.back() == '"')
    return value.substr(1, value.size() - 2);
  return value;
}

}  // namespace

void set_line(std::vector<std::string>& lines, std::string_view name, std::string_view value) {
  // A value of one word is kept without its quotes: the settings read off these lines are too.
  std::string held = unquoted(std::string(value));
  if (held.empty() || held.find_first_of(" \t;\"") != std::string::npos) held = value;
  std::string line = std::string(name) + " " + held;
  // The options' own first line stays: one after it is what says the player set the rules.
  const size_t from = !lines.empty() && lines[0] == kDefaultRules ? 1 : 0;
  for (size_t at = lines.size(); at-- > from;)
    if (lines[at].size() > name.size() && lines[at].compare(0, name.size(), name) == 0 &&
        lines[at][name.size()] == ' ') {
      lines[at] = std::move(line);
      return;
    }
  lines.push_back(std::move(line));
}

void listen_cheats(Listen& l, bool on) {
  set_line(l.opt.console, "sv_cheats", on ? "1" : "0");
  if (l.host) set_line(l.host->lines, "sv_cheats", on ? "1" : "0");
}

bool listen_rules_set(const ListenOptions& opt) {
  const std::vector<std::string>& lines = opt.console;
  const size_t from = !lines.empty() && lines[0] == kDefaultRules ? 1 : 0;
  for (size_t i = from; i < lines.size(); i++)
    if (std::string_view(lines[i]).substr(0, 11) == "deathmatch ") return true;
  return false;
}

bool wants_campaign(const ListenOptions& opt) {
  bool campaign = false;
  for (const std::string& line : opt.console) {
    const std::string_view s = line;
    constexpr std::string_view kName = "deathmatch ";
    if (s.substr(0, kName.size()) == kName) campaign = std::atof(line.c_str() + kName.size()) == 0;
  }
  return campaign;
}

std::string map_title(const Listen& l) {
  const std::string& t = l.server->world.map_title;
  return t.empty() ? l.map->name : t;
}

bool listen_lobby(Listen& l, std::string_view line) {
  const std::string_view word = line.substr(0, line.find(' '));
  const bool bot_word = word == "addbot" || word == "removebot";
  if (bot_word && l.campaign_host && l.server != nullptr) {  // a campaign: sebot's companions
    say(l, word == "addbot" ? "Companions are a program of their own, sebot, that the game starts."
                            : "removebot: no companion of yours is here");
    return true;
  }
  // A match's bots are sebot's too: the server seats only another game's own bots as guests
  // (classic remix's `cr_bots`).
  if (bot_word && l.opt.guest_bots.empty() && l.server != nullptr) {
    say(l, word == "addbot" ? "Bots are a program of their own, sebot, that the game starts."
                            : "removebot: no bot of yours is here");
    return true;
  }
  // A vote on the settings (engine/server/vote.hpp): the server's own words, with or without a
  // lobby.
  if ((word == "vote" || word == "yes" || word == "no") && !l.campaign_host && l.host &&
      l.host->words != nullptr && l.server != nullptr) {
    l.host->ctx = &l;
    const bool taken = l.host->words(l.host->game, std::string(line));
    catch_up(l);
    return taken;
  }
  // A deathmatch with no lobby: its first `addbot` opens the room the bots are seated in.
  if (word == "addbot" && !l.room && l.server != nullptr && l.host != nullptr &&
      l.host->words != nullptr && l.host->game != nullptr) {
    l.host->ctx = &l;
    const bool taken = l.host->words(l.host->game, std::string(line));
    catch_up(l);
    if (taken) return true;
  }
  if (!l.room || l.server == nullptr) {
    if (bot_word || word == "ready" || word == "break" || word == "notready" ||
        word == "toggleready" || word == "team" || word == "start" || word == "lobby" ||
        word == "warmup" || word == "sitout" || word == "togglewarmup") {
      say(l, std::string(word) + ": there is no lobby. Lobbies run in deathmatch with sv_lobby 1.");
      return true;
    }
    return false;
  }
  if (word == "addbot" && l.host->lobby && l.room->lobby.phase == sv::LobbyPhase::match) {
    say(l, "addbot: the match has started. Add bots during the warmup.");
    return true;
  }
  l.host->ctx = &l;
  const bool taken = l.host->words(l.host->game, std::string(line));
  catch_up(l);
  return taken;
}

bool game_fires_q2_arms(const Listen& l) {
  const ClientModule* m = listen_module(l);
  return m != nullptr && m->fires_q2_arms;
}

const ClientModule* listen_module(const Listen& l) {
  const sv::RunnerCalls* c = runner_calls(l);
  return c != nullptr ? client_module(c->form) : nullptr;
}

const ClientModule* listen_look(const Listen& l) {
  if (const ClientModule* m = listen_module(l); m != nullptr && m->listen_blast != nullptr)
    return m;
  return listen_q2_arms(l) ? client_module("q2") : nullptr;  // its weapons fired whole by ours
}

const pg::Progs* campaign_program(const ListenOptions& o) {
  return remix_campaign(o.remix, o.pack_campaign, o.own_campaign);
}

bool listen_q2_arms(const Listen& l) {
  if (l.rules == nullptr || game_fires_q2_arms(l)) return false;
  for (const std::string& line : l.opt.arsenal)
    if (line.starts_with("set arsenal_weapon") && line.find("q2_") != std::string::npos)
      return true;
  return false;
}

bool listen_own_screens(const Listen& l) {
  return l.rules != nullptr && l.rules->calls != nullptr && l.rules->calls->own_screens;
}

bool listen_say(Listen& l, const std::string& line) {
  if (l.rules == nullptr || l.server == nullptr) return false;
  l.rules->client_command(0, line);
  return true;
}

bool listen_rules_word(Listen& l, const std::string& line) {
  if (l.rules == nullptr || l.server == nullptr || l.rules->calls == nullptr ||
      !l.rules->calls->own_words)
    return false;
  return l.rules->client_command(0, line) != sv::CommandResult::bad;
}

namespace {

// The settings of the next game, before a server runs; null until the game is known.
const ge::console::Cvars* next_settings(const Listen& l) {
  if (l.ahead) return &l.ahead->cvars;
  return l.ahead_program ? &l.ahead_program->cvars : nullptr;
}

}  // namespace

const ge::console::Cvars* listen_settings(Listen& l, std::string_view game) {
  if (l.server != nullptr) return &l.server->cvars;
  const sv::GameModule* module = sv::game_module(game);
  if (module == nullptr || module->make_rules == nullptr) return nullptr;
  if (module->settings != nullptr) {  // a program's: known by name, no rules to show in a menu
    l.ahead = {};
    if (l.ahead_program) return nullptr;
    l.ahead_program = std::make_unique<sv::RulesCommon>();
    module->settings(*l.ahead_program);
    return nullptr;
  }
  l.ahead_program.reset();
  if (!l.ahead || l.ahead_game != game || l.ahead_lines != l.opt.console) {
    l.ahead = module->make_rules(sv::ModuleRules{});
    l.ahead_game = std::string(game);
    l.ahead_lines = l.opt.console;
    if (!l.ahead) return nullptr;
    for (const std::string& line : l.ahead_lines) l.ahead.console(line);
    l.ahead->cvars.apply_latched();  // a setting of the next map is the next game's from its start
  }
  return &l.ahead->cvars;
}

int listen_players(const Listen& l) {
  if (l.server == nullptr) return 0;
  int n = 0;
  for (const sv::ClientInfo& c : l.server->clients) n += c.active && !c.spectator && !c.bot ? 1 : 0;
  return n;
}

bool listen_campaign_word(Listen& l, const std::string& line) {
  if (l.rules == nullptr || l.server == nullptr) return false;
  const std::string word = line.substr(0, line.find_first_of(" \t"));
  // Quake's `tell` and `ping` always go to the server, a listen server too.
  if (l.server->sv.set.single_player_clock && (word == "tell" || word == "ping")) {
    l.rules->client_command(0, line);
    return true;
  }
  // The level's commands go to the server's console in any game the window hosts, deathmatch too.
  if (word == "restart" || word == "changelevel" || word == "gamemap") {
    l.rules->console(line);
    return true;
  }
  if (l.campaign_host == nullptr) return false;
  for (const char* w : {"god", "notarget", "noclip", "fly", "give", "kill", "pause"})
    if (word == w) {
      l.rules->client_command(0, line);
      return true;
    }
  return false;
}

std::vector<std::pair<std::string, std::string>> listen_typed_settings(const Listen& l) {
  std::vector<std::pair<std::string, std::string>> out;
  const ge::console::Cvars* next = next_settings(l);
  if (next == nullptr) return out;
  for (const std::string& line : l.opt.console) {
    const std::string word = line.substr(0, line.find_first_of(" \t"));
    const size_t at = line.find_first_not_of(" \t", word.size());
    if (at == std::string::npos || next->find(word) == nullptr) continue;
    out.emplace_back(word, unquoted(line.substr(at)));
  }
  return out;
}

void listen_keep_setting(Listen& l, const std::string& line) {
  const std::string word = line.substr(0, line.find_first_of(" \t"));
  const size_t at = line.find_first_not_of(" \t", word.size());
  const ge::console::Cvars* next = next_settings(l);
  if (at != std::string::npos && next != nullptr && next->find(word) != nullptr)
    set_line(l.opt.console, word, line.substr(at));
}

void listen_take_sets(Listen& l, ge::console::Console& con) {
  const ge::console::Cvars* next = next_settings(l);
  if (next == nullptr || std::exchange(l.took_sets, true)) return;
  std::vector<std::string> taken;
  for (const ge::console::Cvar* v : con.cvars().sorted()) {
    const ge::console::Origin* at = con.created_at(v->name);
    if (at == nullptr || at->file != ge::console::kCommandLine || next->find(v->name) == nullptr)
      continue;
    set_line(l.opt.console, v->name, v->value);
    taken.push_back(v->name);
  }
  // The window's own by that name goes: typed again, the name is the game's setting.
  for (const std::string& name : taken) con.cvars().remove_created(name);
}

bool listen_setting_word(Listen& l, const std::string& line, std::string& said) {
  const std::string word = line.substr(0, line.find_first_of(" \t"));
  const ge::console::Cvars* settings = l.server != nullptr ? &l.server->cvars : next_settings(l);
  const ge::console::Cvar* v = settings != nullptr ? settings->find(word) : nullptr;
  if (v == nullptr) return false;
  const size_t at = line.find_first_not_of(" \t", word.size());
  if (at == std::string::npos) {
    const std::string held =
        l.server != nullptr ? v->value : unquoted(listen_setting(l.opt, word, v->value));
    said = "\"" + v->name + "\" is \"" + held + "\"";
    return true;
  }
  set_line(l.opt.console, word, line.substr(at));  // the next map's too
  if (l.server != nullptr) l.rules->console(line);
  return true;
}

bool listen_pause_word(Listen& l, const std::string& line, std::string& said) {
  if (line.substr(0, line.find_first_of(" \t")) != "pause" || l.server == nullptr ||
      l.rules == nullptr || l.rules->calls == nullptr || !l.rules->calls->own_words)
    return false;
  if (listen_players(l) > 1)
    said = "You can only pause a game you play alone.";
  else
    l.rules->pause(0, !l.server->paused);
  return true;
}

bool listen_unknown_word(Listen& l, const std::string& line) {
  return listen_campaign_word(l, line) || listen_rules_word(l, line);
}

bool listen_admin(Listen& l, const std::string& line, std::string& out) {
  if (!l.host || l.host->admin == nullptr || l.host->game == nullptr || l.match == nullptr)
    return false;
  return l.host->admin(l.host->game, line, out);
}

hud::LobbyView listen_lobby_view(const Listen& l) {
  if (!l.room || l.server == nullptr) return {};
  hud::LobbyView v = lobby_view(*l.room, l.server->sv.time, 0);
  v.map = l.map ? l.map->name : std::string();
  size_t k = 0;
  for (int i = 0; i < sv::kLobbySeats; i++) {
    if (!l.room->lobby.seats[static_cast<size_t>(i)].used) continue;
    if (i < sh::kMaxClients && l.server->clients[i].active)
      v.rows[k].frags = static_cast<int>(field_named(l, i + 1, "frags"));
    k++;
  }
  return v;
}

bool on_lobby_screen(const Listen& l) {
  return l.room && l.server != nullptr && !sv::lobby_on_map(l.room->lobby, 0);
}

bool listen_command(Listen& l, const std::string& line) {
  if (!l.match || !l.host || l.host->command == nullptr || l.host->game == nullptr) return false;
  l.host->command(l.host->game, line);
  catch_up(l);
  return true;
}

bool listen_voice(const Listen& l) {
  return l.match && l.host && l.host->speak != nullptr && l.opt.voice;
}

void listen_mic(Listen& l, std::span<const float> samples, bool talking) {
  if (!listen_voice(l)) return;
  if (!l.voice_tried) {
    l.voice_tried = true;
    net::voice_out_open(l.voice);
  }
  std::vector<uint8_t> data;
  int seq = 0;
  if (net::voice_out_cut(l.voice, samples, talking, data, seq) > 0)
    l.host->speak(l.host->game, kVoiceOpus << 4, seq, data);
}

}  // namespace shooters_edge::client
