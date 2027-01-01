// A match served (serve.hpp): the templates, included by the one file of a game that holds its
// rules' calls.
//
// ge:summary A match served: the templates behind serve.hpp, for a game to instantiate
// ge:keywords serve serve-impl served-match
// ge:skill gen3 net
// ge:test tests/shooters_edge_q3_serve_test.cpp
#pragma once

#include <algorithm>
#include <concepts>
#include <cstdio>
#include <cstdlib>

#include "gen3/oob.hpp"
#include "gen3/serve.hpp"
#include "gen3/server_end_impl.hpp"
#include "gen3/text.hpp"
#include "net/address.hpp"

namespace ge::gen3 {

namespace serve_detail {

inline constexpr int32_t kSettleMs = 100;
inline constexpr int kSettleFrames = 3;
inline constexpr int32_t kUsualRestartWaitS = 5;

inline std::vector<std::string_view> words_of(const std::vector<std::string>& owned) {
  return {owned.begin(), owned.end()};
}

}  // namespace serve_detail

template <class G>
int32_t serve_ping(const ServerSlot<G>& slot) {
  int64_t total = 0;
  int count = 0;
  for (const auto& f : slot.frames) {
    if (f.acknowledged_ms < 0 || f.message < 0) continue;
    total += f.acknowledged_ms - f.sent_ms;
    count++;
  }
  if (count == 0) return 999;
  return std::clamp(int32_t(total / count), 0, 999);
}

template <class D, class G, class Text>
void Serve<D, G, Text>::run_frame(int32_t step_ms) {
  time += step_ms;
  d().rules_frame(time);
  frames++;
}

template <class D, class G, class Text>
std::string Serve<D, G, Text>::serve_server_info() const {
  std::string browser;
  const auto pair = [&](std::string_view key, std::string_view value) {
    serve_pair(browser, key, value);
  };
  const D& self = d();
  pair("sv_hostname", self.config.host_name);
  pair("mapname", map_name);
  self.rules_info_pairs(browser);
  // The end's own limits, as a browser shows them.
  const auto& end = self.serve_end();
  const ServerConfig& limits = end.config;
  pair("sv_privateClients", std::to_string(limits.private_clients));
  pair("sv_maxRate", std::to_string(limits.max_rate));
  pair("sv_minPing", std::to_string(limits.min_ping));
  pair("sv_maxPing", std::to_string(limits.max_ping));
  pair("sv_floodProtect", limits.flood_protect ? "1" : "0");
  pair("sv_allowDownload", end.packs.sends ? "1" : "0");
  // An info string's own marks cannot sit in a value: they are left out of the words.
  std::string words;
  for (const char c : self.config.keywords)
    if (c != '\\' && c != '"' && c != ';') words += c;
  if (!words.empty()) pair("sv_keywords", words);
  if (!self.config.version.empty()) pair("version", self.config.version);
  return browser;
}

template <class D, class G, class Text>
void Serve<D, G, Text>::write_own_strings(bool tell) {
  auto& end = d().serve_end();
  std::string browser = serve_server_info();
  std::string system = "\\sv_serverid\\" + std::to_string(end.server_id);
  packs_tell(end.packs, system);
  d().rules_system_pairs(system);
  char speed[32];
  std::snprintf(speed, sizeof speed, "%g", timescale);
  system += "\\timescale\\" + std::string(speed);
  if (tell) {
    // A player the rules keep from it is not told the server info's changes.
    uint64_t not_to = 0;
    for (int n = 0; n < d().rules_seats() && n < 64; n++)
      if (d().rules_no_info(n)) not_to |= uint64_t{1} << n;
    server_set_string(end, kServeServerInfo, browser, not_to);
    server_set_string(end, kServeSystemInfo, system);
  } else {
    end.game.strings[kServeServerInfo] = std::move(browser);
    end.game.strings[kServeSystemInfo] = std::move(system);
  }
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_carry() {
  auto& end = d().serve_end();
  auto& changed = d().rules_changed();
  for (const int32_t index : changed) {
    if (index == kServeServerInfo || index == kServeSystemInfo) continue;
    server_set_string(end, index, d().rules_text(index));
  }
  changed.clear();
  auto& out = d().rules_out();
  for (const auto& text : out) server_command(end, text.client, text.text);
  if (keep_told) told.insert(told.end(), out.begin(), out.end());
  out.clear();
  d().rules_out_read();
  auto& doors = d().rules_doors();
  for (const auto& door : doors) {
    // Where the door is now: its two areas are the ones it joins.
    ge::shooter::Vec3f lo, hi;
    d().rules_bounds(door.entity, lo, hi);
    const SightReach at = sight_reach(sight, lo, hi);
    if (at.area2 >= 0) sight_join(sight, at.area, at.area2, door.open);
  }
  doors.clear();
  auto& drops = d().rules_drops();
  for (const auto& drop : drops) server_drop(end, drop.client, drop.text);
  drops.clear();
  std::string& said = d().rules_printed();
  printed += said;
  said.clear();
  const std::string& broke = d().rules_fault();
  if (!broke.empty() && fault.empty()) {
    fault = broke;
    running = false;
  }
}

// A RESTART ASKED BY NAME, with the seconds until it (5 when none are named): everyone sees the
// count on the warm-up's clock first, and the match starts again when it runs out. No seconds, or
// a server whose matches open with a warm-up of their own, restarts at once; one asked while
// another waits is dropped.
template <class D, class G, class Text>
void Serve<D, G, Text>::ask_restart(const std::vector<std::string>& words) {
  if (restart_at != 0) return;
  const int32_t wait_s = words.size() > 1 ? std::max(0, std::atoi(words[1].c_str()))
                                          : serve_detail::kUsualRestartWaitS;
  if (wait_s == 0 || d().rules_warmup_opens()) return serve_restart();
  restart_at = time + wait_s * 1000;
  d().rules_warmup_until(restart_at);
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_run_console() {
  auto& queued = d().rules_console_lines();
  std::vector<std::string> lines = std::move(queued);
  queued.clear();
  for (std::string& line : lines) {
    std::vector<std::string> words;
    line_words(line, words);
    if (!words.empty() && same_word(words[0], "map_restart")) {
      if (running) ask_restart(words);
    } else if (!d().rules_console_line(line, words)) {
      asked.push_back(std::move(line));
    }
  }
}

// The rules hear of a client that asks in: the info with its address, and their answer.
template <class D, class G, class Text>
std::string Serve<D, G, Text>::ask_in(int slot, const std::string& info, bool first_time) {
  if (slot < 0 || slot >= d().rules_seats()) return "Server is full.";
  if (d().rules_has(slot)) {
    // The same client connecting again: the old one leaves first, and the end's word of that,
    // still on its way, is not passed on a second time.
    d().rules_gone(slot);
    forget_drop[size_t(slot)]++;
  }
  std::string with_address = info;
  packet_info_set(with_address, "ip",
                  ge::net::to_string(d().serve_end().slots[size_t(slot)].address));
  return d().rules_connect(slot, std::move(with_address), first_time);
}

template <class D, class G, class Text>
void Serve<D, G, Text>::take_events() {
  auto& end = d().serve_end();
  auto events = std::move(end.events);
  end.events.clear();
  for (auto& e : events) {
    const int n = e.slot;
    const bool known = running && n >= 0 && n < d().rules_seats() && d().rules_has(n);
    switch (e.kind) {
      case EventKind::connected:
        break;  // put to the rules when it came (the end's `admit`)
      case EventKind::info_changed:
        if (!known) break;
        packet_info_set(e.text, "ip", ge::net::to_string(end.slots[size_t(n)].address));
        d().rules_info(n, std::move(e.text));
        break;
      case EventKind::began:
        if (!known) break;
        d().rules_begin(
            n, n < 64 && ((resume_left >> n) & 1U) != 0 ? ServeBegin::resumed : ServeBegin::first);
        if (n < 64) resume_left &= ~(uint64_t{1} << n);
        d().rules_move(n, e.move, commands);
        break;
      case EventKind::move:
        if (known) d().rules_move(n, e.move, commands);
        break;
      case EventKind::command: {
        if (!known) break;
        std::vector<std::string> owned;
        line_words(e.text, owned);
        if (!owned.empty() && owned[0] == "menupause") {  // the window's own word, never the rules'
          if (this_machine(end.slots[size_t(n)].address))
            held_by = owned.size() > 1 && owned[1] != "0" ? n : (held_by == n ? -1 : held_by);
          break;
        }
        const std::vector<std::string_view> words = serve_detail::words_of(owned);
        if (!words.empty()) d().rules_words(n, words);
        break;
      }
      case EventKind::tail:
        if constexpr (requires { d().rules_tail(n, e.text); })
          if (known) d().rules_tail(n, e.text);
        break;
      case EventKind::dropped:
        if (n >= 0 && size_t(n) < forget_drop.size() && forget_drop[size_t(n)] > 0) {
          forget_drop[size_t(n)]--;
          break;
        }
        if (known) d().rules_gone(n);
        break;
    }
    // A command may end the match or change the level under the events still to come.
    serve_carry();
  }
}

// THE MENU'S PAUSE as a game of one's own has it: the match stands while the one who asked is
// the only person in (seated players are none); anyone else in, and it runs.
template <class D, class G, class Text>
void Serve<D, G, Text>::hold_for_menu() {
  const auto& slots = d().serve_end().slots;
  if (held_by >= 0 &&
      (size_t(held_by) >= slots.size() || slots[size_t(held_by)].state < SlotState::connected))
    held_by = -1;  // gone: nobody holds it
  int people = 0;
  for (const auto& slot : slots) people += slot.state >= SlotState::connected ? 1 : 0;
  paused = running && held_by >= 0 && people <= 1;
}

template <class D, class G, class Text>
const SightReach& Serve<D, G, Text>::reach_of(int number) {
  const int32_t links = d().rules_link_count(number);
  ge::shooter::Vec3f lo, hi;
  d().rules_bounds(number, lo, hi);
  const auto same = [](const ge::shooter::Vec3f& a, const ge::shooter::Vec3f& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
  };
  auto& box = reach_box[size_t(number)];
  if (reach_link[size_t(number)] != links || !same(box[0], lo) || !same(box[1], hi)) {
    reach_link[size_t(number)] = links;
    box = {lo, hi};
    reach[size_t(number)] = sight_reach(sight, lo, hi);
  }
  return reach[size_t(number)];
}

// The game state the end keeps for clients to come: every numbered text, and each linked
// entity's state as its number's baseline (an empty one for the rest).
template <class D, class G, class Text>
void Serve<D, G, Text>::fill_game_state() {
  auto& state = d().serve_end().game;
  for (size_t i = 0; i < state.strings.size(); i++) state.strings[i] = d().rules_text(int32_t(i));
  d().rules_changed().clear();
  using Entity = typename G::Records::Entity;
  std::fill(state.baselines.begin(), state.baselines.end(), Entity{});
  const int count = d().rules_entity_max();
  for (int number = 0; number < count; number++) {
    if (!d().rules_linked(number)) continue;
    Entity& base = state.baselines[size_t(number)];
    base = d().rules_state(number);
    base.number = number;
  }
}

// The rules started (or started again) at the clock, settled, with the clients in told.
template <class D, class G, class Text>
bool Serve<D, G, Text>::start_rules(bool restart) {
  starts++;
  d().rules_start(restart, d().config.seed + starts, serve_server_info());
  std::fill(reach_link.begin(), reach_link.end(), -1);
  sight_start(sight, sight.map);
  for (int i = 0; i < serve_detail::kSettleFrames; i++) run_frame(serve_detail::kSettleMs);
  serve_carry();
  return fault.empty() && d().rules_fault().empty();
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_open(int max_entities, int max_clients) {
  reach.assign(size_t(max_entities), {});
  reach_link.assign(size_t(max_entities), -1);
  reach_box.assign(size_t(max_entities), {});
  forget_drop.assign(size_t(max_clients), 0);
  d().serve_admit() = [this](int slot, const std::string& info) -> std::string {
    if (!running) return "The server is between maps. Try again in a moment.";
    std::string why = ask_in(slot, info, true);
    serve_carry();
    return why;
  };
}

template <class D, class G, class Text>
bool Serve<D, G, Text>::serve_level(std::string_view name, std::string_view text,
                                    const ge::bsp::Map* map) {
  return level_from(name, text, map, false);
}

template <class D, class G, class Text>
bool Serve<D, G, Text>::serve_level_resumed(std::string_view name, std::string_view text,
                                            const ge::bsp::Map* map) {
  return level_from(name, text, map, true);
}

template <class D, class G, class Text>
bool Serve<D, G, Text>::level_from(std::string_view name, std::string_view text,
                                   const ge::bsp::Map* map, bool resumed) {
  auto& end = d().serve_end();
  if (running) d().rules_end();
  running = false;
  restart_at = 0;
  fault.clear();
  map_name = name;
  entities = text;
  sight.map = map;
  d().rules_fault().clear();
  resume_left = 0;
  if (!start_rules(false)) {
    if (fault.empty()) fault = d().rules_fault();
    return false;
  }
  if (resumed) {
    // The save laid over the settled level, the clock moved to its time: the one jump it makes.
    int32_t saved_ms = time;
    if constexpr (requires(D& game, int32_t& ms) {
                    { game.rules_restore(ms) } -> std::convertible_to<bool>;
                  }) {
      if (!d().rules_restore(saved_ms)) {
        if (fault.empty())
          fault = d().rules_fault().empty() ? "the save could not be restored" : d().rules_fault();
        return false;
      }
    } else {
      fault = "this game keeps no saves: a level cannot be resumed from one";
      return false;
    }
    time = saved_ms;
    std::fill(reach_link.begin(), reach_link.end(), -1);
    serve_carry();
    resume_left = ~uint64_t{0};
  }
  fill_game_state();
  // Whoever is in comes along; the rules may no longer want one.
  running = true;
  for (size_t n = 0; n < end.slots.size(); n++) {
    if (end.slots[n].state < SlotState::connected) continue;
    d().rules_forget(int(n));
    const std::string why = ask_in(int(n), end.slots[n].info, false);
    if (!why.empty()) server_drop(end, int(n), why);
  }
  if (rejoin) rejoin(false);
  run_frame(serve_detail::kSettleMs);
  server_level(end, next_id++);
  write_own_strings(false);
  // Texts the last frame changed are in the game state already.
  auto& changed = d().rules_changed();
  for (const int32_t index : changed)
    if (index != kServeServerInfo && index != kServeSystemInfo)
      end.game.strings[size_t(index)] = d().rules_text(index);
  changed.clear();
  serve_carry();
  return running;
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_restart() {
  if (!running) return;
  restart_at = 0;
  resume_left = 0;
  auto& end = d().serve_end();
  d().rules_end();
  server_restart(end, next_id++);
  restarts++;
  if (!start_rules(true)) return;
  for (size_t n = 0; n < end.slots.size(); n++) {
    auto& slot = end.slots[n];
    if (slot.state < SlotState::connected) continue;
    server_command(end, int(n), "map_restart\n");
    d().rules_forget(int(n));
    const std::string why = ask_in(int(n), slot.info, false);
    if (!why.empty()) {
      server_drop(end, int(n), why);
      continue;
    }
    if (slot.state == SlotState::active) {
      d().rules_begin(int(n), ServeBegin::again);
      d().rules_move(int(n), slot.last_move, commands);
    }
  }
  if (rejoin) rejoin(true);
  run_frame(serve_detail::kSettleMs);
  write_own_strings(true);
  serve_carry();
}

template <class D, class G, class Text>
ge::server::LobbyPhase Serve<D, G, Text>::serve_phase() const {
  if (!running) return ge::server::LobbyPhase::warmup;
  return d().rules_phase();
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_settings_told() {
  if (running) write_own_strings(true);  // a text that did not move is not told
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_console(std::string_view line) {
  std::vector<std::string> owned;
  line_words(line, owned);
  if (owned.empty()) return;
  if (same_word(owned[0], "map_restart")) {
    if (running) ask_restart(owned);
    return;
  }
  if (!running) return;
  const std::vector<std::string_view> words = serve_detail::words_of(owned);
  if (!d().rules_console(words)) asked.emplace_back(line);
  serve_carry();
  serve_run_console();
}

template <class D, class G, class Text>
bool Serve<D, G, Text>::serve_view(int slot, View& view) {
  if (!running || slot < 0 || slot >= d().rules_seats() || !d().rules_has(slot)) return false;
  view.player = d().rules_player(slot);
  view.entities.clear();
  // The player the state is of: his own entity is never sent, his client rebuilds it.
  const PickEye first = d().rules_eye(view.player);
  const auto read = [this](int32_t n) { return d().rules_pick(n); };
  const SightLook look{sight, [this](int32_t n) -> const SightReach& { return reach_of(n); }};
  sight_pick(D::kPick, first, d().rules_entity_count(), read, look, view.areas, picked);
  view.eyes = picked.eyes;
  view.area_bytes = picked.area_bytes;
  entities_kept_back += picked.kept_back;
  for (const int32_t n : picked.numbers) {
    auto& state = d().rules_state(n);
    state.number = n;
    view.entities.push_back(state);
    // Sent though not seen: the game marks the copy (not drawn; its events and sounds still play).
    if constexpr (requires(D& game, typename G::Records::Entity& copy) {
                    game.rules_unseen(copy);
                  }) {
      if (std::binary_search(picked.unseen.begin(), picked.unseen.end(), n))
        d().rules_unseen(view.entities.back());
    }
  }
  return true;
}

// Each spectator's share of the frame's commands, for his next snapshot.
template <class D, class G, class Text>
void Serve<D, G, Text>::hear_watched(bool stepped) {
  if constexpr (requires(D& game) { game.rules_watches(0); }) {
    auto& end = d().serve_end();
    watched.resize(end.slots.size());
    for (size_t n = 0; n < end.slots.size(); n++) {
      if (end.slots[n].state != SlotState::active) {
        watched[n] = {};
        continue;
      }
      const int of = d().rules_watches(int(n));
      if (!ge::replay::may_watch_commands(
              of >= 0, packet_info_value(end.slots[n].info, ge::replay::kAskCommands) == "1",
              tell_watched))
        continue;
      watched[n].follow(uint32_t(of));
      watched[n].add(commands);
      if (stepped) watched[n].add(d().rules_more_commands());
    }
  }
}

template <class D, class G, class Text>
void Serve<D, G, Text>::serve_frame(int64_t now_us) {
  auto& end = d().serve_end();
  const int32_t now_ms = int32_t(now_us / 1000);
  const int64_t passed_us = last_us < 0 ? 0 : now_us - last_us;
  last_us = now_us;
  commands.clear();
  // What a browser's status ask is told of each client, as the rules hold it now. A seated player
  // is told too, by its name, at a ping of 0.
  if (running)
    for (size_t n = 0; n < end.slots.size() && int(n) < d().rules_seats(); n++) {
      const bool bot = n < 64 && ((end.bots >> n) & 1U) != 0;
      if (end.slots[n].state < SlotState::connected && !bot) continue;
      end.slots[n].score = d().rules_score(int(n));
      end.slots[n].ping = bot ? 0 : serve_ping(end.slots[n]);
      if (bot) end.slots[n].name = d().rules_name(int(n));
    }
  d().pump_in(now_us);
  if (!running) {
    end.events.clear();
    d().pump_out(now_us);
    return;
  }
  take_events();
  serve_run_console();
  hold_for_menu();

  // The clock that passed is kept whole: a caller's passes of a millisecond and a bit each must
  // not lose the bit.
  const int32_t frame_ms = d().config.frame_ms;
  const int64_t frame_us = int64_t(frame_ms) * 1000;
  const bool stands = resting || paused;
  if (!stands) residual_us += passed_us;  // resting or paused, the clock stands
  bool stepped = false;
  while (running && !stands && residual_us >= frame_us) {
    residual_us -= frame_us;
    run_frame(frame_ms);
    if (restart_at != 0 && time > restart_at) serve_restart();
    serve_carry();
    serve_run_console();
    stepped = true;
    if (const int phase = int(serve_phase()); phase != phase_told) {
      phase_told = phase;
      write_own_strings(true);  // the server info's `status` told as the phase moves
    }
  }
  if (running) hear_watched(stepped);  // each pass: `commands` holds one pass's
  if (stepped && running) {
    View view;
    std::vector<uint8_t> packet;
    for (size_t n = 0; n < end.slots.size(); n++) {
      if (end.slots[n].state != SlotState::active) continue;
      // A frame lands a little early or late on a real clock: a snapshot goes with the frame
      // nearest its time, never a whole frame after it.
      if (!server_snapshot_due(end, int(n), now_ms + frame_ms / 2)) continue;
      d().rules_set_ping(int(n), serve_ping(end.slots[n]));
      if (!serve_view(int(n), view)) continue;
      SnapshotOut<typename G::Records> snap;
      snap.server_time = time;
      snap.areas = {view.areas, size_t(view.area_bytes)};
      snap.player = &view.player;
      snap.entities = view.entities;
      packet.clear();
      if (n < watched.size() && watched[n].packet(packet)) snap.watched = packet;
      server_snapshot(end, int(n), snap, now_ms);
      snapshots++;
      entities_sent += view.entities.size();
    }
  }
  d().pump_out(now_us);
}

}  // namespace ge::gen3
