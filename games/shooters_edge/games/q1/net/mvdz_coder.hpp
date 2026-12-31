// THE CODER UNDER MVDZ: an adaptive range coder whose models start empty at each segment and learn
// from what they code. A symbol is one byte, coded in a row of byte counts picked by its FIELD
// (what kind of number it is) and a context (what its neighbours were). A byte the row has not met
// yet escapes to the field's fallback row, and from there to eight plain bits.
//
// Three sides share one face, so the walk over a recording (mvdz_walk.hpp) is written once:
// `Unpacker` reads symbols and writes the recording's bytes, `Packer` takes the recording's bytes
// and writes symbols, and `Prober` only steps over bytes, to tell whether a command is whole.
//
// A side that meets damage sets `failed` and from then on gives zeros; whoever loops over a side
// looks at it each time round.
//
// ge:summary MVDZ's adaptive range coder: rows of counts by field and context, signed residuals
// ge:keywords mvdz range-coder arithmetic-coding adaptive-model context escape residual
// ge:skill shooter vfs
// ge:test tests/shooters_edge_q1_mvdz_test.cpp
#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace shooters_edge::net::mvdz {

enum class Field : uint8_t {
  header,
  entity_frame,
  stat_index,
  effect,
  length,
  mask,
  channel,
  update_index,
  update_extra,
  sound,
  temp_origin,
  player,
  gap,
  bits,
  stat_value,
  sound_origin,
  more,
  update_time,
  type,
  flags,
  user,
  update_fields,
  player_origin,
  player_angle,
  entity_origin,
  entity_angle,
  user_angle,
  speed,
  frame,
  user_byte,
  update_byte,
  time,
  command,
  plain,
};

// How many contexts each field has, in the order above.
inline constexpr std::array<uint32_t, 34> kContexts{
    1,    1,    1,    1,    3,    4,    4,    4,    4,    8,    15,   256,
    256,  256,  256,  256,  258,  384,  512,  512,  1024, 1024, 1152, 1152,
    1152, 1152, 1152, 1152, 2048, 2560, 2560, 4096, 4096, 65536};

// Each field's first row; its fallback rows follow all of them.
inline constexpr auto kFirstRow = [] {
  std::array<uint32_t, kContexts.size() + 1> at{};
  for (size_t i = 0; i < kContexts.size(); i++) at[i + 1] = at[i] + kContexts[i];
  return at;
}();
inline constexpr uint32_t kRows = kFirstRow.back() + static_cast<uint32_t>(kContexts.size());
static_assert(kFirstRow.back() == 92'848);

constexpr uint32_t low_bits(int n, uint64_t x) {
  return static_cast<uint32_t>(x & ((uint64_t{1} << n) - 1));
}
constexpr int64_t signed_bits(int n, uint64_t x) {
  const uint64_t half = uint64_t{1} << (n - 1);
  return static_cast<int64_t>((x & (2 * half - 1)) ^ half) - static_cast<int64_t>(half);
}
constexpr int magnitude_bits(int64_t x) {
  return std::bit_width(static_cast<uint64_t>(x < 0 ? -x : x));
}
// A residual's size and sign as one number: 0; 1 and 2 for +1 and -1; 3 and 4 for +2..3; ...
constexpr int bucket(int64_t r) { return 2 * magnitude_bits(r) - (r > 0 ? 1 : 0); }

// A view angle in 16 bits as the float its command carries it in (n * 45 / 8192 exactly), and
// back; `ungrid` is false for a float that is none of those.
uint32_t grid(uint32_t angle);
bool ungrid(uint32_t bits, uint32_t& angle);

// The rows' counts. A row's symbols stand in the order they first came, each a count over its byte.
class Models {
 public:
  Models() : rows_(kRows) { pool_.reserve(size_t{1} << 17); }
  void reset();  // every row empty

  struct Row {
    uint32_t at = 0;     // its first symbol in the pool
    uint32_t total = 0;  // symbols coded in it
    uint32_t round = 0;  // the segment it was last used in
    uint16_t size = 0, room = 0;
  };
  Row& row(uint32_t i);
  uint32_t* symbols(const Row& r) { return pool_.data() + r.at; }
  void add(Row& r, uint8_t symbol);

 private:
  std::vector<Row> rows_;
  std::vector<uint32_t> pool_;
  uint32_t round_ = 1;
};

inline constexpr uint32_t kOneCount = 256;  // a count's step over the byte in a row's entry

class Unpacker {
 public:
  static constexpr bool kReads = true;  // symbols are read, not given
  static constexpr bool kProbes = false;
  Unpacker(Models& m, std::span<const uint8_t> coded, std::span<uint8_t> out);

  bool failed = false;
  size_t at() const { return at_; }  // the recording's bytes done
  bool done() const { return at_ == out_.size(); }

  uint8_t symbol(Field f, uint32_t context);
  // One byte of the recording, coded as its difference from `from`.
  uint8_t byte(Field f, uint32_t context, uint8_t from = 0) {
    const auto v = static_cast<uint8_t>(from + symbol(f, context));
    put(v);
    return v;
  }
  // A number of `size` bytes near `near`; a view angle is 16 bits kept as four bytes.
  uint32_t number(Field f, uint32_t context, int size, int64_t near, int64_t& residual);
  void put(uint8_t v);                // a byte the reader knows without a symbol
  void patch(size_t at, uint32_t v);  // a u32 written over the bytes reserved for it
  bool ended() const { return !failed && value_ == 0 && next_ == coded_.size(); }

 private:
  uint32_t slot(uint32_t total);
  void take(uint32_t start, uint32_t frequency);
  uint32_t bits(int n);
  int64_t residual(Field f, uint32_t context);
  int find(Models::Row& r);

  Models& models_;
  std::span<const uint8_t> coded_;
  std::span<uint8_t> out_;
  size_t next_ = 0, at_ = 0;
  uint32_t width_ = 0xFFFFFFFF, value_ = 0, unit_ = 0;
};

// The recording's side of a packer and a prober: bytes taken in order, up to an end.
class Source {
 public:
  explicit Source(std::span<const uint8_t> plain) : plain_(plain), end_(plain.size()) {}
  bool failed = false;
  size_t at() const { return at_; }
  bool done() const { return at_ == plain_.size(); }
  uint8_t take() {
    if (at_ >= end_) return failed = true, uint8_t{0};
    return plain_[at_++];
  }
  std::span<const uint8_t> left() const { return plain_.subspan(at_, end_ - at_); }
  uint32_t u32(size_t ahead) const;  // at `ahead` past the next byte, inside what is left
  void end_at(size_t end) { end_ = end; }
  size_t whole() const { return plain_.size(); }
  void put(uint8_t) { take(); }

 protected:
  uint32_t take_number(Field f, int size);

  std::span<const uint8_t> plain_;
  size_t at_ = 0, end_ = 0;
};

class Packer : public Source {
 public:
  static constexpr bool kReads = false;
  static constexpr bool kProbes = false;
  Packer(Models& m, std::span<const uint8_t> plain) : Source(plain), models_(m) {}

  void symbol(Field f, uint32_t context, uint8_t v);
  uint8_t byte(Field f, uint32_t context, uint8_t from = 0) {
    const uint8_t v = take();
    symbol(f, context, static_cast<uint8_t>(v - from));
    return v;
  }
  uint32_t number(Field f, uint32_t context, int size, int64_t near, int64_t& residual);
  std::vector<uint8_t> finish();

 private:
  void give(uint32_t start, uint32_t frequency, uint32_t total);
  void bits(int n, uint32_t v);
  bool hit(Models::Row& r, uint8_t v);

  Models& models_;
  std::vector<uint8_t> coded_;
  uint32_t width_ = 0xFFFFFFFF, value_ = 0;
};

class Prober : public Source {
 public:
  static constexpr bool kReads = false;
  static constexpr bool kProbes = true;
  using Source::Source;
  uint8_t byte(Field, uint32_t, uint8_t = 0) { return take(); }
  uint32_t number(Field f, uint32_t, int size, int64_t, int64_t& residual) {
    residual = 0;
    return take_number(f, size);
  }
};

}  // namespace shooters_edge::net::mvdz
