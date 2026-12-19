// ge:summary Quake III Arena served: levels, frames, the rules' asks carried, each client's view
// ge:keywords q3 serve level frame baseline snapshot view portal restart console drop ping
// ge:skill net shooter
// ge:test tests/shooters_edge_q3_serve_test.cpp
#include "shooters_edge/q3/net/q3_serve.hpp"

#include <algorithm>
#include <bitset>
#include <cstdio>
#include <cstdlib>

#include "gen3/oob.hpp"
#include "net/address.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_rules.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/server/match_rules.hpp"

namespace shooters_edge::net {
namespace {

namespace gc = ge::classic;
namespace sv = shooters_edge::server;
using ge::shooter::Vec3f;

constexpr int32_t kSettleMs = 100;
constexpr int kSettleFrames = 3;

std::vector<std::string_view> words_of(const std::vector<std::string>& owned) {
  return {owned.begin(), owned.end()};
}

void run_frame(Q3Serve& s, int32_t step_ms) {
  s.time += step_ms;
  sv::q3_game_frame(*s.game, s.time);
  s.frames++;
}

// What the server tells of itself to whoever asks: its name, its map and the rules' settings.
std::string own_server_info(const Q3Serve& s) {
  const sv::Q3Settings& set = s.game->set;
  std::string browser;
  const auto pair = [&](std::string_view key, const std::string& value) {
    browser += '\\';
    browser += key;
    browser += '\\';
    browser += value;
  };
  pair("sv_hostname", s.config.host_name);
  pair("mapname", s.map_name);
  pair("g_gametype", std::to_string(set.game_type));
  pair("sv_maxclients", std::to_string(set.max_clients));
  pair("protocol", "68");
  pair("fraglimit", std::to_string(set.frag_limit));
  pair("timelimit", std::to_string(set.time_limit));
  pair("capturelimit", std::to_string(set.capture_limit));
  pair("dmflags", std::to_string(set.dm_flags));
  pair("g_needpass", set.password.empty() ? "0" : "1");
  pair("g_maxGameClients", std::to_string(set.max_game_clients));
  pair("gamename", "baseq3");
  pair("status", sv::phase_status(q3_serve_phase(s)));  // the match's phase, as every game says it
  // The end's own limits, as a browser shows them.
  const Q3ServerConfig& limits = s.host.end.config;
  pair("sv_privateClients", std::to_string(limits.private_clients));
  pair("sv_maxRate", std::to_string(limits.max_rate));
  pair("sv_minPing", std::to_string(limits.min_ping));
  pair("sv_maxPing", std::to_string(limits.max_ping));
  pair("sv_floodProtect", limits.flood_protect ? "1" : "0");
  pair("sv_allowDownload", s.host.end.packs.sends ? "1" : "0");
  // An info string's own marks cannot sit in a value: they are left out of the words.
  std::string words;
  for (const char c : s.config.keywords)
    if (c != '\\' && c != '"' && c != ';') words += c;
  if (!words.empty()) pair("sv_keywords", words);
  if (!s.config.version.empty()) pair("version", s.config.version);
  return browser;
}

// The two texts the server writes itself.
void write_own_strings(Q3Serve& s, bool tell) {
  const sv::Q3Settings& set = s.game->set;
  std::string browser = own_server_info(s);
  std::string system = "\\sv_serverid\\" + std::to_string(s.host.end.server_id);
  ge::gen3::packs_tell(s.host.end.packs, system);
  system += set.cheats ? "\\sv_cheats\\1" : "\\sv_cheats\\0";
  if (!s.host.end.game_folder.empty()) system += "\\fs_game\\" + s.host.end.game_folder;
  system += "\\g_synchronousClients\\";
  system += set.synchronous_clients ? "1" : "0";
  // Steps of one length for every player: a client predicts its own move by the same.
  system += set.pmove_fixed ? "\\pmove_fixed\\1" : "\\pmove_fixed\\0";
  system += "\\pmove_msec\\" + std::to_string(set.pmove_msec);
  // Another game's weapons in the slots: a client runs their clocks in its own prediction.
  if (set.wear != nullptr) system += "\\sv_wear\\" + std::string(set.wear->id);
  // Another game's boxes for the body: a client predicts its own move in them.
  if (set.body != nullptr) system += "\\sv_body\\" + std::string(set.body->id);
  char speed[32];
  std::snprintf(speed, sizeof speed, "%g", s.timescale);
  system += "\\timescale\\" + std::string(speed);
  if (tell) {
    // A player whose entity is flagged against it is not told the server info's changes.
    uint64_t not_to = 0;
    for (int n = 0; n < s.game->level.max_clients && n < 64; n++)
      if (s.game->ents[n].r.sv_flags & sv::kQ3SvNoServerInfo) not_to |= uint64_t{1} << n;
    q3_server_set_string(s.host.end, kQ3CsServerInfo, browser, not_to);
    q3_server_set_string(s.host.end, kQ3CsSystemInfo, system);
  } else {
    s.host.end.game.strings[kQ3CsServerInfo] = std::move(browser);
    s.host.end.game.strings[kQ3CsSystemInfo] = std::move(system);
  }
}

// What the rules asked since the last look.
void carry_asks(Q3Serve& s) {
  sv::Q3Game& g = *s.game;
  Q3ServerEnd& end = s.host.end;
  for (const int32_t index : g.config_changed) {
    if (index == sv::kQ3CsServerInfo || index == sv::kQ3CsSystemInfo) continue;
    q3_server_set_string(end, index, g.config[index]);
  }
  g.config_changed.clear();
  for (const sv::Q3ClientText& text : g.out) q3_server_command(end, text.client, text.text);
  if (s.keep_told) s.told.insert(s.told.end(), g.out.begin(), g.out.end());
  g.out.clear();
  g.out_heard = 0;
  for (const sv::Q3Game::PortalChange& door : g.portals) {
    const sv::Q3Ent& e = g.ents[door.entity];
    // Where the door is now: its two areas are the ones it joins.
    const Q3Reach at = q3_sight_reach(s.sight, e.r.absmin, e.r.absmax);
    if (at.area2 >= 0) q3_sight_join(s.sight, at.area, at.area2, door.open);
  }
  g.portals.clear();
  for (const sv::Q3ClientText& drop : g.drops) q3_server_drop(end, drop.client, drop.text);
  g.drops.clear();
  s.printed += g.printed;
  g.printed.clear();
  if (!g.fault.empty() && s.fault.empty()) {
    s.fault = g.fault;
    s.running = false;
  }
}

// A RESTART ASKED BY NAME, with the seconds until it (5 when none are named): everyone sees the
// count on the warm-up's clock first, and the match starts again when it runs out. No seconds, or
// a server whose matches open with a warm-up of their own, restarts at once; one asked while
// another waits is dropped.
void ask_restart(Q3Serve& s, const std::vector<std::string>& words) {
  constexpr int32_t kUsualWaitS = 5;
  if (s.restart_at != 0) return;
  const int32_t wait_s = words.size() > 1 ? std::max(0, std::atoi(words[1].c_str())) : kUsualWaitS;
  if (wait_s == 0 || s.game->set.do_warmup) return q3_serve_restart(s);
  s.restart_at = s.time + wait_s * 1000;
  s.game->config[sv::kQ3CsWarmup] = std::to_string(s.restart_at);
  s.game->config_changed.push_back(sv::kQ3CsWarmup);
}

// The single-player report goes to the person it is about when they play on this machine: the
// window that started this server shows it.
void tell_report(Q3Serve& s, const std::string& line, const std::vector<std::string>& words) {
  if (words.size() < 3) return;
  const int32_t me = std::atoi(words[2].c_str());
  if (me < 0 || size_t(me) >= s.host.end.slots.size()) return;
  const Q3ServerSlot& slot = s.host.end.slots[size_t(me)];
  if (slot.state >= Q3SlotState::connected && q3_this_machine(slot.address))
    q3_server_command(s.host.end, me, line);
}

// The rules' console lines: a restart is run here, the report goes to its player's window, the
// rest wait for the owner.
void run_console(Q3Serve& s) {
  std::vector<std::string> lines = std::move(s.game->console);
  s.game->console.clear();
  for (std::string& line : lines) {
    std::vector<std::string> words;
    ge::gen3::line_words(line, words);
    if (!words.empty() && ge::gen3::same_word(words[0], "map_restart")) {
      if (s.running) ask_restart(s, words);
    } else if (!words.empty() && ge::gen3::same_word(words[0], "postgame")) {
      tell_report(s, line, words);
    } else {
      s.asked.push_back(std::move(line));
    }
  }
}

// The rules hear of a client that asks in: the info with its address, and their answer.
std::string ask_in(Q3Serve& s, int slot, const std::string& info, bool first_time) {
  sv::Q3Game& g = *s.game;
  if (slot < 0 || slot >= g.set.max_clients) return "Server is full.";
  if (g.clients[slot].pers.connected != sv::Q3Connected::no) {
    // The same client connecting again: the old one leaves first, and the end's word of that,
    // still on its way, is not passed on a second time.
    sv::q3_client_disconnect(g, slot);
    s.forget_drop[size_t(slot)]++;
  }
  std::string with_address = info;
  ge::gen3::packet_info_set(with_address, "ip",
                            ge::net::to_string(s.host.end.slots[size_t(slot)].address));
  g.user_info[slot] = std::move(with_address);
  return sv::q3_client_connect(g, slot, first_time, false);
}

// A player's command handed to the rules, and kept for a recording (`Q3Serve::commands`).
void arrived(Q3Serve& s, int n, const gc::Q3Command& cmd) {
  q3_serve_command(s, n, cmd, s.commands);
}

void take_events(Q3Serve& s) {
  sv::Q3Game& g = *s.game;
  std::vector<Q3ServerEvent> events = std::move(s.host.end.events);
  s.host.end.events.clear();
  for (Q3ServerEvent& e : events) {
    const int n = e.slot;
    const bool known = s.running && n >= 0 && n < g.set.max_clients &&
                       g.clients[n].pers.connected != sv::Q3Connected::no;
    switch (e.kind) {
      case Q3ServerEvent::Kind::connected:
        break;  // put to the rules when it came (the end's `admit`)
      case Q3ServerEvent::Kind::info_changed:
        if (!known) break;
        ge::gen3::packet_info_set(e.text, "ip",
                                  ge::net::to_string(s.host.end.slots[size_t(n)].address));
        g.user_info[n] = std::move(e.text);
        sv::q3_client_userinfo_changed(g, n);
        break;
      case Q3ServerEvent::Kind::began:
        if (!known) break;
        sv::q3_client_begin(g, n);
        if (size_t(n) < s.command_time.size()) s.command_time[size_t(n)] = -1;
        arrived(s, n, e.move);
        break;
      case Q3ServerEvent::Kind::move:
        if (known) arrived(s, n, e.move);
        break;
      case Q3ServerEvent::Kind::command: {
        if (!known) break;
        std::vector<std::string> owned;
        ge::gen3::line_words(e.text, owned);
        if (!owned.empty() && owned[0] == "menupause") {  // the window's own word, never the rules'
          if (q3_this_machine(s.host.end.slots[size_t(n)].address))
            s.held_by = owned.size() > 1 && owned[1] != "0" ? n : (s.held_by == n ? -1 : s.held_by);
          break;
        }
        const std::vector<std::string_view> words = words_of(owned);
        if (!words.empty()) sv::q3_client_typed(g, n, words);
        break;
      }
      case Q3ServerEvent::Kind::dropped:
        if (n >= 0 && size_t(n) < s.forget_drop.size() && s.forget_drop[size_t(n)] > 0) {
          s.forget_drop[size_t(n)]--;
          break;
        }
        if (known) sv::q3_client_disconnect(g, n);
        break;
    }
    // A command may end the match or change the level under the events still to come.
    carry_asks(s);
  }
}

// THE MENU'S PAUSE as a game of one's own has it: the match stands while the one who asked is
// the only person in (the server's bots are none); anyone else in, and it runs.
void hold_for_menu(Q3Serve& s) {
  const auto& slots = s.host.end.slots;
  if (s.held_by >= 0 && (size_t(s.held_by) >= slots.size() ||
                         slots[size_t(s.held_by)].state < Q3SlotState::connected))
    s.held_by = -1;  // gone: nobody holds it
  int people = 0;
  for (const Q3ServerSlot& slot : slots) people += slot.state >= Q3SlotState::connected ? 1 : 0;
  s.paused = s.running && s.held_by >= 0 && people <= 1;
}

int32_t ping_of(const Q3ServerSlot& slot) {
  int64_t total = 0;
  int count = 0;
  for (const Q3SentFrame& f : slot.frames) {
    if (f.acknowledged_ms < 0 || f.message < 0) continue;
    total += f.acknowledged_ms - f.sent_ms;
    count++;
  }
  if (count == 0) return 999;
  return std::clamp(int32_t(total / count), 0, 999);
}

const Q3Reach& reach_of(Q3Serve& s, int number) {
  const sv::Q3Ent& e = s.game->ents[number];
  if (s.reach_link[size_t(number)] != e.r.link_count) {
    s.reach_link[size_t(number)] = e.r.link_count;
    s.reach[size_t(number)] = q3_sight_reach(s.sight, e.r.absmin, e.r.absmax);
  }
  return s.reach[size_t(number)];
}

// The game state the end keeps for clients to come: every numbered text, and each linked
// entity's state as its number's baseline (an empty one for the rest).
void fill_game_state(Q3Serve& s) {
  sv::Q3Game& g = *s.game;
  Q3GameState& state = s.host.end.game;
  std::copy(std::begin(g.config), std::end(g.config), state.strings.begin());
  g.config_changed.clear();
  std::fill(state.baselines.begin(), state.baselines.end(), Q3EntityState{});
  int number = 0;
  for (sv::Q3Ent& e : g.ents) {
    if (e.r.linked) {
      Q3EntityState& base = state.baselines[size_t(number)];
      base = e.s;
      base.number = number;
    }
    number++;
  }
}

// The rules started (or started again) at the clock, settled, with the clients in told.
bool start_rules(Q3Serve& s, bool restart) {
  sv::Q3Game& g = *s.game;
  s.starts++;
  g.set.server_info = own_server_info(s);  // the match log's first line
  sv::q3_game_start(g, s.entities, s.collide, s.time, s.config.seed + s.starts, restart);
  std::fill(s.reach_link.begin(), s.reach_link.end(), -1);
  q3_sight_start(s.sight, s.sight.map);
  for (int i = 0; i < kSettleFrames; i++) run_frame(s, kSettleMs);
  carry_asks(s);
  return s.fault.empty() && g.fault.empty();
}

}  // namespace

void q3_serve_command(Q3Serve& s, int n, const gc::Q3Command& cmd,
                      std::vector<ge::replay::PlayerCommand>& out) {
  if (s.command_time.size() <= size_t(n)) s.command_time.resize(size_t(n) + 1, -1);
  int32_t& last = s.command_time[size_t(n)];
  ge::replay::PlayerCommand c;
  c.player = uint32_t(n);
  c.msec = last < 0 ? 0u : uint32_t(std::clamp(cmd.server_time - last, 0, 1000));
  last = cmd.server_time;
  c.buttons = uint32_t(cmd.buttons);
  for (int k = 0; k < 3; k++) c.view[k] = gc::q3_short_to_angle(int16_t(cmd.angles[k]));
  c.move[0] = cmd.forward_move;
  c.move[1] = cmd.right_move;
  c.move[2] = cmd.up_move;
  c.select = cmd.weapon;
  // The move runs now: the weapon in hand after it, and a shot when it fired (its fire event).
  const gc::Q3PlayerState& ps = s.game->clients[n].ps;
  const int32_t before = ps.event_sequence;
  sv::q3_client_command_arrived(*s.game, n, cmd);
  c.weapon = ps.weapon > 0 ? uint32_t(ps.weapon) : 0u;
  for (int32_t k = before; k < ps.event_sequence && k - before < gc::kQ3MaxPlayerEvents; k++)
    if ((ps.events[k % gc::kQ3MaxPlayerEvents] & ~gc::kQ3EventBits) == gc::kQ3EvFireWeapon)
      c.fired = c.weapon;
  out.push_back(c);
}

bool q3_serve_open(Q3Serve& serve, ge::net::Transport& socket, const Q3ServeConfig& config,
                   std::string& error) {
  serve.config = config;
  if (!serve.game) {  // an owner may have made the rules already, its settings bound to them
    serve.game = std::make_unique<sv::Q3Game>();
    serve.game->set = config.rules;
  }
  serve.game->set.max_clients = config.host.server.max_clients;
  serve.reach.assign(size_t(gc::kQ3MaxEntities), {});
  serve.reach_link.assign(size_t(gc::kQ3MaxEntities), -1);
  serve.forget_drop.assign(size_t(gc::kQ3MaxClients), 0);
  if (!q3_host_open(serve.host, socket, config.host, error)) return false;
  Q3Serve* s = &serve;
  serve.host.admit = [s](int slot, const std::string& info) -> std::string {
    if (!s->running) return "The server is between maps. Try again in a moment.";
    std::string why = ask_in(*s, slot, info, true);
    carry_asks(*s);
    return why;
  };
  return true;
}

bool q3_serve_level(Q3Serve& serve, std::string_view map_name, std::string_view entities,
                    const server::Q3Collide& collide, const ge::brush::Map* map) {
  sv::Q3Game& g = *serve.game;
  Q3ServerEnd& end = serve.host.end;
  if (serve.running) sv::q3_game_end(g);
  serve.running = false;
  serve.restart_at = 0;
  serve.fault.clear();
  serve.map_name = map_name;
  serve.entities = entities;
  serve.collide = collide;
  serve.sight.map = map;
  g.set.map_name = serve.map_name;
  g.fault.clear();
  if (!start_rules(serve, false)) {
    if (serve.fault.empty()) serve.fault = g.fault;
    return false;
  }
  fill_game_state(serve);
  // Whoever is in comes along; the rules may no longer want one.
  serve.running = true;
  for (size_t n = 0; n < end.slots.size(); n++) {
    if (end.slots[n].state < Q3SlotState::connected) continue;
    g.clients[n].pers.connected = sv::Q3Connected::no;
    const std::string why = ask_in(serve, int(n), end.slots[n].info, false);
    if (!why.empty()) q3_server_drop(end, int(n), why);
  }
  if (serve.rejoin) serve.rejoin(false);
  run_frame(serve, kSettleMs);
  q3_server_level(end, serve.next_id++);
  write_own_strings(serve, false);
  // Texts the last frame changed are in the game state already.
  for (const int32_t index : g.config_changed)
    if (index != sv::kQ3CsServerInfo && index != sv::kQ3CsSystemInfo)
      end.game.strings[size_t(index)] = g.config[index];
  g.config_changed.clear();
  carry_asks(serve);
  return serve.running;
}

void q3_serve_restart(Q3Serve& serve) {
  if (!serve.running) return;
  serve.restart_at = 0;
  sv::Q3Game& g = *serve.game;
  Q3ServerEnd& end = serve.host.end;
  sv::q3_game_end(g);
  q3_server_restart(end, serve.next_id++);
  serve.restarts++;
  if (!start_rules(serve, true)) return;
  for (size_t n = 0; n < end.slots.size(); n++) {
    Q3ServerSlot& slot = end.slots[n];
    if (slot.state < Q3SlotState::connected) continue;
    q3_server_command(end, int(n), "map_restart\n");
    g.clients[n].pers.connected = sv::Q3Connected::no;
    const std::string why = ask_in(serve, int(n), slot.info, false);
    if (!why.empty()) {
      q3_server_drop(end, int(n), why);
      continue;
    }
    if (slot.state == Q3SlotState::active) {
      sv::q3_client_begin(g, int(n));
      arrived(serve, int(n), slot.last_move);
    }
  }
  if (serve.rejoin) serve.rejoin(true);
  run_frame(serve, kSettleMs);
  write_own_strings(serve, true);
  carry_asks(serve);
}

ge::server::LobbyPhase q3_serve_phase(const Q3Serve& serve) {
  if (!serve.running || serve.game == nullptr) return ge::server::LobbyPhase::warmup;
  return sv::q3_match_phase(*serve.game);
}

void q3_serve_settings_told(Q3Serve& serve) {
  if (serve.running) write_own_strings(serve, true);  // a text that did not move is not told
}

void q3_serve_console(Q3Serve& serve, std::string_view line) {
  std::vector<std::string> owned;
  ge::gen3::line_words(line, owned);
  if (owned.empty()) return;
  if (ge::gen3::same_word(owned[0], "map_restart")) {
    if (serve.running) ask_restart(serve, owned);
    return;
  }
  if (!serve.running) return;
  const std::vector<std::string_view> words = words_of(owned);
  if (!sv::q3_console_typed(*serve.game, words)) serve.asked.emplace_back(line);
  carry_asks(serve);
  run_console(serve);
}

bool q3_serve_rules_take(Q3Serve& serve, std::string_view line) {
  if (!serve.running || !serve.game->module) return false;
  std::vector<std::string> owned;
  ge::gen3::line_words(line, owned);
  if (owned.empty() || !sv::q3_mod_console(*serve.game, words_of(owned))) return false;
  carry_asks(serve);
  run_console(serve);
  return true;
}

bool q3_serve_view(Q3Serve& serve, int slot, Q3View& view) {
  sv::Q3Game& g = *serve.game;
  if (!serve.running || slot < 0 || slot >= g.set.max_clients) return false;
  if (g.clients[slot].pers.connected == sv::Q3Connected::no) return false;
  view.player = g.clients[slot].ps;
  // Team Arena's clients read its persistent power third, every later number one slot on.
  if (g.set.team_arena)
    std::rotate(view.player.stats + 2, view.player.stats + 7, view.player.stats + 8);
  view.entities.clear();
  view.eyes = 0;
  std::fill(std::begin(view.areas), std::end(view.areas), uint8_t(0xff));
  // The player the state is of: his own entity is never sent, his client rebuilds it.
  const int32_t self = view.player.client;
  std::bitset<gc::kQ3MaxEntities> sent, looked_through;
  // Eyes still to look from: the player's own, then each portal's far point as it is seen.
  std::vector<Vec3f> eyes;
  eyes.push_back({view.player.origin[0], view.player.origin[1],
                  view.player.origin[2] + float(view.player.view_height)});
  for (size_t at = 0; at < eyes.size(); at++) {
    const Vec3f from = eyes[at];
    const Q3Eye eye = q3_sight_eye(serve.sight, from);
    view.area_bytes = q3_sight_show(serve.sight, eye, view.areas);
    view.eyes++;
    for (int n = 0; n < g.level.entity_count; n++) {
      sv::Q3Ent& e = g.ents[n];
      if (!e.r.linked || n == self || sent[size_t(n)]) continue;
      const int32_t flags = e.r.sv_flags;
      if (flags & sv::kQ3SvNoClient) continue;
      if ((flags & sv::kQ3SvSingleClient) && e.r.single_client != self) continue;
      if ((flags & sv::kQ3SvNotSingleClient) && e.r.single_client == self) continue;
      if ((flags & sv::kQ3SvClientMask) &&
          (self >= 32 || (uint32_t(e.r.single_client) & (1u << uint32_t(self))) == 0))
        continue;
      if (!(flags & sv::kQ3SvBroadcast)) {
        if (!q3_sight_sees(serve.sight, eye, reach_of(serve, n))) continue;
      }
      e.s.number = n;
      sent[size_t(n)] = true;
      if (!(flags & sv::kQ3SvPortal) || (flags & sv::kQ3SvBroadcast)) continue;
      if (looked_through[size_t(n)]) continue;
      if (e.s.generic1 != 0) {
        const float dx = e.s.origin[0] - from.x, dy = e.s.origin[1] - from.y,
                    dz = e.s.origin[2] - from.z;
        const float range = float(e.s.generic1);
        if (dx * dx + dy * dy + dz * dz > range * range) continue;
      }
      looked_through[size_t(n)] = true;
      eyes.push_back({e.s.origin2[0], e.s.origin2[1], e.s.origin2[2]});
    }
  }
  for (int n = 0; n < g.level.entity_count; n++) {
    if (!sent[size_t(n)]) continue;
    if (int(view.entities.size()) == kQ3SnapshotEntities) {
      serve.entities_kept_back++;
      continue;
    }
    view.entities.push_back(g.ents[n].s);
  }
  return true;
}

void q3_serve_frame(Q3Serve& serve, int64_t now_us) {
  Q3ServerEnd& end = serve.host.end;
  const int32_t now_ms = int32_t(now_us / 1000);
  const int64_t passed_us = serve.last_us < 0 ? 0 : now_us - serve.last_us;
  serve.last_us = now_us;
  serve.commands.clear();
  // What a browser's status ask is told of each client, as the rules hold it now. A bot of the
  // server's own is told too, by its name, at a ping of 0.
  if (serve.running)
    for (size_t n = 0; n < end.slots.size() && int(n) < serve.game->set.max_clients; n++) {
      const bool bot = n < 64 && ((end.bots >> n) & 1U) != 0;
      if (end.slots[n].state < Q3SlotState::connected && !bot) continue;
      end.slots[n].score = serve.game->clients[n].ps.persistant[gc::kQ3PersScore];
      end.slots[n].ping = bot ? 0 : ping_of(end.slots[n]);
      if (bot) end.slots[n].name = serve.game->clients[n].pers.name;
    }
  q3_host_frame(serve.host, now_us);
  if (!serve.running) {
    end.events.clear();
    q3_host_flush(serve.host, now_us);
    return;
  }
  take_events(serve);
  run_console(serve);
  hold_for_menu(serve);

  // The clock that passed is kept whole: a caller's passes of a millisecond and a bit each must
  // not lose the bit.
  const int64_t frame_us = int64_t(serve.config.frame_ms) * 1000;
  const bool stands = serve.resting || serve.paused;
  if (!stands) serve.residual_us += passed_us;  // resting or paused, the clock stands
  bool stepped = false;
  while (serve.running && !stands && serve.residual_us >= frame_us) {
    serve.residual_us -= frame_us;
    run_frame(serve, serve.config.frame_ms);
    if (serve.restart_at != 0 && serve.time > serve.restart_at) q3_serve_restart(serve);
    carry_asks(serve);
    run_console(serve);
    stepped = true;
    if (const int phase = int(q3_serve_phase(serve)); phase != serve.phase_told) {
      serve.phase_told = phase;
      write_own_strings(serve, true);  // the server info's `status` told as the phase moves
    }
  }
  if (stepped && serve.running) {
    Q3View view;
    for (size_t n = 0; n < end.slots.size(); n++) {
      if (end.slots[n].state != Q3SlotState::active) continue;
      // A frame lands a little early or late on a real clock: a snapshot goes with the frame
      // nearest its time, never a whole frame after it.
      if (!q3_server_snapshot_due(end, int(n), now_ms + serve.config.frame_ms / 2)) continue;
      serve.game->clients[n].ps.ping = ping_of(end.slots[n]);
      if (!q3_serve_view(serve, int(n), view)) continue;
      Q3SnapshotOut snap;
      snap.server_time = serve.time;
      snap.areas = {view.areas, size_t(view.area_bytes)};
      snap.player = &view.player;
      snap.entities = view.entities;
      q3_server_snapshot(end, int(n), snap, now_ms);
      serve.snapshots++;
      serve.entities_sent += view.entities.size();
    }
  }
  q3_host_flush(serve.host, now_us);
}

}  // namespace shooters_edge::net
