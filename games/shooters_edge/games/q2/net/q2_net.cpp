// Quake II's live protocol, both ends' share (q2_net.hpp).
//
// ge:summary Quake II's moves, their checksum and the out-of-band words
// ge:keywords q2 move usercmd delta checksum crc16 out-of-band words
// ge:skill net shooter
// ge:test tests/shooters_edge_q2_net_test.cpp
#include "shooters_edge/games/q2/net/q2_net.hpp"

#include <cstring>

#include "shooters_edge/net/protocol.hpp"

namespace shooters_edge::net {

namespace {

// A view angle in degrees as 65536ths of a turn, truncated toward zero, its low 16 bits.
int16_t turn16(float deg) {
  const auto v = static_cast<int32_t>(static_cast<double>(deg) * (65536.0 / 360.0));
  return static_cast<int16_t>(static_cast<uint16_t>(static_cast<uint32_t>(v) & 0xFFFFu));
}
float degrees(int16_t a) { return static_cast<float>(a) * (360.0f / 65536.0f); }

}  // namespace

Q2Cmd q2_cmd(const sh::MoveCmd& c) {
  Q2Cmd s;
  s.angles[0] = turn16(c.angles.x);
  s.angles[1] = turn16(c.angles.y);
  s.angles[2] = turn16(c.angles.z);
  s.forward = c.forward;
  s.side = c.side;
  s.up = c.up;
  s.buttons = c.buttons;
  s.impulse = c.impulse;
  s.msec = c.msec;
  return s;
}

sh::MoveCmd move_cmd(const Q2Cmd& s) {
  sh::MoveCmd c;
  c.angles = {degrees(s.angles[0]), degrees(s.angles[1]), degrees(s.angles[2])};
  c.forward = s.forward;
  c.side = s.side;
  c.up = s.up;
  c.buttons = s.buttons;
  c.impulse = s.impulse;
  c.msec = s.msec;
  return c;
}

namespace {

// THE COMMAND'S FIELDS THAT TRAVEL ONLY WHEN CHANGED, in the wire's order: the bit that says so,
// whether the field is a short (else a byte), and the field itself.
struct CmdField {
  uint8_t bit;
  bool wide;
  int (*get)(const Q2Cmd&);
  void (*set)(Q2Cmd&, int);
};
constexpr CmdField kCmdFields[] = {
    {kSqCmPitch, true, [](const Q2Cmd& c) { return int{c.angles[0]}; },
     [](Q2Cmd& c, int v) { c.angles[0] = static_cast<int16_t>(v); }},
    {kSqCmYaw, true, [](const Q2Cmd& c) { return int{c.angles[1]}; },
     [](Q2Cmd& c, int v) { c.angles[1] = static_cast<int16_t>(v); }},
    {kSqCmRoll, true, [](const Q2Cmd& c) { return int{c.angles[2]}; },
     [](Q2Cmd& c, int v) { c.angles[2] = static_cast<int16_t>(v); }},
    {kSqCmForward, true, [](const Q2Cmd& c) { return int{c.forward}; },
     [](Q2Cmd& c, int v) { c.forward = static_cast<int16_t>(v); }},
    {kSqCmSide, true, [](const Q2Cmd& c) { return int{c.side}; },
     [](Q2Cmd& c, int v) { c.side = static_cast<int16_t>(v); }},
    {kSqCmUp, true, [](const Q2Cmd& c) { return int{c.up}; },
     [](Q2Cmd& c, int v) { c.up = static_cast<int16_t>(v); }},
    {kSqCmButtons, false, [](const Q2Cmd& c) { return int{c.buttons}; },
     [](Q2Cmd& c, int v) { c.buttons = static_cast<uint8_t>(v); }},
    {kSqCmImpulse, false, [](const Q2Cmd& c) { return int{c.impulse}; },
     [](Q2Cmd& c, int v) { c.impulse = static_cast<uint8_t>(v); }},
};

}  // namespace

void write_q2_cmd(gn::Writer& w, const Q2Cmd& from, const Q2Cmd& to) {
  uint8_t changed = 0;
  for (const CmdField& f : kCmdFields)
    if (f.get(to) != f.get(from)) changed |= f.bit;
  write_byte(w, changed);
  for (const CmdField& f : kCmdFields) {
    if ((changed & f.bit) == 0) continue;
    if (f.wide)
      write_short(w, f.get(to));
    else
      write_byte(w, f.get(to));
  }
  write_byte(w, to.msec);
  write_byte(w, to.light);
}

Q2Cmd read_q2_cmd(gn::Reader& r, const Q2Cmd& from) {
  Q2Cmd to = from;
  const int changed = read_byte(r);
  for (const CmdField& f : kCmdFields)
    if ((changed & f.bit) != 0) f.set(to, f.wide ? read_short(r) : read_byte(r));
  to.msec = static_cast<uint8_t>(read_byte(r));
  to.light = static_cast<uint8_t>(read_byte(r));
  return to;
}

uint8_t q2_move_checksum(const uint8_t* body, size_t size, uint32_t sequence) {
  const size_t n = size < static_cast<size_t>(kQ2ChecksumCovered) ? size : kQ2ChecksumCovered;
  uint8_t buf[kQ2ChecksumCovered + 4];
  if (n) std::memcpy(buf, body, n);
  std::memcpy(buf + n, kQ2ChecksumTable + (sequence % 1020u), 4);
  uint32_t sum = 0;
  for (size_t i = 0; i < n + 4; i++) sum += buf[i];
  return static_cast<uint8_t>((crc16(buf, n + 4) ^ sum) & 0xFFu);
}

void write_q2_move(gn::Writer& w, int32_t frame, const Q2Cmd cmds[3], uint32_t sequence) {
  write_byte(w, kClcMove);
  const size_t at = w.size;
  write_byte(w, 0);  // the checksum, filled below
  write_long(w, frame);
  const Q2Cmd zero;
  write_q2_cmd(w, zero, cmds[0]);
  write_q2_cmd(w, cmds[0], cmds[1]);
  write_q2_cmd(w, cmds[1], cmds[2]);
  if (w.overflow) return;
  w.data[at] = q2_move_checksum(w.data + at + 1, w.size - at - 1, sequence);
}

bool read_q2_move(gn::Reader& r, uint32_t sequence, Q2Move& out) {
  const size_t start = r.at;
  const int checksum = read_byte(r);
  out.frame = read_long(r);
  const Q2Cmd zero;
  out.cmds[0] = read_q2_cmd(r, zero);
  out.cmds[1] = read_q2_cmd(r, out.cmds[0]);
  out.cmds[2] = read_q2_cmd(r, out.cmds[1]);
  if (r.bad) return false;
  out.checksum_ok = q2_move_checksum(r.data + start + 1, r.at - start - 1, sequence) == checksum;
  return true;
}

std::vector<std::string> q2_words(const std::string& line) {
  std::vector<std::string> words;
  size_t i = 0;
  while (i < line.size()) {
    while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) i++;
    if (i >= line.size() || line[i] == '\n') break;
    std::string w;
    if (line[i] == '"') {
      i++;
      while (i < line.size() && line[i] != '"' && line[i] != '\n') w += line[i++];
      if (i < line.size() && line[i] == '"') i++;
    } else {
      while (i < line.size() && line[i] != ' ' && line[i] != '\t' && line[i] != '\n')
        w += line[i++];
    }
    words.push_back(std::move(w));
  }
  return words;
}

std::string q2_oob_text(const uint8_t* data, size_t size) {
  std::string t;
  for (size_t i = 4; i < size && data[i] != 0; i++) t += static_cast<char>(data[i]);
  return t;
}

std::vector<uint8_t> q2_oob(const std::string& text) {
  std::vector<uint8_t> b = {0xFF, 0xFF, 0xFF, 0xFF};
  b.insert(b.end(), text.begin(), text.end());
  return b;
}

}  // namespace shooters_edge::net
