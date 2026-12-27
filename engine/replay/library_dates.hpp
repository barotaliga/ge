// A DATE AS PEOPLE WRITE ONE, whole or in part, read into the days it means:
//
//   2022   2022-05   05/2022   5.2022   may 2022   2022-05-14   14.5.2022   14/5/2022
//   14 may 2022   may 14 2022   14 may (of any year)   today   yesterday
//   2021-2023   2022-05..2022-08   ..2004   2004-03-19..      both ends within
//
// The parts of one date stand between the same mark: a minus, a slash or a dot. The day comes first
// where it and the month could be swapped (3/4/2022 is the third of April), unless only the other
// reading is a date. A month's name may be whole or its first three letters.
//
// ge:summary A date as a player writes it, whole or in part, read into a span of days
// ge:keywords date words partial-date year month day range month-names today yesterday day-first
// ge:keywords read_date dates search
// ge:skill replay
// ge:test tests/replay_library_search_test.cpp
#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace ge::replay {

struct AskedDate {
  int64_t from = 0, to = 0;     // days since 1970, `to` past the last
  unsigned month = 0, day = 0;  // set instead: that day of any year

  bool holds(int64_t on) const;
};

// `text` in plain letters (core/search_words.hpp), one space between words; nothing: no date.
std::optional<AskedDate> read_date(std::string_view text, int64_t today);

}  // namespace ge::replay
