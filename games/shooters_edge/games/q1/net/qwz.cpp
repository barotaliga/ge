// A `.qwz` read record by record (qwz.hpp): the clock, the player's commands, and the packets.
//
// ge:summary The records of a .qwz recording: commands, clock, plain packets, coded packets
// ge:keywords qwz qwz_unpack is_qwz demo-record usercmd clock sequence
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_qwz_test.cpp
#include "shooters_edge/games/q1/net/qwz.hpp"

#include <array>
#include <bit>
#include <cstddef>

#include "shooters_edge/games/q1/net/qwz_coder.hpp"
#include "shooters_edge/games/q1/net/qwz_packet.hpp"
#include "shooters_edge/games/q1/net/qwz_state.hpp"

namespace shooters_edge::net {

namespace {

// What kind of record comes next: half of them commands, nearly all the others packets. The same in
// every file, so it stands here.
enum Record : uint8_t { kCommand, kPacket, kSequence, kEnd };
constexpr std::array<uint32_t, 4> kRecords = {0x80000000u, 0xfffffc00u, 0xfffffe00u, 0xffffffffu};

constexpr size_t kRowCommandMask = 224, kRowCommand = 226, kRowButtons = 238, kRowImpulse = 239;
constexpr size_t kRowMsec = 240, kRowClock = 241, kRowStep = 242, kRowPlain = 131;

// The largest recording written back: a small damaged file must not ask for all the memory.
constexpr size_t kMost = size_t{1} << 28;

class Recording {
 public:
  Recording(std::span<const uint8_t> file, const QizmoFiles& files, std::vector<uint8_t>& out)
      : in_(file), files_(files), memory_(files), out_(out) {}

  // Whether the recording's clock ever moved: a file that breaks off before holds only the map's
  // loading, which is nothing to watch.
  bool begun() const { return now_ > 0; }

  // Record by record to the end. What the last one left half written is taken back.
  void read(std::string& error) {
    for (;;) {
      const size_t whole = out_.size();
      const uint32_t kind = in_.symbol(kRecords);
      if (kind == kEnd && !in_.overrun()) return;
      long_word(std::bit_cast<uint32_t>(static_cast<float>(now_ / 1000.0)));
      byte(kind);
      bool ended = false;
      if (kind == kCommand) command();
      if (kind == kSequence) sequence();
      if (kind == kPacket) ended = !packet(error);
      if (in_.overrun() && error.empty()) error = "the file ends before the recording does";
      if (out_.size() > kMost) error = "it unpacks to more than any recording holds";
      if (ended || !error.empty()) {
        out_.resize(whole);
        return;
      }
    }
  }

 private:
  uint8_t next(size_t row) { return static_cast<uint8_t>(in_.symbol(files_.rows[row])); }
  void byte(uint32_t v) { out_.push_back(static_cast<uint8_t>(v)); }
  void word(uint32_t v) {
    byte(v);
    byte(v >> 8);
  }
  void long_word(uint32_t v) {
    word(v);
    word(v >> 16);
  }

  // A command: the three angles by how fast they turn, the rest by what changed.
  void command() {
    const uint32_t low = next(kRowCommandMask);
    mask_ = (mask_ & 0x203f) ^ (low | uint32_t{next(kRowCommandMask + 1)} << 8);
    for (size_t i = 0; i < numbers_.size(); i++) {
      int d = 0;
      if (mask_ >> (2 * i) & 1) d += static_cast<int8_t>(next(kRowCommand + 2 * i));
      if (mask_ >> (2 * i) & 2) d += next(kRowCommand + 2 * i + 1) << 8;
      if (i < turning_.size()) {
        turning_[i] += static_cast<uint16_t>(d);
        d = turning_[i];
      }
      numbers_[i] += static_cast<uint16_t>(d);
    }
    if (mask_ & 0x1000) buttons_ ^= next(kRowButtons);
    if (mask_ & 0x2000) msec_ += next(kRowMsec);
    if (mask_ & 0x4000) impulse_ = next(kRowImpulse);

    const auto angles = [&] {
      for (size_t i = 0; i < turning_.size(); i++)
        long_word(std::bit_cast<uint32_t>(static_cast<int16_t>(numbers_[i]) * (360.0f / 65536)));
    };
    long_word(msec_);  // and three bytes of nothing
    angles();
    for (size_t i = turning_.size(); i < numbers_.size(); i++) word(numbers_[i]);
    byte(buttons_);
    byte(impulse_);
    angles();

    memory_.command_sent(msec_);
    step_ += next(kRowClock);
    now_ += step_;
  }

  void sequence() {
    uint32_t place = 0;
    for (int i = 0; i < 8; i++) {
      const uint8_t v = next(kRowPlain);
      byte(v);
      if (i < 4) place |= uint32_t{v} << (8 * i);
    }
    memory_.command_sequence = place;
    memory_.remap();
  }

  // False at the packet that ends the recording, or at a damaged one (`error`).
  bool packet(std::string& error) {
    const uint32_t step = next(kRowStep);
    std::vector<uint8_t> said;
    if (step == 0) {
      const size_t low = next(kRowPlain), size = low | size_t{next(kRowPlain)} << 8;
      said.resize(size);
      for (uint8_t& b : said) b = next(kRowPlain);
      if (in_.overrun()) return true;  // told by the caller
      if (size >= 8) {
        const uint32_t number =
            said[0] | uint32_t{said[1]} << 8 | uint32_t{said[2]} << 16 | uint32_t{said[3]} << 24;
        if (number != 0xffffffffu) {  // not one from outside the game
          sequence_ = number;
          if (!memory_.learn(said, error)) return false;
        }
      }
    } else {
      sequence_ = (sequence_ + step) & 0x7fffffff;
      const qwz::PacketEnd end = qwz::read_packet(in_, files_, memory_, sequence_, said, error);
      if (end == qwz::PacketEnd::damaged) return false;
      // Numbers skipped and nothing told: how Qizmo closed a recording whose last packets it let
      // go.
      if (end == qwz::PacketEnd::lone && step > 1) return false;
    }
    long_word(static_cast<uint32_t>(said.size()));
    out_.insert(out_.end(), said.begin(), said.end());
    return true;
  }

  qwz::SymbolReader in_;
  const QizmoFiles& files_;
  qwz::Memory memory_;
  std::vector<uint8_t>& out_;

  uint32_t now_ = 0;  // ms
  uint8_t step_ = 0;
  uint32_t sequence_ = 0;

  uint32_t mask_ = 0;
  std::array<uint16_t, 6> numbers_{};  // pitch, yaw, roll, forward, side, up
  std::array<uint16_t, 3> turning_{};
  uint8_t buttons_ = 0, msec_ = 0, impulse_ = 8;
};

}  // namespace

bool is_qwz(std::span<const uint8_t> b) {
  // The first record is a packet kept as it came: that is this far into the coder's range.
  if (b.size() < 16 || b[0] != 0x80 || b[1] > 8) return false;
  const auto none = [&](size_t i) { return b[i] == 0 && b[i + 1] == 0; };
  // A length or a number would go on with zeros there; a .qwd with its record's kind.
  if (none(2) || none(4) || none(6)) return false;
  return !(b[4] <= 2 && none(7));
}

bool qwz_unpack(std::span<const uint8_t> file, const QizmoFiles& files, std::vector<uint8_t>& out,
                std::string& error) {
  out.clear();
  error.clear();
  Recording recording(file, files, out);
  recording.read(error);
  if (recording.begun() || (error.empty() && !out.empty())) return true;
  out.clear();
  if (error.empty()) error = "there is nothing in it";
  error = "the packed recording does not open: " + error;
  return false;
}

bool qwz_unpack(std::span<const uint8_t> file, std::vector<uint8_t>& out, std::string& error) {
  const std::shared_ptr<const QizmoFiles> files = qizmo_files(error);
  return files != nullptr && qwz_unpack(file, *files, out, error);
}

}  // namespace shooters_edge::net
