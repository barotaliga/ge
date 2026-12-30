// A file's time as Unix seconds. The file clock's zero differs between systems and not every
// standard library converts it; it is a whole number of seconds from 1970's on every one, so the
// distance is measured once and rounded: the same file gives the same second in every run.
//
// ge:summary A file's last write time as Unix seconds, the same in every run
// ge:keywords file-time last_write_time file-clock unix_seconds modified stamp
// ge:skill write-code
// ge:test tests/replay_metadata_index_test.cpp
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>

namespace ge::core {

inline int64_t unix_seconds(std::filesystem::file_time_type t) {
  namespace ch = std::chrono;
  using FileClock = std::filesystem::file_time_type::clock;
  static const int64_t apart = [] {
    const auto wall = ch::system_clock::now().time_since_epoch();
    const auto file = FileClock::now().time_since_epoch();
    return ch::round<ch::seconds>(ch::duration_cast<ch::milliseconds>(wall) -
                                  ch::duration_cast<ch::milliseconds>(file))
        .count();
  }();
  return ch::floor<ch::seconds>(t.time_since_epoch()).count() + apart;
}

}  // namespace ge::core
