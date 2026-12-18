// Quake III Arena's multi-view broadcast (q3_tv.hpp).
//
// ge:summary Quake III Arena's multi-view keyframes and frames written and read, a player's view
// ge:keywords q3 tv multi-view keyframe frame write read view audience
// ge:skill net replay
#include "shooters_edge/q3/net/q3_tv.hpp"

#include <algorithm>

namespace shooters_edge::net {

namespace {

namespace gc = ge::classic;

constexpr int kKeyframe = 1, kFrame = 2, kSame = 3;
// Room for the largest keyframe: every string at its longest never happens; a level's strings,
// its players and a full list of entities come to a tenth of this.
constexpr size_t kRoom = size_t{1} << 20;
constexpr int kAudienceBits = 2, kClientBits = 6;

bool same_entity(const Q3TvEntity& a, const Q3TvEntity& b) {
  return a.present == b.present && a.audience == b.audience && a.client == b.client &&
         ge::gen3::same_bits(a.state, b.state);
}

bool same_player(const Q3TvPlayer& a, const Q3TvPlayer& b) {
  return a.present == b.present && (!a.present || ge::gen3::same_bits(a.state, b.state));
}

// Nothing to tell of `now` that `last` did not hold: most of the server's passes between two
// steps of the rules.
bool same_state(const Q3TvState& last, const Q3TvState& now) {
  if (last.server_time != now.server_time || !now.lines.empty()) return false;
  for (size_t i = 0; i < now.players.size(); i++)
    if (!same_player(last.players[i], now.players[i])) return false;
  for (size_t i = 0; i < now.entities.size(); i++)
    if (!same_entity(last.entities[i], now.entities[i])) return false;
  return last.strings == now.strings;
}

// The strings, players and entities of `now` that differ from `last` (everything set, for a
// `last` of nothing).
void write_body(ge::gen3::BitWriter& w, const Q3TvState& last, const Q3TvState& now) {
  w.write_long(now.server_time);
  for (int i = 0; i < ge::gen3::kConfigStrings; i++) {
    if (now.strings[size_t(i)] == last.strings[size_t(i)]) continue;
    w.write_short(i);
    w.write_string(now.strings[size_t(i)], ge::gen3::kBigString);
  }
  w.write_short(ge::gen3::kConfigStrings);
  for (const Q3TvLine& line : now.lines) {
    w.write_bits(1, 1);
    w.write_bits(line.client < 0 ? gc::kQ3MaxClients : line.client, kClientBits + 1);
    w.write_string(line.text, ge::gen3::kBigString);
  }
  w.write_bits(0, 1);
  for (size_t i = 0; i < now.players.size(); i++) {
    const Q3TvPlayer& p = now.players[i];
    if (same_player(last.players[i], p)) continue;
    w.write_bits(int(i), kClientBits + 1);
    w.write_bits(p.present ? 1 : 0, 1);
    if (!p.present) continue;
    q3_write_player(w, last.players[i].present ? &last.players[i].state : nullptr, p.state);
  }
  w.write_bits(gc::kQ3MaxClients, kClientBits + 1);
  static const Q3EntityState kNothing = {};
  for (int n = 0; n < kQ3MaxEntities - 1; n++) {
    const Q3TvEntity& was = last.entities[size_t(n)];
    const Q3TvEntity& is = now.entities[size_t(n)];
    if (same_entity(was, is)) continue;
    Q3EntityState from = was.present ? was.state : kNothing;
    from.number = n;
    if (!is.present) {
      q3_write_entity(w, from, nullptr, true);
      continue;
    }
    Q3EntityState to = is.state;
    to.number = n;
    q3_write_entity(w, from, &to, true);
    w.write_bits(int(is.audience), kAudienceBits);
    if (is.audience != Q3TvFor::everyone) w.write_bits(is.client, kClientBits);
  }
  w.write_bits(kQ3EntityNone, kQ3EntityBits);
}

// The room a message is written in, kept between calls and zero again after each.
std::vector<uint8_t>& scratch() {
  thread_local std::vector<uint8_t> room(kRoom);
  return room;
}
void give_back(std::vector<uint8_t>& room, size_t used) {
  std::fill_n(room.begin(), std::min(room.size(), used + 8), uint8_t{0});
}

void write(int kind, const Q3TvState& last, const Q3TvState& now, std::vector<uint8_t>& out) {
  std::vector<uint8_t>& room = scratch();
  ge::gen3::BitWriter w{room};
  w.write_byte(kind);
  write_body(w, last, now);
  out.insert(out.end(), room.begin(), room.begin() + std::ptrdiff_t(w.size()));
  give_back(room, w.size());
}

}  // namespace

void q3_tv_write_keyframe(const Q3TvState& now, std::vector<uint8_t>& out) {
  static const Q3TvState kEmpty;
  Q3TvState whole = now;
  whole.lines.clear();  // a line is told once, in its frame
  write(kKeyframe, kEmpty, whole, out);
}

void q3_tv_write_same(std::vector<uint8_t>& out) { out.push_back(uint8_t{kSame}); }

void q3_tv_write_frame(const Q3TvState& last, const Q3TvState& now, std::vector<uint8_t>& out) {
  if (same_state(last, now)) return q3_tv_write_same(out);
  write(kFrame, last, now, out);
}

bool q3_tv_read(Q3TvState& state, std::span<const uint8_t> bytes, std::string& error) {
  // One plain byte: nothing changed (a coded frame is never this short).
  if (bytes.size() == 1 && bytes[0] == kSame) {
    state.frames++;
    state.lines.clear();
    return true;
  }
  ge::gen3::BitReader r{bytes};
  const int kind = r.read_byte();
  if (kind != kKeyframe && kind != kFrame) {
    error = "the bytes are neither a keyframe nor a frame of the game's broadcast";
    return false;
  }
  if (kind == kKeyframe) state = Q3TvState{};
  state.frames++;
  state.lines.clear();
  state.server_time = r.read_long();
  for (;;) {
    const int index = r.read_short();
    if (index == ge::gen3::kConfigStrings) break;
    if (index < 0 || index > ge::gen3::kConfigStrings || r.run_out()) {
      error = "a string's number is out of range";
      return false;
    }
    state.strings[size_t(index)] = r.read_big_string();
  }
  while (!r.run_out() && r.read_bits(1) != 0) {
    Q3TvLine line;
    const int client = r.read_bits(kClientBits + 1);
    line.client = client >= gc::kQ3MaxClients ? -1 : client;
    line.text = r.read_big_string();
    state.lines.push_back(std::move(line));
  }
  for (;;) {
    if (r.run_out()) {
      error = "the broadcast's bytes end before its players do";
      return false;
    }
    const int index = r.read_bits(kClientBits + 1);
    if (index >= gc::kQ3MaxClients) break;
    Q3TvPlayer& p = state.players[size_t(index)];
    if (r.read_bits(1) == 0) {
      p = Q3TvPlayer{};
      continue;
    }
    Q3PlayerState next = {};
    q3_read_player(r, p.present ? &p.state : nullptr, next);
    p.present = true;
    p.state = next;
  }
  for (;;) {
    if (r.run_out()) {
      error = "the broadcast's bytes end before its entities do";
      return false;
    }
    const int number = r.read_bits(kQ3EntityBits);
    if (number == kQ3EntityNone) break;
    Q3TvEntity& e = state.entities[size_t(number)];
    Q3EntityState from = e.present ? e.state : Q3EntityState{};
    from.number = number;
    Q3EntityState to = {};
    if (!q3_read_entity(r, from, to, number)) {
      e = Q3TvEntity{};
      continue;
    }
    e.present = true;
    e.state = to;
    e.audience = Q3TvFor(std::min(r.read_bits(kAudienceBits), int(Q3TvFor::all_but)));
    e.client = e.audience == Q3TvFor::everyone ? uint8_t{0} : uint8_t(r.read_bits(kClientBits));
  }
  if (r.damaged) {
    error = "the broadcast's bytes are damaged";
    return false;
  }
  return true;
}

void q3_tv_view(const Q3TvState& state, int player, std::vector<uint8_t>& out) {
  if (player < 0 || player >= int(state.players.size()) || !state.players[size_t(player)].present)
    return;
  std::vector<uint8_t>& room = scratch();
  ge::gen3::BitWriter w{room};
  w.write_long(state.server_time);
  q3_write_player(w, nullptr, state.players[size_t(player)].state);
  static const Q3EntityState kNothing = {};
  for (int n = 0; n < kQ3MaxEntities - 1; n++) {
    const Q3TvEntity& e = state.entities[size_t(n)];
    if (!e.present || n == player) continue;  // a player's own entity is his state
    if (e.audience == Q3TvFor::only && e.client != player) continue;
    if (e.audience == Q3TvFor::all_but && e.client == player) continue;
    Q3EntityState from = kNothing, to = e.state;
    from.number = to.number = n;
    q3_write_entity(w, from, &to, true);
  }
  w.write_bits(kQ3EntityNone, kQ3EntityBits);
  out.insert(out.end(), room.begin(), room.begin() + std::ptrdiff_t(w.size()));
  give_back(room, w.size());
}

int q3_tv_players(const Q3TvState& state) {
  int most = 0;
  for (size_t i = 0; i < state.players.size(); i++)
    if (state.players[i].present) most = int(i) + 1;
  return most;
}

}  // namespace shooters_edge::net
