// Pieces of a load on threads of their own: every piece once, nested calls too.
//
// ge:summary Tests on_own_threads: every piece once, none for none, a call inside a piece
// ge:keywords test brush own-threads on_own_threads load parallel pieces
// ge:skill brush testing
#include <atomic>
#include <cstddef>
#include <vector>

#include "brush/own_threads.hpp"
#include "check.hpp"

namespace {

TEST(every_piece_runs_once_and_a_piece_may_start_its_own) {
  for (const size_t count : {size_t{0}, size_t{1}, size_t{3}, size_t{200}}) {
    std::vector<int> done(count, 0);
    ge::brush::on_own_threads(count, [&](size_t i) { done[i]++; });
    bool once = true;
    for (const int d : done) once = once && d == 1;
    CHECK(once);
  }
  std::atomic<size_t> inner{0};
  ge::brush::on_own_threads(
      4, [&](size_t) { ge::brush::on_own_threads(5, [&](size_t) { inner++; }); });
  CHECK(inner == 20);
}

}  // namespace
