// THE ENTITY POOL that knows which of its entities may have changed: a vector of edicts whose every
// writable access leaves a mark on the entity it hands out. A keeper of a second copy of the pool
// (the QC program's records, games/shooters_edge/sim/qc_program.cpp) passes over an entity nobody
// has had in hand since the copy was found equal, instead of comparing every entity's bytes at
// each call of the program (docs/perf.md § The QC mirror).
//
// A MARK is one byte an entity:
//   kOpen     a writable reference may still be in someone's hands: it can change at any moment, so
//             comparing it equal proves nothing about later
//   kWritten  handed out, and every such reference is gone since: one compare settles it
//   kSettled  compared equal since the last time it was handed out: unchanged
// Reading through a const pool marks nothing. So does `bookkeeping()`, for a caller that writes
// only the fields before `Edict::origin` (the links, `last_run`), which no copy carries.
//
// `shut()` turns every open mark into a written one. It is called ONLY where no writable reference
// to any entity is held by anyone on the stack: the physics frames call it before each entity's
// turn. Outside a physics frame everything stays open (`open_all`, at the frame's end), so a caller
// may hold a reference over a frame and write through it afterwards. A pool nobody shuts is always
// open, and its keeper compares every entity each time: slower, never wrong.
//
// ONE KEEPER: marks are settled for the one copy that `watch` was last called for; another
// keeper's `watch` opens everything again. A copied pool starts open, with no keeper.
//
// ge:summary The entity pool: a vector of edicts that marks each one handed out writable
// ge:keywords edict-pool edicts marks open written settled shut watch bookkeeping dirty mirror
// ge:skill shooter quakec
// ge:test tests/shooter_edict_pool_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>
#include <vector>

#include "shooter/entity.hpp"

namespace ge::shooter {

class EdictPool {
 public:
  static constexpr uint8_t kSettled = 0, kOpen = 1, kWritten = 2;

  EdictPool() = default;
  EdictPool(const EdictPool& o) : edicts_(o.edicts_) { open_all(); }
  EdictPool(EdictPool&& o) noexcept : edicts_(std::move(o.edicts_)) { open_all(); }
  EdictPool& operator=(const EdictPool& o) {
    if (this != &o) {
      edicts_ = o.edicts_;
      renew();
    }
    return *this;
  }
  EdictPool& operator=(EdictPool&& o) noexcept {
    if (this != &o) {
      edicts_ = std::move(o.edicts_);
      renew();
    }
    return *this;
  }
  ~EdictPool() = default;

  [[nodiscard]] size_t size() const { return edicts_.size(); }
  [[nodiscard]] bool empty() const { return edicts_.empty(); }
  void assign(size_t n, const Edict& e) {
    edicts_.assign(n, e);
    renew();
  }
  void resize(size_t n) {
    edicts_.resize(n);
    renew();
  }

  // Reading: no marks.
  const Edict& operator[](size_t e) const { return edicts_[e]; }
  [[nodiscard]] const Edict* data() const { return edicts_.data(); }
  [[nodiscard]] auto begin() const { return edicts_.begin(); }
  [[nodiscard]] auto end() const { return edicts_.end(); }

  // Handed out writable: marked.
  Edict& operator[](size_t e) {
    if (!all_open_ && marks_[e] != kOpen) {
      marks_[e] = kOpen;
      opened_.push_back(static_cast<int32_t>(e));  // once an entity between two `shut`s: reserved
    }
    return edicts_[e];
  }
  Edict* data() {
    open_all();
    return edicts_.data();
  }
  auto begin() {
    open_all();
    return edicts_.begin();
  }
  auto end() { return edicts_.end(); }

  // The pool for a caller that writes only the bookkeeping before `Edict::origin`, and for the
  // keeper copying his own side in (he knows what he wrote): no marks.
  Edict* bookkeeping() { return edicts_.data(); }

  // No writable reference is held any more (above).
  void shut() {
    if (all_open_) {
      std::memset(marks_.data(), kWritten, marks_.size());
      all_open_ = false;
    } else {
      for (const int32_t e : opened_) marks_[static_cast<size_t>(e)] = kWritten;
    }
    opened_.clear();
  }
  void open_all() {
    if (all_open_ && marks_.size() == edicts_.size()) return;
    marks_.assign(edicts_.size(), kOpen);
    opened_.clear();
    opened_.reserve(edicts_.size());
    all_open_ = true;
  }

  // THE KEEPER'S SIDE. `watch`: true when the marks were already settled for this keeper, else
  // everything is opened and he must compare afresh. `settle`: he found this entity equal (a mark
  // still open stays so).
  bool watch(const void* keeper) {
    if (keeper_ == keeper) return true;
    keeper_ = keeper;
    open_all();
    return false;
  }
  void settle(size_t e) {
    if (marks_[e] == kWritten) marks_[e] = kSettled;
  }
  [[nodiscard]] const uint8_t* marks() const { return marks_.data(); }

 private:
  void renew() {
    keeper_ = nullptr;
    open_all();
  }

  std::vector<Edict> edicts_;
  std::vector<uint8_t> marks_;    // by entity
  std::vector<int32_t> opened_;   // the ones marked open since the last `shut`
  bool all_open_ = false;         // every mark is open, `opened_` empty
  const void* keeper_ = nullptr;  // whose copy the settled marks speak of
};

}  // namespace ge::shooter
