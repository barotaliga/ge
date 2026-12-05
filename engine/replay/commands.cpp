// The commands track, defined: a chunk written against each player's last command and read back,
// the header's meta words, and every command of a replay file.
//
// ge:summary The commands track defined: chunks written and read, the layout's meta, a file's
// ge:summary commands
// ge:keywords commands chunk mask delta varint player-input commands_chunk read_commands
// ge:keywords stream_commands commands_meta
// ge:skill replay
// ge:test tests/replay_commands_test.cpp
#include "replay/commands.hpp"

#include <bit>
#include <cstring>

namespace ge::replay {

namespace {

void put_u(std::vector<uint8_t>& out, uint64_t v) {
  while (v >= 0x80) {
    out.push_back(static_cast<uint8_t>(v | 0x80));
    v >>= 7;
  }
  out.push_back(static_cast<uint8_t>(v));
}

void put_s(std::vector<uint8_t>& out, int64_t v) {
  put_u(out, (static_cast<uint64_t>(v) << 1) ^ static_cast<uint64_t>(v >> 63));
}

// A float as its bits XORed with the bits it had before: a view that turns a little keeps its
// sign, exponent and top mantissa bits, so the difference is a small number and a short varint.
void put_f(std::vector<uint8_t>& out, float now, float before) {
  put_u(out, std::bit_cast<uint32_t>(now) ^ std::bit_cast<uint32_t>(before));
}

struct Reader {
  std::span<const uint8_t> b;
  size_t at = 0;
  bool bad = false;
  uint64_t u() {
    uint64_t v = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      if (at >= b.size()) {
        bad = true;
        return 0;
      }
      const uint8_t c = b[at++];
      v |= static_cast<uint64_t>(c & 0x7f) << shift;
      if ((c & 0x80) == 0) return v;
    }
    bad = true;
    return 0;
  }
  int64_t s() {
    const uint64_t z = u();
    return static_cast<int64_t>(z >> 1) ^ -static_cast<int64_t>(z & 1);
  }
  uint8_t byte() {
    if (at >= b.size()) {
      bad = true;
      return 0;
    }
    return b[at++];
  }
  float f(float before) {
    const uint64_t x = u();
    if (x > 0xffffffffULL) bad = true;
    return std::bit_cast<float>(static_cast<uint32_t>(x) ^ std::bit_cast<uint32_t>(before));
  }
};

// Floats compared by their bits, so -0 and a NaN's payload are kept as written.
bool same(float a, float b) { return std::bit_cast<uint32_t>(a) == std::bit_cast<uint32_t>(b); }

// One command's changed fields gathered as they are found: each field that differs from the
// player's command before sets its bit and adds its bytes, and the mask is written ahead of them
// once every field has been asked.
struct Changes {
  uint8_t mask;
  std::vector<uint8_t>& body;
  void number(uint8_t bit, uint64_t now, uint64_t before) {
    if (now == before) return;
    mask |= bit;
    put_u(body, now);
  }
  // `count` floats under one bit: all of them written when any differs.
  void reals(uint8_t bit, const float* now, const float* before, int count) {
    bool differ = false;
    for (int i = 0; i < count; i++) differ |= !same(now[i], before[i]);
    if (!differ) return;
    mask |= bit;
    for (int i = 0; i < count; i++) put_f(body, now[i], before[i]);
  }
  // `count` numbers that belong to this command alone: written when any is not 0.
  void once(uint8_t bit, const int32_t* now, int count) {
    bool any = false;
    for (int i = 0; i < count; i++) any |= now[i] != 0;
    if (!any) return;
    mask |= bit;
    for (int i = 0; i < count; i++) put_s(body, now[i]);
  }
};

PlayerCommand& slot(CommandState& s, uint32_t player) {
  if (s.last.size() <= player) {
    s.last.resize(player + 1);
    s.seen.resize(player + 1, 0);
  }
  return s.last[player];
}

std::string get(const Meta& m, std::string_view key) {
  std::string out;
  for (const auto& [k, v] : m)
    if (k == key) out = v;
  return out;
}

}  // namespace

void commands_reset(CommandState& s) {
  s.last.clear();
  s.seen.clear();
}

void commands_chunk(CommandState& s, std::span<const PlayerCommand> commands,
                    std::vector<uint8_t>& out) {
  put_u(out, commands.size());
  Changes ch{0, s.scratch};
  for (const PlayerCommand& c : commands) {
    PlayerCommand& before = slot(s, c.player);
    ch.mask = 0;
    ch.body.clear();
    // The fields in the order the mask's bits run, which is the order a reader takes them in.
    ch.number(kCmdMsec, c.msec, before.msec);
    ch.number(kCmdButtons, c.buttons, before.buttons);
    static constexpr uint8_t kAngle[3] = {kCmdPitch, kCmdYaw, kCmdRoll};
    for (int a = 0; a < 3; a++) ch.reals(kAngle[a], &c.view[a], &before.view[a], 1);
    ch.reals(kCmdMove, c.move, before.move, 3);
    ch.once(kCmdSelect, &c.select, 1);
    ch.once(kCmdMouse, c.mouse, 2);
    put_u(out, c.player);
    out.push_back(ch.mask);
    out.insert(out.end(), ch.body.begin(), ch.body.end());
    before = c;
    s.seen[c.player] = 1;
  }
}

bool read_commands(CommandState& s, std::span<const uint8_t> chunk, std::vector<PlayerCommand>& out,
                   std::string& error) {
  Reader r{chunk};
  const size_t before = out.size();
  const uint64_t count = r.u();
  // A command is two bytes at least, so a count past half the chunk is damage, not a long list.
  if (r.bad || count > chunk.size() / 2 + 1) {
    error = "a commands chunk's count is damaged (" + std::to_string(count) + " commands in " +
            std::to_string(chunk.size()) + " bytes)";
    return false;
  }
  for (uint64_t i = 0; i < count; i++) {
    const uint64_t player = r.u();
    const uint8_t mask = r.byte();
    if (r.bad || player >= kCommandPlayers) {
      out.resize(before);
      error = r.bad ? "a commands chunk is cut short at command " + std::to_string(i) + " of " +
                          std::to_string(count)
                    : "a commands chunk names player slot " + std::to_string(player) +
                          ", past the most a chunk may (" + std::to_string(kCommandPlayers) + ")";
      return false;
    }
    PlayerCommand c = slot(s, static_cast<uint32_t>(player));
    c.player = static_cast<uint32_t>(player);
    c.select = 0;
    c.mouse[0] = c.mouse[1] = 0;
    if (mask & kCmdMsec) c.msec = static_cast<uint32_t>(r.u());
    if (mask & kCmdButtons) c.buttons = static_cast<uint32_t>(r.u());
    if (mask & kCmdPitch) c.view[0] = r.f(c.view[0]);
    if (mask & kCmdYaw) c.view[1] = r.f(c.view[1]);
    if (mask & kCmdRoll) c.view[2] = r.f(c.view[2]);
    if (mask & kCmdMove)
      for (float& m : c.move) m = r.f(m);
    if (mask & kCmdSelect) c.select = static_cast<int32_t>(r.s());
    if (mask & kCmdMouse) {
      c.mouse[0] = static_cast<int32_t>(r.s());
      c.mouse[1] = static_cast<int32_t>(r.s());
    }
    if (r.bad) {
      out.resize(before);
      error = "a commands chunk is cut short inside command " + std::to_string(i) + " of " +
              std::to_string(count);
      return false;
    }
    s.last[player] = c;
    s.seen[player] = 1;
    out.push_back(c);
  }
  return true;
}

void commands_meta(const CommandLayout& layout, Meta& meta) {
  meta.emplace_back(kCommandsBy, layout.by);
  meta.emplace_back(kCommandButtons, layout.buttons);
  meta.emplace_back(kCommandView, layout.view);
  meta.emplace_back(kCommandMove, layout.move);
}

bool commands_layout(const Meta& meta, CommandLayout& out) {
  out.by = get(meta, kCommandsBy);
  if (out.by.empty()) return false;
  out.buttons = get(meta, kCommandButtons);
  out.view = get(meta, kCommandView);
  out.move = get(meta, kCommandMove);
  return true;
}

std::string button_name(const CommandLayout& layout, int bit) {
  size_t at = 0;
  for (int i = 0; at < layout.buttons.size(); i++) {
    size_t end = layout.buttons.find(' ', at);
    if (end == std::string::npos) end = layout.buttons.size();
    if (i == bit) return layout.buttons.substr(at, end - at);
    at = end + 1;
  }
  return {};
}

bool stream_commands(std::span<const uint8_t> file, CommandLayout& layout,
                     std::vector<TimedCommand>& out, std::string& error) {
  StreamReader r;
  if (!read_stream_header(file, r, error)) return false;
  uint32_t track = 0;
  bool found = false;
  for (const TrackInfo& t : r.header.tracks)
    if (t.kind == TrackKind::commands && !found) {
      track = t.id;
      found = true;
    }
  if (!found || !commands_layout(r.header.meta, layout)) {
    error =
        "this recording holds no players' input (no commands track); a server records it "
        "with sv_demo_inputs 1 when its game hands its commands over";
    return false;
  }
  Block b;
  CommandState state;
  std::vector<PlayerCommand> got;
  std::string block_error;
  while (next_block(r, b, block_error)) {
    commands_reset(state);
    for (const Chunk& c : b.chunks) {
      if (c.track != track) continue;
      got.clear();
      if (!read_commands(state, c.bytes, got, error)) {
        error.insert(0, "block " + std::to_string(b.index) + ": ");
        return false;
      }
      for (const PlayerCommand& pc : got) out.push_back({c.time_ms, pc});
    }
  }
  return true;
}

}  // namespace ge::replay
