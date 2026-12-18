// The delta codec's steps: one writer and one reader of "the fields that changed" serve every
// record a game hands in, lists of 16 entries, and the changed values and times of a command.
//
// ge:summary The third generation's delta codec: changed fields, lists, keyed values, times
// ge:keywords delta field-table changed-fields small-float zero-bit keyed list-mask
// ge:skill gen3 net
// ge:test tests/gen3_delta_test.cpp
#include "gen3/delta.hpp"

#include <bit>

namespace ge::gen3 {

namespace {

constexpr int kSmallFloatBits = 13;
constexpr int kSmallFloatBias = 1 << (kSmallFloatBits - 1);

// Whether a float goes as a small whole number, and that number.
bool small_float(float f, int& whole) {
  if (!(f >= float(-kSmallFloatBias) && f < float(kSmallFloatBias))) return false;
  whole = int(f);
  return float(whole) == f;
}

}  // namespace

int covered_fields(std::span<const Field> fields, const int32_t* from, const int32_t* to) {
  int count = 0;
  for (size_t i = 0; i < fields.size(); i++)
    if (from[fields[i].word] != to[fields[i].word]) count = int(i) + 1;
  return count;
}

void write_fields(BitWriter& w, std::span<const Field> fields, int count, const int32_t* from,
                  const int32_t* to, bool zero_bit) {
  for (int i = 0; i < count; i++) {
    const Field& f = fields[size_t(i)];
    const int32_t value = to[f.word];
    if (value == from[f.word]) {
      w.write_bits(0, 1);
      continue;
    }
    w.write_bits(1, 1);
    if (f.bits == 0) {
      const float real = std::bit_cast<float>(value);
      if (zero_bit) {
        w.write_bits(real == 0.0f ? 0 : 1, 1);
        if (real == 0.0f) continue;
      }
      int whole = 0;
      if (small_float(real, whole)) {
        w.write_bits(0, 1);
        w.write_bits(whole + kSmallFloatBias, kSmallFloatBits);
      } else {
        w.write_bits(1, 1);
        w.write_bits(value, 32);
      }
    } else {
      if (zero_bit) {
        w.write_bits(value == 0 ? 0 : 1, 1);
        if (value == 0) continue;
      }
      w.write_bits(value, f.bits);
    }
  }
}

void read_fields(BitReader& r, std::span<const Field> fields, int count, const int32_t* from,
                 int32_t* to, bool zero_bit) {
  for (size_t i = 0; i < fields.size(); i++) {
    const Field& f = fields[i];
    const int32_t was = from[f.word];
    if (int(i) >= count || !r.read_bits(1)) {
      to[f.word] = was;
      continue;
    }
    if (zero_bit && !r.read_bits(1)) {
      to[f.word] = 0;  // an integer's zero and a float's are the same bits
    } else if (f.bits != 0) {
      to[f.word] = r.read_bits(f.bits);
    } else if (!r.read_bits(1)) {
      to[f.word] = std::bit_cast<int32_t>(float(r.read_bits(kSmallFloatBits) - kSmallFloatBias));
    } else {
      to[f.word] = r.read_bits(32);
    }
    if (to[f.word] == was) r.unchanged_sends++;
  }
}

void write_list(BitWriter& w, const int32_t* from, const int32_t* to, int entry_bits) {
  int mask = 0;
  for (int i = 0; i < kListEntries; i++)
    if (to[i] != from[i]) mask |= 1 << i;
  w.write_bits(mask ? 1 : 0, 1);
  if (!mask) return;
  w.write_bits(mask, kListEntries);
  for (int i = 0; i < kListEntries; i++)
    if (mask & (1 << i)) w.write_bits(to[i], entry_bits);
}

void read_list(BitReader& r, int32_t* to, bool wide) {
  if (!r.read_bits(1)) return;
  const int mask = r.read_short();
  for (int i = 0; i < kListEntries; i++) {
    if (!(mask & (1 << i))) continue;
    const int32_t was = to[i];
    to[i] = wide ? r.read_long() : r.read_short();
    if (to[i] == was) r.unchanged_sends++;
  }
}

void write_changed(BitWriter& w, uint32_t key, int32_t from, int32_t to, int bits) {
  if (from == to) {
    w.write_bits(0, 1);
    return;
  }
  w.write_bits(1, 1);
  w.write_bits(int32_t(uint32_t(to) ^ key), bits);
}

int32_t read_changed(BitReader& r, uint32_t key, int32_t from, int bits) {
  if (!r.read_bits(1)) return from;
  return int32_t((uint32_t(r.read_bits(bits)) ^ key) & ((1u << bits) - 1));
}

void write_time(BitWriter& w, int32_t from, int32_t to) {
  // The difference is taken as a wrapping 32-bit one, as the times are.
  const int32_t ahead = int32_t(uint32_t(to) - uint32_t(from));
  if (ahead < 256) {
    w.write_bits(1, 1);
    w.write_bits(ahead, 8);
  } else {
    w.write_bits(0, 1);
    w.write_bits(to, 32);
  }
}

int32_t read_time(BitReader& r, int32_t from) {
  if (r.read_bits(1)) return int32_t(uint32_t(from) + uint32_t(r.read_bits(8)));
  return r.read_bits(32);
}

}  // namespace ge::gen3
