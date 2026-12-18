// The third generation's delta codec (gen3/delta.hpp) over a small record of its own: changed
// fields covered up to the last one, small floats and full floats, the entity's zero bit, the
// fields left out copied from the old record, a value sent as it was counted, lists of 16, keyed
// values and times near and far.
//
// ge:summary Test: the gen3 delta codec over a test record: fields, floats, zero bit, lists, keys
// ge:keywords test delta field-table small-float zero-bit list-mask keyed time covered_fields
// ge:skill gen3 net testing
#include <bit>
#include <cstdint>
#include <span>

#include "check.hpp"
#include "gen3/delta.hpp"

namespace gn = ge::gen3;

namespace {

struct Record {
  int32_t time = 0;
  float x = 0, y = 0;
  int32_t flags = 0;
  int32_t delta = 0;
};

constexpr gn::Field kFields[] = {
    {"time", 0, 32}, {"x", 1, 0}, {"y", 2, 0}, {"flags", 3, 8}, {"delta", 4, -8}};

// `to` against `from` and back: what the reader holds after, and the bits it took.
Record round_trip(const Record& from, const Record& to, bool zero_bit, size_t* bits = nullptr,
                  uint32_t* unchanged = nullptr) {
  uint8_t buf[256] = {};
  gn::BitWriter w{buf};
  const int count = gn::covered_fields(kFields, gn::record_words(from), gn::record_words(to));
  w.write_byte(count);
  gn::write_fields(w, kFields, count, gn::record_words(from), gn::record_words(to), zero_bit);
  if (bits) *bits = w.bit;
  gn::BitReader r{{buf, w.size()}};
  Record out;
  const int read = r.read_byte();
  gn::read_fields(r, kFields, read, gn::record_words(from), gn::record_words(out), zero_bit);
  if (unchanged) *unchanged = r.unchanged_sends;
  return out;
}

}  // namespace

TEST(a_delta_covers_up_to_the_last_field_that_changed) {
  const Record a{100, 1, 2, 3, 4};
  Record b = a;
  CHECK(gn::covered_fields(kFields, gn::record_words(a), gn::record_words(b)) == 0);
  b.x = 5;
  CHECK(gn::covered_fields(kFields, gn::record_words(a), gn::record_words(b)) == 2);
  b.delta = -3;
  CHECK(gn::covered_fields(kFields, gn::record_words(a), gn::record_words(b)) == 5);
  CHECK(gn::same_bits(round_trip(a, b, false), b));
  CHECK(gn::same_bits(round_trip(a, b, true), b));
  CHECK(!gn::same_bits(a, b));
}

TEST(a_whole_float_goes_in_thirteen_bits_any_other_in_thirty_two) {
  const Record a;
  Record b;
  b.x = -4096;  // the small range's floor
  size_t small = 0, big = 0;
  CHECK(gn::same_bits(round_trip(a, b, false, &small), b));
  b.x = 4096;  // just past the small range
  CHECK(gn::same_bits(round_trip(a, b, false, &big), b));
  CHECK(big > small + 8);
  b.x = 0.5f;
  CHECK(gn::same_bits(round_trip(a, b, false), b));
}

TEST(the_zero_bit_sends_a_zero_in_one_bit_and_keeps_its_sign_apart) {
  const Record a{7, 3, 0, 9, 0};
  Record b = a;
  b.x = 0;
  b.flags = 0;
  CHECK(gn::same_bits(round_trip(a, b, true), b));
  // A negative zero is a change of bits, but it travels as the small whole number 0: the reader
  // holds a plain zero and counts the field as sent unchanged.
  Record c = a;
  c.y = -0.0f;
  CHECK(gn::covered_fields(kFields, gn::record_words(a), gn::record_words(c)) == 3);
  uint32_t unchanged = 0;
  CHECK(gn::same_bits(round_trip(a, c, false, nullptr, &unchanged), a));
  CHECK(unchanged == 1);
}

TEST(fields_past_the_count_come_from_the_old_record_and_a_resend_is_counted) {
  const Record a{1, 2, 3, 4, 5};
  uint8_t buf[64] = {};
  gn::BitWriter w{buf};
  Record lie = a;
  lie.time = 1;  // the sender's old record said 9: its delta sends 1, which the reader holds
  Record old = a;
  old.time = 9;
  gn::write_fields(w, kFields, 1, gn::record_words(old), gn::record_words(lie), false);
  gn::BitReader r{{buf, w.size()}};
  Record out;
  gn::read_fields(r, kFields, 1, gn::record_words(a), gn::record_words(out), false);
  CHECK(gn::same_bits(out, a));
  CHECK(r.unchanged_sends == 1);
}

TEST(a_list_sends_a_mask_and_the_entries_that_changed) {
  int32_t from[gn::kListEntries] = {}, to[gn::kListEntries] = {};
  to[0] = -5;
  to[15] = 70000;
  uint8_t buf[64] = {};
  gn::BitWriter w{buf};
  gn::write_list(w, from, from, 16);
  gn::write_list(w, from, to, 32);
  gn::BitReader r{{buf, w.size()}};
  int32_t got[gn::kListEntries] = {};
  gn::read_list(r, got, true);
  CHECK(got[0] == 0);
  gn::read_list(r, got, true);
  CHECK(got[0] == -5 && got[15] == 70000 && got[7] == 0);
}

TEST(a_keyed_value_and_a_time_come_back_as_sent) {
  uint8_t buf[64] = {};
  gn::BitWriter w{buf};
  gn::write_changed(w, 0x5a5a, 3, 3, 16);
  gn::write_changed(w, 0x5a5a, 3, 1234, 16);
  gn::write_changed(w, 0, 0, -2, 8);
  gn::write_time(w, 1000, 1200);
  gn::write_time(w, 1000, 5000);
  gn::write_time(w, -10, 20);  // across zero: still a near step
  gn::BitReader r{{buf, w.size()}};
  CHECK(gn::read_changed(r, 0x5a5a, 3, 16) == 3);
  CHECK(gn::read_changed(r, 0x5a5a, 3, 16) == 1234);
  CHECK(gn::read_changed(r, 0, 0, 8) == 0xfe);  // the sent bits alone
  CHECK(gn::read_time(r, 1000) == 1200);
  CHECK(gn::read_time(r, 1000) == 5000);
  CHECK(gn::read_time(r, -10) == 20);
}
