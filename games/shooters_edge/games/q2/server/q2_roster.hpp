// WHO IS OF WHICH KIND, listed once: a dozen places a frame want only the items, the brushes, the
// hurting fields or a pack's lights, and each used to ask all of a map's hundreds of entities for
// its class name.
//
// A name also carries the kinds the movers' frame and the specials' frame look it up as (`Q2Name`),
// worked out when it is set. The lists (`Q2Roster`) hold entities by number in the map's order.
// They are made again only when a name, an item, a team or the vector itself changed since, which
// `roster_changes` counts the way `block_changes` does (q2_blockers.hpp). A debug build makes them
// again at every ask and stops at a difference.
//
// ge:summary Quake II's entities listed by kind, and the class name that knows its kinds
// ge:keywords q2 roster entity-kinds class-name name-changes item-list brush-list team-list
// ge:skill shooter
// ge:test tests/shooters_edge_q2_blockers_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "shooters_edge/games/q2/server/q2_blockers.hpp"

namespace shooters_edge::server {

inline std::atomic<uint64_t> roster_changes{1};

template <class T>
using Listed = Watched<T, roster_changes>;

// A text that counts its changes: read as the string it is, set only whole.
class Q2Text : public std::string {
 public:
  Q2Text() = default;
  Q2Text(const Q2Text& o) : std::string(o) { changed(); }
  Q2Text& operator=(const Q2Text& o) {
    if (this != &o) set(o);
    return *this;
  }
  Q2Text& operator=(std::string_view v) {
    set(std::string(v));
    return *this;
  }
  ~Q2Text() = default;
  void set(std::string v) {
    std::string::operator=(std::move(v));
    changed();
  }

  void append() = delete;
  void assign() = delete;
  void clear() = delete;
  void erase() = delete;
  void insert() = delete;
  void resize() = delete;
  void operator+=(std::string_view) = delete;

 private:
  static void changed() { roster_changes.fetch_add(1, std::memory_order_relaxed); }
};

// A class name and the kinds it is.
class Q2Name : public Q2Text {
 public:
  Q2Name() = default;
  Q2Name(const Q2Name& o) = default;
  Q2Name& operator=(const Q2Name& o) = default;
  Q2Name& operator=(std::string_view v) {
    set(std::string(v));
    return *this;
  }
  ~Q2Name() = default;
  void set(std::string v);
  [[nodiscard]] uint8_t map_class() const { return map_class_; }      // q2map::Class
  [[nodiscard]] uint8_t target_kind() const { return target_kind_; }  // q2_targets::Kind

 private:
  uint8_t map_class_ = 0, target_kind_ = 0;
};

struct Q2Roster {
  std::vector<int32_t> items;    // `item` >= 0
  std::vector<int32_t> brushes;  // `*n` models
  std::vector<int32_t> hurts;    // the hurting fields
  std::vector<int32_t> teamed;   // in a team of movers
  std::vector<int32_t> drawn;    // the specials a row shows (q2_targets.cpp's targets_rows)
  std::vector<int32_t> packs;    // the mission packs' things a row shows
  uint64_t made_at = 0;          // `roster_changes` as it was made; 0 never
  const Q2Entity* entities = nullptr;
  size_t count = 0;
};

// The lists as they are now.
const Q2Roster& roster(Q2Server& s);
// The first item's number at or past `from`, -1 none: for a walk whose touches may change them.
int next_item(Q2Server& s, int from);

}  // namespace shooters_edge::server
