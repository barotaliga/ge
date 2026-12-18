// QUAKE III ARENA'S BOT RECORDS: the `{ field value ... }` blocks the bots' item and weapon lists
// are written in, read by a list of the fields a record may hold.
//
// - **A field** is a whole number (-32768..32767, a minus sign allowed), a number (with or without
//   a fraction) or a quoted text; a list field takes up to its count of numbers in `{a, b, c}`.
// - **Faults**: a field the record does not know, a fraction where a whole number belongs, a text
//   where a number belongs, a whole number out of range: the reader's fault names the file and
//   line.
// - What a record leaves out reads as 0 (or no text): a record says what it holds, the caller what
//   each field means.
//
// ge:summary Quake III Arena's bot records: `{ field value }` blocks read by their field list
// ge:keywords q3 bot-record struct-block field-list items-c weapons-c botfiles
// ge:keywords q3_bot_read_record iteminfo weaponinfo projectileinfo
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_script_test.cpp
#pragma once

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gen3/script_reader.hpp"
#include "shooter/vec.hpp"

namespace shooters_edge::server {

namespace sh = ge::shooter;

enum class Q3BotFieldKind : uint8_t { whole, number, text };
struct Q3BotField {
  std::string_view name;
  Q3BotFieldKind kind = Q3BotFieldKind::whole;
  int32_t count = 1;  // above 1: a list in braces
};

struct Q3BotRecord {
  std::map<std::string, std::vector<double>, std::less<>> numbers;
  std::map<std::string, std::string, std::less<>> texts;

  // Number `i` of `field` (0 when left out).
  double number(std::string_view field, size_t i = 0) const;
  int32_t whole(std::string_view field) const { return static_cast<int32_t>(number(field)); }
  float fraction(std::string_view field) const { return static_cast<float>(number(field)); }
  sh::Vec3f vec(std::string_view field) const;
  std::string text(std::string_view field) const;
};

// Reads one record from its `{` to its `}` by `fields`; false on a fault (the reader says it).
bool q3_bot_read_record(ge::gen3::ScriptReader& r, std::span<const Q3BotField> fields,
                        Q3BotRecord& out);

}  // namespace shooters_edge::server
