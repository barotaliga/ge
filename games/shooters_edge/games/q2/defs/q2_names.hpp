// A CLASS NAME'S ROW IN A FEW COMPARES: the Quake II server asks what kind an entity is by its
// class name many times a frame (every monster against every trigger, every row of the world),
// and a scan of a table of names compared one by one cost two fifths of a campaign's server
// frame (docs/perf.md § The single-player campaigns).
//
// - **The table** is a list of names and values, built once into 256 chains keyed by a name's
//   length, first and last letter; a lookup walks one chain, comparing the length first.
// - **The first row wins** where a name is listed twice, as it did in the scan: a chain keeps the
//   rows in the list's order.
//
// ge:summary Quake II's class names looked up in a few compares: a name's row from a chained table
// ge:keywords q2 class-name name-table classname-lookup kind-lookup lookup-table
// ge:skill classic perf
// ge:test tests/shooters_edge_q2_map_test.cpp
#pragma once

#include "shooters_edge/games/q2/defs/q2_built.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace ge::classic {

template <class V>
class NameTable {
 public:
  NameTable(std::span<const std::pair<std::string_view, V>> rows, V none)
      : rows_(rows.begin(), rows.end()), next_(rows.size(), -1), none_(none) {
    head_.fill(-1);
    for (size_t i = rows_.size(); i-- > 0;) {  // back to front: each chain in the list's order
      const size_t slot = slot_of(rows_[i].first);
      next_[i] = head_[slot];
      head_[slot] = static_cast<int32_t>(i);
    }
  }

  // The value of `name`'s first row; `none` when no row has it.
  V operator()(std::string_view name) const {
    for (int32_t i = head_[slot_of(name)]; i >= 0; i = next_[size_t(i)])
      if (rows_[size_t(i)].first == name) return rows_[size_t(i)].second;
    return none_;
  }

 private:
  static size_t slot_of(std::string_view name) {
    if (name.empty()) return 0;
    const auto first = size_t{static_cast<unsigned char>(name.front())};
    const auto last = size_t{static_cast<unsigned char>(name.back())};
    return (name.size() * 31 + first * 7 + last * 3) & 255;
  }

  std::vector<std::pair<std::string_view, V>> rows_;
  std::vector<int32_t> next_;
  std::array<int32_t, 256> head_{};
  V none_;
};

}  // namespace ge::classic
