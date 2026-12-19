// The delta codec's steps: one writer and one reader of "the fields that changed" serve every
// record a game hands in, lists of 16 entries, and the changed values and times of a command.
//
// ge:summary The third generation's delta codec: changed fields, lists, keyed values, times
// ge:keywords delta field-table changed-fields small-float zero-bit keyed list-mask
// ge:keywords entity-frame player-frame list-section every-field cut-count
// ge:skill gen3 net
// ge:test tests/gen3_delta_test.cpp
#include "gen3/delta.hpp"

#include <algorithm>
#include <bit>
#include <vector>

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

// One changed field's new value, after its changed bit.
void write_value(BitWriter& w, const Field& f, int32_t value, bool zero_bit) {
  if (f.bits == 0) {
    const float real = std::bit_cast<float>(value);
    if (zero_bit) {
      w.write_bits(real == 0.0f ? 0 : 1, 1);
      if (real == 0.0f) return;
    }
    int whole = 0;
    if (small_float(real, whole)) {
      w.write_bits(0, 1);
      w.write_bits(whole + kSmallFloatBias, kSmallFloatBits);
    } else {
      w.write_bits(1, 1);
      w.write_bits(value, 32);
    }
    return;
  }
  if (zero_bit) {
    w.write_bits(value == 0 ? 0 : 1, 1);
    if (value == 0) return;
  }
  w.write_bits(value, f.bits);
}

// The reverse, into `to`; a value sent unchanged counts in the reader's `unchanged_sends`.
void read_value(BitReader& r, const Field& f, int32_t was, int32_t* to, bool zero_bit) {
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
    write_value(w, f, value, zero_bit);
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
    read_value(r, f, was, to, zero_bit);
  }
}

bool changed_in(std::span<const uint8_t> vector, size_t field) {
  return field / 8 < vector.size() && ((vector[field / 8] >> (field % 8)) & 1u) != 0;
}

void write_vector_fields(BitWriter& w, std::span<const Field> fields, const ChangeVectors& common,
                         const int32_t* from, const int32_t* to, bool zero_bit) {
  std::vector<uint8_t> vector((fields.size() + 7) / 8, 0);
  for (size_t i = 0; i < fields.size(); i++)
    if (to[fields[i].word] != from[fields[i].word]) vector[i / 8] |= uint8_t(1u << (i % 8));
  // A common row matches when it names the same fields and no others.
  int row = -1;
  for (size_t n = 0; n < common.writer_rows && row < 0; n++) {
    const std::span<const uint8_t> candidate =
        common.rows.subspan(n * common.row_bytes, common.row_bytes);
    bool same = true;
    for (size_t i = 0; i < common.row_bytes * 8 && same; i++)
      same = changed_in(candidate, i) == (i < fields.size() && changed_in(vector, i));
    if (same) row = int(n);
  }
  if (row >= 0) {
    w.write_bits(0, 1);
    w.write_bits(row, common.index_bits);
  } else {
    w.write_bits(1, 1);
    for (size_t b = 0; b < fields.size() / 8; b++) w.write_bits(vector[b], 8);
    if (fields.size() % 8 != 0) w.write_bits(vector[fields.size() / 8], int(fields.size() % 8));
  }
  for (size_t i = 0; i < fields.size(); i++)
    if (changed_in(vector, i)) write_value(w, fields[i], to[fields[i].word], zero_bit);
}

void read_vector_fields(BitReader& r, std::span<const Field> fields, const ChangeVectors& common,
                        const int32_t* from, int32_t* to, bool zero_bit) {
  std::vector<uint8_t> vector((fields.size() + 7) / 8, 0);
  if (r.read_bits(1)) {
    for (size_t b = 0; b < fields.size() / 8; b++) vector[b] = uint8_t(r.read_bits(8));
    if (fields.size() % 8 != 0)
      vector[fields.size() / 8] = uint8_t(r.read_bits(int(fields.size() % 8)));
  } else {
    const auto row = size_t(r.read_bits(common.index_bits));
    if ((row + 1) * common.row_bytes <= common.rows.size()) {
      const std::span<const uint8_t> named =
          common.rows.subspan(row * common.row_bytes, common.row_bytes);
      for (size_t i = 0; i < fields.size(); i++)
        if (changed_in(named, i)) vector[i / 8] |= uint8_t(1u << (i % 8));
    } else {
      r.damaged = true;  // a row the table does not have: the message is damaged
    }
  }
  for (size_t i = 0; i < fields.size(); i++) {
    const Field& f = fields[i];
    const int32_t was = from[f.word];
    if (changed_in(vector, i))
      read_value(r, f, was, to, zero_bit);
    else
      to[f.word] = was;
  }
}

namespace {

bool lists_differ(std::span<const ListGroup> lists, const int32_t* from, const int32_t* to) {
  for (const ListGroup& l : lists)
    for (int i = 0; i < kListEntries; i++)
      if (from[l.word + i] != to[l.word + i]) return true;
  return false;
}

// The fields of a frame's body in its form.
void write_body(BitWriter& w, std::span<const Field> fields, Body body,
                const ChangeVectors* vectors, const int32_t* from, const int32_t* to,
                bool zero_bit) {
  if (body == Body::vector) {
    write_vector_fields(w, fields, *vectors, from, to, zero_bit);
    return;
  }
  if (body == Body::every) {
    write_fields(w, fields, int(fields.size()), from, to, zero_bit);
    return;
  }
  const int count = covered_fields(fields, from, to);
  w.write_byte(count);
  write_fields(w, fields, count, from, to, zero_bit);
}

// The reverse: false (and `damaged`) when the body cannot be read; `to` is then for the caller.
bool read_body(BitReader& r, std::span<const Field> fields, Body body, const ChangeVectors* vectors,
               bool cut_count, const int32_t* from, int32_t* to, bool zero_bit) {
  if (body == Body::vector) {
    read_vector_fields(r, fields, *vectors, from, to, zero_bit);
    return !r.damaged;
  }
  int count = int(fields.size());
  if (body == Body::counted) {
    count = r.read_byte();
    if (count > int(fields.size())) {
      if (!cut_count) {
        r.damaged = true;
        return false;
      }
      count = int(fields.size());
    }
  }
  read_fields(r, fields, count, from, to, zero_bit);
  return true;
}

}  // namespace

void write_entity_frame(BitWriter& w, const EntityFrame& frame, const int32_t* from,
                        const int32_t* to, bool force) {
  if (!to) {
    w.write_bits(from[frame.number_word], frame.number_bits);
    w.write_bits(1, 1);
    return;
  }
  const bool changed = covered_fields(frame.fields, from, to) > 0;
  if (!changed && !force) return;
  w.write_bits(to[frame.number_word], frame.number_bits);
  w.write_bits(0, 1);
  w.write_bits(changed ? 1 : 0, 1);
  if (changed) write_body(w, frame.fields, frame.body, frame.vectors, from, to, true);
}

bool read_entity_frame(BitReader& r, const EntityFrame& frame, const int32_t* from, int32_t* to,
                       size_t words, int number) {
  if (r.read_bits(1)) return false;
  // `to` may be `from` itself: the body reads every field from `from` before writing it to `to`,
  // and a copy onto itself is skipped.
  const auto copy = [&] {
    if (to != from) std::copy(from, from + words, to);
  };
  if (r.read_bits(1)) {
    if (!read_body(r, frame.fields, frame.body, frame.vectors, frame.cut_count, from, to, true))
      copy();
  } else {
    copy();
  }
  to[frame.number_word] = number;
  return true;
}

void write_player_frame(BitWriter& w, const PlayerFrame& frame, const int32_t* from,
                        const int32_t* to) {
  write_body(w, frame.fields, frame.body, frame.vectors, from, to, false);
  for (const ListSection& section : frame.sections) {
    if (section.guarded) {
      const bool any = lists_differ(section.lists, from, to);
      w.write_bits(any ? 1 : 0, 1);
      if (!any) continue;
    }
    for (const ListGroup& l : section.lists)
      write_list(w, from + l.word, to + l.word, l.entry_bits);
  }
}

void read_player_frame(BitReader& r, const PlayerFrame& frame, const int32_t* from, int32_t* to,
                       size_t words) {
  // `to` may be `from` itself: each field is read from `from` before it is written to `to`.
  if (to != from) std::copy(from, from + words, to);
  if (!read_body(r, frame.fields, frame.body, frame.vectors, frame.cut_count, from, to, false))
    return;
  for (const ListSection& section : frame.sections) {
    if (section.guarded && !r.read_bits(1)) continue;
    for (const ListGroup& l : section.lists) read_list(r, to + l.word, l.entry_bits == 32);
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
