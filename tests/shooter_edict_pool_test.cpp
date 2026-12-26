// Tests: the entity pool's marks (edict_pool.hpp): only a writable access marks, a mark is settled
// only once every reference is gone, a loop over the physics frame leaves everything open, another
// keeper or a copy starts afresh.
//
// ge:summary Tests: the entity pool's marks from open to settled, its keeper and its copies
// ge:keywords test edict-pool marks shut settle watch open_all
// ge:skill shooter testing
// ge:test tests/shooter_edict_pool_test.cpp
#include "shooter/edict_pool.hpp"

#include <utility>

#include "check.hpp"

using ge::shooter::Edict;
using ge::shooter::EdictPool;

namespace {

EdictPool settled(size_t n, const void* keeper) {
  EdictPool p;
  p.assign(n, Edict{});
  p.watch(keeper);
  p.shut();
  for (size_t e = 0; e < n; e++) p.settle(e);
  return p;
}

}  // namespace

TEST(only_a_writable_access_marks_an_entity) {
  int me = 0;
  EdictPool p;
  p = settled(4, &me);  // assigned: open again
  CHECK(p.marks()[0] == EdictPool::kOpen);
  CHECK(!p.watch(&me));
  p.shut();
  for (size_t e = 0; e < 4; e++) p.settle(e);
  CHECK(std::as_const(p)[1].free);
  p.bookkeeping()[2].last_run = 3;
  for (size_t e = 0; e < 4; e++) CHECK(p.marks()[e] == EdictPool::kSettled);
  p[1].health = 5;
  CHECK(p.marks()[1] == EdictPool::kOpen);
  CHECK(p.marks()[0] == EdictPool::kSettled && p.marks()[2] == EdictPool::kSettled);
}

TEST(an_open_mark_is_settled_only_after_the_pool_is_shut) {
  int me = 0;
  EdictPool p;
  p.assign(3, Edict{});
  p.watch(&me);
  p.settle(0);
  CHECK(p.marks()[0] == EdictPool::kOpen);
  p.shut();
  CHECK(p.marks()[0] == EdictPool::kWritten);
  p.settle(0);
  CHECK(p.marks()[0] == EdictPool::kSettled);
  p[0].health = 1;
  p.settle(0);
  CHECK(p.marks()[0] == EdictPool::kOpen);
  p.shut();
  p.shut();
  CHECK(p.marks()[0] == EdictPool::kWritten);
}

TEST(the_whole_pool_opens_for_a_loop_another_keeper_and_a_copy) {
  int me = 0, other = 0;
  EdictPool p;
  p.assign(3, Edict{});
  const auto settle_all = [&p](const void* keeper) {
    p.watch(keeper);
    p.shut();
    for (size_t e = 0; e < 3; e++) p.settle(e);
  };
  settle_all(&me);
  CHECK(p.watch(&me) && p.marks()[2] == EdictPool::kSettled);
  CHECK(!p.watch(&other) && p.marks()[2] == EdictPool::kOpen);
  settle_all(&me);
  for (Edict& e : p) e.health = 2;
  CHECK(p.marks()[0] == EdictPool::kOpen);
  settle_all(&me);
  EdictPool q(p);
  CHECK(q.size() == 3 && q.marks()[0] == EdictPool::kOpen && !q.watch(&me));
  p.open_all();
  CHECK(p.marks()[0] == EdictPool::kOpen);
}
