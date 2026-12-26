// THE ENTITIES A TRACE CAN MEET, listed: most of a map's hundreds of entities are neither solid,
// nor a monster's box, nor a pad's disc, and each of the rules' traces used to ask every one.
//
// The list holds, by number in the map's order (the order a trace meets them in), the entities that
// are there (`gone` false) and stand in a line's way (`solid`, `box` or `pad`). Whether it is still
// true is known without looking at the entities: those four fields are `Blocks`, which counts every
// change of value of any of them, in any world (`block_changes`), and a list made at another count,
// or of another vector of entities, is not used. So a trace reads the list when it is current and
// asks every entity when it is not: the same answer either way.
//
// `list_blockers` makes the list when it is not current. The rules call it where a run of traces
// starts (each monster's turn, each mover's push, a player's command); a const world's traces (the
// bots', on their own threads) only read it.
//
// ge:summary Quake II's entities that can stop a trace, listed, and the fields that watch it
// ge:keywords q2 blockers blocker-list trace can-meet solid box pad gone block-changes
// ge:skill shooter
// ge:test tests/shooters_edge_q2_blockers_test.cpp
#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

namespace shooters_edge::server {

struct Q2Server;
struct Q2Entity;

// How many times a `Blocks` field of any world changed its value. Only ever compared for being the
// same count, so worlds on other threads can only make a list be made again, never be believed.
inline std::atomic<uint64_t> block_changes{1};

// A plain value that counts its changes in `count`.
template <class T, std::atomic<uint64_t>& count>
class Watched {
 public:
  Watched() = default;
  Watched(T v) : v_(v) { changed(v != T{}); }  // NOLINT(google-explicit-constructor)
  Watched(const Watched& o) : v_(o.v_) { changed(v_ != T{}); }  // a new entity where none was
  Watched& operator=(const Watched& o) {
    set(o.v_);
    return *this;
  }
  Watched& operator=(T v) {
    set(v);
    return *this;
  }
  ~Watched() = default;
  operator T() const { return v_; }  // NOLINT(google-explicit-constructor)

 private:
  void set(T v) {
    changed(v != v_);
    v_ = v;
  }
  static void changed(bool did) {
    if (did) count.fetch_add(1, std::memory_order_relaxed);
  }
  T v_{};
};

// A field that says whether an entity can stop a trace.
template <class T>
using Blocks = Watched<T, block_changes>;

struct Q2Blockers {
  std::vector<int32_t> list;           // by number, ascending
  uint64_t made_at = 0;                // `block_changes` as it was made; 0 never
  const Q2Entity* entities = nullptr;  // the vector it was made of: where it stood,
  size_t count = 0;                    // and how many
};

// Whether anything traced can meet `e`.
bool can_meet(const Q2Entity& e);
// Whether the list holds now.
bool blockers_current(const Q2Server& s);
// Makes the list unless it is current.
void list_blockers(Q2Server& s);

}  // namespace shooters_edge::server
