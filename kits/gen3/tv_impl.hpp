// A match's multi-view broadcast over a game's records (tv.hpp says what it holds). A game
// includes this in ONE file and instantiates the templates for its `G`.
//
// ge:summary A match's multi-view broadcast written and read over a game's records, to
// ge:summary instantiate in one file
// ge:keywords tv multi-view keyframe frame write read view audience instantiate
// ge:skill gen3 net replay
// ge:test tests/gen3_tv_test.cpp
#pragma once

#include <algorithm>
#include <string>
#include <utility>

#include "gen3/delta.hpp"
#include "gen3/tv.hpp"

namespace ge::gen3 {

namespace tv_detail {

constexpr int kKeyframe = 1, kFrame = 2, kSame = 3;
constexpr int kAudienceBits = 2, kClientBits = 6;

// The room a message is written in, kept between calls and zero again after each.
std::vector<uint8_t>& scratch();
void give_back(std::vector<uint8_t>& room, size_t used);

template <class G>
bool same_entity(const TvEntity<G>& a, const TvEntity<G>& b) {
  return a.present == b.present && a.audience == b.audience && a.client == b.client &&
         same_bits(a.state, b.state);
}

template <class G>
bool same_player(const TvPlayer<G>& a, const TvPlayer<G>& b) {
  return a.present == b.present && (!a.present || same_bits(a.state, b.state));
}

// Nothing to tell of `now` that `last` did not hold: most of the server's passes between two
// steps of the rules.
template <class G>
bool same_state(const TvState<G>& last, const TvState<G>& now) {
  if (last.server_time != now.server_time || !now.lines.empty()) return false;
  for (size_t i = 0; i < now.players.size(); i++)
    if (!same_player(last.players[i], now.players[i])) return false;
  for (size_t i = 0; i < now.entities.size(); i++)
    if (!same_entity(last.entities[i], now.entities[i])) return false;
  return last.strings == now.strings;
}

// The strings, players and entities of `now` that differ from `last` (everything set, for a
// `last` of nothing).
template <class G>
void write_body(BitWriter& w, const TvState<G>& last, const TvState<G>& now) {
  static_assert(G::kMaxClients <= (1 << kClientBits), "a client's number fits");
  using Entity = typename G::Records::Entity;
  w.write_long(now.server_time);
  for (int i = 0; i < kConfigStringsOf<typename G::Records>; i++) {
    if (now.strings[size_t(i)] == last.strings[size_t(i)]) continue;
    w.write_short(i);
    w.write_string(now.strings[size_t(i)], kBigString);
  }
  w.write_short(kConfigStringsOf<typename G::Records>);
  for (const TvLine& line : now.lines) {
    w.write_bits(1, 1);
    w.write_bits(line.client < 0 ? G::kMaxClients : line.client, kClientBits + 1);
    w.write_string(line.text, kBigString);
  }
  w.write_bits(0, 1);
  for (size_t i = 0; i < now.players.size(); i++) {
    const TvPlayer<G>& p = now.players[i];
    if (same_player(last.players[i], p)) continue;
    w.write_bits(int(i), kClientBits + 1);
    w.write_bits(p.present ? 1 : 0, 1);
    if (!p.present) continue;
    G::Records::write_player(w, last.players[i].present ? &last.players[i].state : nullptr,
                             p.state);
  }
  w.write_bits(G::kMaxClients, kClientBits + 1);
  static const Entity kNothing = {};
  for (int n = 0; n < kMaxEntitiesOf<typename G::Records> - 1; n++) {
    const TvEntity<G>& was = last.entities[size_t(n)];
    const TvEntity<G>& is = now.entities[size_t(n)];
    if (same_entity(was, is)) continue;
    Entity from = was.present ? was.state : kNothing;
    from.number = n;
    if (!is.present) {
      G::Records::write_entity(w, from, nullptr, true);
      continue;
    }
    Entity to = is.state;
    to.number = n;
    G::Records::write_entity(w, from, &to, true);
    w.write_bits(int(is.audience), kAudienceBits);
    if (is.audience != TvFor::everyone) w.write_bits(is.client, kClientBits);
  }
  w.write_bits(kEntityNoneOf<typename G::Records>, G::Records::kEntityBits);
}

template <class G>
void write(int kind, const TvState<G>& last, const TvState<G>& now, std::vector<uint8_t>& out) {
  std::vector<uint8_t>& room = scratch();
  BitWriter w{room};
  w.write_byte(kind);
  write_body(w, last, now);
  out.insert(out.end(), room.begin(), room.begin() + std::ptrdiff_t(w.size()));
  give_back(room, w.size());
}

}  // namespace tv_detail

template <class G>
void tv_write_keyframe(const TvState<G>& now, std::vector<uint8_t>& out) {
  static const TvState<G> kEmpty;
  TvState<G> whole = now;
  whole.lines.clear();  // a line is told once, in its frame
  tv_detail::write(tv_detail::kKeyframe, kEmpty, whole, out);
}

template <class G>
void tv_write_frame(const TvState<G>& last, const TvState<G>& now, std::vector<uint8_t>& out) {
  if (tv_detail::same_state(last, now)) return tv_write_same(out);
  tv_detail::write(tv_detail::kFrame, last, now, out);
}

template <class G>
bool tv_read(TvState<G>& state, std::span<const uint8_t> bytes, std::string& error) {
  using Entity = typename G::Records::Entity;
  using Player = typename G::Records::Player;
  // One plain byte: nothing changed (a coded frame is never this short).
  if (bytes.size() == 1 && bytes[0] == tv_detail::kSame) {
    state.frames++;
    state.lines.clear();
    return true;
  }
  BitReader r{bytes};
  const int kind = r.read_byte();
  if (kind != tv_detail::kKeyframe && kind != tv_detail::kFrame) {
    error = "the bytes are neither a keyframe nor a frame of the game's broadcast";
    return false;
  }
  if (kind == tv_detail::kKeyframe) state = TvState<G>{};
  state.frames++;
  state.lines.clear();
  state.server_time = r.read_long();
  for (;;) {
    const int index = r.read_short();
    if (index == kConfigStringsOf<typename G::Records>) break;
    if (index < 0 || index > kConfigStringsOf<typename G::Records> || r.run_out()) {
      error = "a string's number is out of range";
      return false;
    }
    state.strings[size_t(index)] = r.read_big_string();
  }
  while (!r.run_out() && r.read_bits(1) != 0) {
    TvLine line;
    const int client = r.read_bits(tv_detail::kClientBits + 1);
    line.client = client >= G::kMaxClients ? -1 : client;
    line.text = r.read_big_string();
    state.lines.push_back(std::move(line));
  }
  for (;;) {
    if (r.run_out()) {
      error = "the broadcast's bytes end before its players do";
      return false;
    }
    const int index = r.read_bits(tv_detail::kClientBits + 1);
    if (index >= G::kMaxClients) break;
    TvPlayer<G>& p = state.players[size_t(index)];
    if (r.read_bits(1) == 0) {
      p = TvPlayer<G>{};
      continue;
    }
    Player next = {};
    G::Records::read_player(r, p.present ? &p.state : nullptr, next);
    p.present = true;
    p.state = next;
  }
  for (;;) {
    if (r.run_out()) {
      error = "the broadcast's bytes end before its entities do";
      return false;
    }
    const int number = r.read_bits(G::Records::kEntityBits);
    if (number == kEntityNoneOf<typename G::Records>) break;
    TvEntity<G>& e = state.entities[size_t(number)];
    Entity from = e.present ? e.state : Entity{};
    from.number = number;
    Entity to = {};
    if (!G::Records::read_entity(r, from, to, number)) {
      e = TvEntity<G>{};
      continue;
    }
    e.present = true;
    e.state = to;
    e.audience = TvFor(std::min(r.read_bits(tv_detail::kAudienceBits), int(TvFor::all_but)));
    e.client =
        e.audience == TvFor::everyone ? uint8_t{0} : uint8_t(r.read_bits(tv_detail::kClientBits));
  }
  if (r.damaged) {
    error = "the broadcast's bytes are damaged";
    return false;
  }
  return true;
}

template <class G>
void tv_view(const TvState<G>& state, int player, std::vector<uint8_t>& out) {
  using Entity = typename G::Records::Entity;
  if (player < 0 || player >= int(state.players.size()) || !state.players[size_t(player)].present)
    return;
  std::vector<uint8_t>& room = tv_detail::scratch();
  BitWriter w{room};
  w.write_long(state.server_time);
  G::Records::write_player(w, nullptr, state.players[size_t(player)].state);
  static const Entity kNothing = {};
  for (int n = 0; n < kMaxEntitiesOf<typename G::Records> - 1; n++) {
    const TvEntity<G>& e = state.entities[size_t(n)];
    if (!e.present || n == player) continue;  // a player's own entity is his state
    if (e.audience == TvFor::only && e.client != player) continue;
    if (e.audience == TvFor::all_but && e.client == player) continue;
    Entity from = kNothing, to = e.state;
    from.number = to.number = n;
    G::Records::write_entity(w, from, &to, true);
  }
  w.write_bits(kEntityNoneOf<typename G::Records>, G::Records::kEntityBits);
  out.insert(out.end(), room.begin(), room.begin() + std::ptrdiff_t(w.size()));
  tv_detail::give_back(room, w.size());
}

}  // namespace ge::gen3
