// THE DELTA CODEC: a record sent as what changed since a record both ends hold. A game hands in
// its records' FIELD TABLES as data (each field a 32-bit word of the record and its bits), so a
// game whose entity or player record differs keeps the codec and brings its own tables.
//
// THE FIELDS. A table is ordered by how often a field changes. A delta covers the table's leading
// fields up to the last one that changed (`covered_fields`; the caller writes that count), then one
// bit a field, set when it changed, and the new value after a set bit. An INTEGER field goes in its
// bit count (negative: signed). A FLOAT field (bits 0) that is a whole number from -4096 to 4095
// goes as a 0 bit and 13 bits (the number plus 4096), any other as a 1 bit and its 32 bits. With
// `zero_bit` (an entity's records) a changed field first spends one more bit: 0 for a value of
// zero (nothing follows), 1 for any other. Fields are compared and copied as 32-bit patterns, so
// a float that changes the sign of its zero counts as changed.
//
// A CHANGE VECTOR (a record whose delta names its changed fields up front, with no count): one
// bit for the form, then either the vector itself (1: a bit a field of the table, the lowest
// field the lowest bit, sent as whole bytes and then the leftover fields' bits) or the index of a
// row in a table of common vectors the game hands in (0, then the index in `index_bits`); then
// the changed fields' values in table order, each as above. A writer names a common row only
// when it marks exactly the fields that changed.
//
// A LIST of 16 entries (a player's stats and the like): one bit for "changed", then a 16-bit mask
// of the entries that changed and those entries.
//
// AN ENTITY'S FRAME (`EntityFrame`): its number in the game's bits, then a 1 bit removes it; else
// a 0 bit says nothing changed and a 1 bit that the body follows: the covered count in a byte and
// the counted fields (or, with the game's `vectors`, a change vector and its values), each field
// with the zero bit. An entity equal to its `from` is not written at all unless forced. The reader
// is handed the number (the caller read it to pick the record to delta from).
//
// A PLAYER'S FRAME (`PlayerFrame`): no number, always written: its body (the counted fields, a
// change vector, or every field of the table behind its changed bit with no count), no zero bit;
// then the game's list SECTIONS in turn: a guarded section spends one bit for "any of its lists
// changed" and, when set, its lists; an unguarded one always sends its lists. A list is its
// changed bit, its mask and its entries.
//
// DAMAGE: a count above the table's size sets the reader's `damaged` and the record is then
// `from`, or, for a frame that cuts it (`cut_count`), is taken as the table's size.
//
// A CHANGED VALUE (a command's): one bit, and when it is set the value in its bits XORed with a
// key (0: plain); read back as its sent bits alone. A TIME goes as a 1 bit and 8 bits when it is
// less than 256 past the one before (a wrapping 32-bit difference), else a 0 bit and 32 bits.
//
// ge:summary The third generation's delta codec: records as changed fields by a game's table
// ge:keywords delta field-table netfield changed-fields small-float zero-bit covered_fields
// ge:keywords write_fields read_fields write_list read_list keyed write_changed read_changed
// ge:keywords write_time read_time same_bits record_words snapshot change-vector
// ge:keywords write_vector_fields read_vector_fields common-vectors entity-frame player-frame
// ge:keywords write_entity_frame read_entity_frame write_player_frame read_player_frame list-group
// ge:keywords list-section every-field cut-count
// ge:skill gen3 net
// ge:test tests/gen3_delta_test.cpp
#pragma once

#include <array>
#include <cstdint>
#include <cstring>
#include <span>

#include "gen3/bits.hpp"

namespace ge::gen3 {

// True when two records hold the same bits: how a record read is held to the record written
// (the wire's fields are whole 32-bit words, and a float is equal only as its bits).
template <class Record>
bool same_bits(const Record& a, const Record& b) {
  std::array<unsigned char, sizeof(Record)> x{}, y{};
  std::memcpy(x.data(), &a, sizeof(Record));
  std::memcpy(y.data(), &b, sizeof(Record));
  return x == y;
}

// A record as its 32-bit words (a record of whole words, as every table's record is).
template <class Record>
const int32_t* record_words(const Record& r) {
  static_assert(sizeof(Record) % 4 == 0, "a delta record is whole 32-bit words");
  return reinterpret_cast<const int32_t*>(&r);
}
template <class Record>
int32_t* record_words(Record& r) {
  static_assert(sizeof(Record) % 4 == 0, "a delta record is whole 32-bit words");
  return reinterpret_cast<int32_t*>(&r);
}

// One field of a record's table: its name for a trace, its 32-bit word in the record, and its
// bits on the wire (0: a float; negative: signed).
struct Field {
  const char* name;
  uint16_t word;
  int8_t bits;
};

inline constexpr int kListEntries = 16;

// A game's table of common change vectors: `rows` of `row_bytes` each (bit i of a row's bytes,
// lowest first, names field i), indexed in `index_bits`; a writer looks only at the first
// `writer_rows`.
struct ChangeVectors {
  std::span<const uint8_t> rows;
  size_t row_bytes = 0;
  int index_bits = 0;
  size_t writer_rows = 0;
};

// How many of the table's leading fields a delta must cover: one past the last that differs.
int covered_fields(std::span<const Field> fields, const int32_t* from, const int32_t* to);
// The first `count` fields of `to` against `from`, each behind its changed bit.
void write_fields(BitWriter& w, std::span<const Field> fields, int count, const int32_t* from,
                  const int32_t* to, bool zero_bit);
// The reverse: the first `count` fields read into `to`, the rest of the table copied from `from`.
// A field sent with the value it already had counts in the reader's `unchanged_sends`.
void read_fields(BitReader& r, std::span<const Field> fields, int count, const int32_t* from,
                 int32_t* to, bool zero_bit);

// Every field of `to` against `from` as a change vector and the changed values.
void write_vector_fields(BitWriter& w, std::span<const Field> fields, const ChangeVectors& common,
                         const int32_t* from, const int32_t* to, bool zero_bit);
// The reverse: the vector (or the common row it names) read, then the values into `to`, every
// other field copied from `from`. An index past the table marks the reader `damaged`.
void read_vector_fields(BitReader& r, std::span<const Field> fields, const ChangeVectors& common,
                        const int32_t* from, int32_t* to, bool zero_bit);

// A list of kListEntries entries against the old one, each in `entry_bits` (16 or 32).
void write_list(BitWriter& w, const int32_t* from, const int32_t* to, int entry_bits);
// Read over the old list in `to`; `wide`: entries of 32 bits, else signed 16.
void read_list(BitReader& r, int32_t* to, bool wide);

// A frame's body: a count byte and the counted fields; a change vector (the game's common
// vectors in `vectors`); or every field of the table behind its changed bit, with no count.
enum class Body : uint8_t { counted, vector, every };

// An entity record's frame: its table (every word but the number), the number's word and bits,
// its body (`every` is not an entity's), and whether a count past the table is cut to it.
struct EntityFrame {
  std::span<const Field> fields;
  uint16_t number_word = 0;
  int number_bits = 0;
  Body body = Body::counted;
  const ChangeVectors* vectors = nullptr;
  bool cut_count = false;
};
// One of a player record's lists: its first word and its entries' bits (16: signed, 32: whole).
struct ListGroup {
  uint16_t word;
  int8_t entry_bits;
};
// A run of lists, behind one "any of these changed" bit when `guarded`.
struct ListSection {
  std::span<const ListGroup> lists;
  bool guarded = true;
};
// A player record's frame: its table, its body, and its list sections in wire order.
struct PlayerFrame {
  std::span<const Field> fields;
  Body body = Body::counted;
  const ChangeVectors* vectors = nullptr;
  std::span<const ListSection> sections;
  bool cut_count = false;
};

// `to` against `from`, the number first; null `to`: `from` removed. `words`: the record's size.
void write_entity_frame(BitWriter& w, const EntityFrame& frame, const int32_t* from,
                        const int32_t* to, bool force);
// The frame after the number read into `to` (`words` long; it may be `from`); false when it
// removes the entity (`to` is left for the game to clear).
bool read_entity_frame(BitReader& r, const EntityFrame& frame, const int32_t* from, int32_t* to,
                       size_t words, int number);
// Every field and list of `to` against `from`.
void write_player_frame(BitWriter& w, const PlayerFrame& frame, const int32_t* from,
                        const int32_t* to);
// The reverse, into `to` (`words` long), which starts as a copy of `from`.
void read_player_frame(BitReader& r, const PlayerFrame& frame, const int32_t* from, int32_t* to,
                       size_t words);

// The same over a game's records.
template <class Entity>
void write_entity_frame(BitWriter& w, const EntityFrame& frame, const Entity& from,
                        const Entity* to, bool force) {
  write_entity_frame(w, frame, record_words(from), to ? record_words(*to) : nullptr, force);
}
template <class Entity>
bool read_entity_frame(BitReader& r, const EntityFrame& frame, const Entity& from, Entity& to,
                       int number) {
  return read_entity_frame(r, frame, record_words(from), record_words(to), sizeof(Entity) / 4,
                           number);
}
template <class Player>
void write_player_frame(BitWriter& w, const PlayerFrame& frame, const Player& from,
                        const Player& to) {
  write_player_frame(w, frame, record_words(from), record_words(to));
}
template <class Player>
void read_player_frame(BitReader& r, const PlayerFrame& frame, const Player& from, Player& to) {
  read_player_frame(r, frame, record_words(from), record_words(to), sizeof(Player) / 4);
}

// A value behind its changed bit, XORed with `key` (0: plain).
void write_changed(BitWriter& w, uint32_t key, int32_t from, int32_t to, int bits);
int32_t read_changed(BitReader& r, uint32_t key, int32_t from, int bits);

// A time against the one before.
void write_time(BitWriter& w, int32_t from, int32_t to);
int32_t read_time(BitReader& r, int32_t from);

}  // namespace ge::gen3
