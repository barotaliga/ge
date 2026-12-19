// The third generation's delta codec (gen3/delta.hpp) over a small record of its own: changed
// fields covered up to the last one, small floats and full floats, the entity's zero bit, the
// fields left out copied from the old record, a value sent as it was counted, lists of 16, keyed
// values and times near and far, and change vectors (a common row named, or the vector spelled
// out).
//
// ge:summary Test: the gen3 delta codec over a test record: fields, floats, zero bit, lists, keys
// ge:keywords test delta field-table small-float zero-bit list-mask keyed time covered_fields
// ge:keywords change-vector common-vectors entity-frame player-frame list-group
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

namespace {

// Two common rows: "x and y" and "time alone" (bit i names field i).
constexpr uint8_t kCommonRows[] = {0b00110, 0b00001};
const gn::ChangeVectors kCommon{kCommonRows, 1, 5, 2};

// `to` against `from` as a change vector and back; `*spelled`: the vector went whole.
Record vector_trip(const Record& from, const Record& to, bool* spelled) {
  uint8_t buf[256] = {};
  gn::BitWriter w{buf};
  gn::write_vector_fields(w, kFields, kCommon, gn::record_words(from), gn::record_words(to), true);
  gn::BitReader r{{buf, w.size()}};
  gn::BitReader form = r;
  *spelled = form.read_bits(1) != 0;
  Record out;
  gn::read_vector_fields(r, kFields, kCommon, gn::record_words(from), gn::record_words(out), true);
  CHECK(!r.damaged);
  return out;
}

}  // namespace

TEST(a_change_vector_names_a_common_row_or_spells_itself_out) {
  const Record from{100, 1.5f, 2, 7, -3};
  bool spelled = true;
  Record to = from;
  to.x = 4, to.y = 0.25f;  // exactly row 0's fields
  CHECK(gn::same_bits(vector_trip(from, to, &spelled), to));
  CHECK(!spelled);
  Record other = from;
  other.x = 4, other.flags = 9;  // no row has x and flags
  CHECK(gn::same_bits(vector_trip(from, other, &spelled), other));
  CHECK(spelled);
  Record more = from;
  more.time = 5, more.x = 0;  // time and x: not row 1 (time alone), so spelled out
  CHECK(gn::same_bits(vector_trip(from, more, &spelled), more));
  CHECK(spelled);
  CHECK(gn::same_bits(vector_trip(from, from, &spelled), from));  // nothing changed
}

TEST(a_change_vector_naming_a_row_past_the_table_marks_the_reader_damaged) {
  uint8_t buf[8] = {};
  gn::BitWriter w{buf};
  w.write_bits(0, 1);
  w.write_bits(9, 5);  // row 9 of two
  gn::BitReader r{{buf, w.size()}};
  Record out;
  const Record from{};
  gn::read_vector_fields(r, kFields, kCommon, gn::record_words(from), gn::record_words(out), true);
  CHECK(r.damaged);
}

namespace {

// An entity of the test record and a number; a player of the test record and two lists.
struct Entity {
  int32_t number = 0;
  Record r;
};
constexpr gn::Field kEntityFields[] = {
    {"time", 1, 32}, {"x", 2, 0}, {"y", 3, 0}, {"flags", 4, 8}, {"delta", 5, -8}};
constexpr gn::EntityFrame kEntityFrame{kEntityFields, 0, 10};
const gn::EntityFrame kVectorFrame{kEntityFields, 0, 10, gn::Body::vector, &kCommon};

struct Player {
  Record r;
  int32_t stats[gn::kListEntries] = {};
  int32_t powerups[gn::kListEntries] = {};
};
constexpr gn::ListGroup kLists[] = {{5, 16}, {5 + gn::kListEntries, 32}};
constexpr gn::ListSection kSections[] = {{kLists, true}};
constexpr gn::PlayerFrame kPlayerFrame{kFields, gn::Body::counted, nullptr, kSections};

}  // namespace

TEST(an_entity_frame_is_its_number_a_remove_bit_and_its_body) {
  for (const gn::EntityFrame* frame : {&kEntityFrame, &kVectorFrame}) {
    const Entity from{7, {100, 1.5f, 2, 7, -3}};
    Entity to = from;
    to.r.x = 4, to.r.y = 0.25f;
    uint8_t buf[256] = {};
    gn::BitWriter w{buf};
    gn::write_entity_frame(w, *frame, from, &to, false);
    gn::write_entity_frame(w, *frame, from, &from, false);  // unchanged: nothing
    const size_t after_same = w.bit;
    gn::write_entity_frame(w, *frame, from, &from, true);  // forced: number and two 0 bits
    CHECK(w.bit > after_same);  // the bytes are prefix coded: no fixed width
    gn::write_entity_frame<Entity>(w, *frame, from, nullptr, false);  // removed
    gn::BitReader r{{buf, w.size()}};
    Entity got;
    CHECK(r.read_bits(10) == 7 && gn::read_entity_frame(r, *frame, from, got, 7));
    CHECK(gn::same_bits(got, to));
    CHECK(r.read_bits(10) == 7 && gn::read_entity_frame(r, *frame, from, got, 7));
    CHECK(gn::same_bits(got, from));
    CHECK(r.read_bits(10) == 7 && !gn::read_entity_frame(r, *frame, from, got, 7));
    CHECK(!r.damaged);
  }
  // A count past the table: damaged, and the record is the old one with the number read.
  uint8_t buf[8] = {};
  gn::BitWriter w{buf};
  w.write_bits(0, 1), w.write_bits(1, 1), w.write_byte(9);
  gn::BitReader r{{buf, w.size()}};
  const Entity from{3, {1, 2, 3, 4, 5}};
  Entity got;
  CHECK(gn::read_entity_frame(r, kEntityFrame, from, got, 4) && r.damaged);
  CHECK(got.number == 4 && gn::same_bits(got.r, from.r));
}

TEST(a_player_frame_sends_its_fields_then_its_lists_behind_one_bit) {
  Player from;
  from.r = {100, 1.5f, 2, 7, -3};
  Player to = from;
  to.r.flags = 9;
  uint8_t buf[512] = {};
  gn::BitWriter w{buf};
  gn::write_player_frame(w, kPlayerFrame, from, to);
  const size_t no_lists = w.bit;
  to.stats[3] = -5, to.powerups[15] = 0x12345678;
  gn::write_player_frame(w, kPlayerFrame, from, to);
  CHECK(w.bit > 2 * no_lists);
  gn::BitReader r{{buf, w.size()}};
  Player got;
  gn::read_player_frame(r, kPlayerFrame, from, got);
  CHECK(got.r.flags == 9 && got.stats[3] == 0);
  Player again = from;  // read over the old record itself
  gn::read_player_frame(r, kPlayerFrame, again, again);
  CHECK(gn::same_bits(again, to) && !r.damaged);
}

TEST(a_player_frame_may_send_every_field_and_lists_with_no_guard) {
  // Every field behind its changed bit (no count), the stats guarded, the power-ups not.
  static constexpr gn::ListGroup stats[] = {{5, 16}};
  static constexpr gn::ListGroup powerups[] = {{5 + gn::kListEntries, 32}};
  static constexpr gn::ListSection sections[] = {{stats, true}, {powerups, false}};
  static constexpr gn::PlayerFrame every{kFields, gn::Body::every, nullptr, sections};
  Player from;
  from.r = {100, 1.5f, 2, 7, -3};
  Player to = from;
  to.r.delta = 4, to.powerups[2] = 77;
  uint8_t buf[512] = {};
  gn::BitWriter w{buf};
  gn::write_player_frame(w, every, from, from);
  const size_t same = w.bit;
  gn::write_player_frame(w, every, from, to);
  gn::BitReader r{{buf, w.size()}};
  Player got;
  gn::read_player_frame(r, every, from, got);
  CHECK(gn::same_bits(got, from));
  CHECK(r.bit == same);  // the reader took exactly what the writer wrote
  gn::read_player_frame(r, every, from, got);
  CHECK(gn::same_bits(got, to) && !r.damaged);
}

TEST(a_frame_that_cuts_its_count_reads_a_count_past_the_table_as_the_table) {
  gn::EntityFrame cut = kEntityFrame;
  cut.cut_count = true;
  uint8_t buf[64] = {};
  gn::BitWriter w{buf};
  w.write_bits(0, 1), w.write_bits(1, 1), w.write_byte(9);
  for (int i = 0; i < 5; i++) w.write_bits(0, 1);  // every field unchanged
  gn::BitReader r{{buf, w.size()}};
  const Entity from{3, {1, 2, 3, 4, 5}};
  Entity got;
  CHECK(gn::read_entity_frame(r, cut, from, got, 4) && !r.damaged);
  CHECK(got.number == 4 && gn::same_bits(got.r, from.r));
}
