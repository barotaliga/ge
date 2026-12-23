// THE LEAN'S RULE, on its own: one step of a lean moved toward the side asked or back to upright,
// and cut by what stands in its way. It knows no state, command, vector or world, so a game that
// keeps its body in its own types (in floats, say) leans by the same rule as `lean_step`.
//
// - **A side asked** (-1 left, +1 right): the lean moves `grow` toward it, stops at `limit`, then
//   `free_share(lean)` says what share of the way to that lean is free (0 to 1), and the lean is
//   multiplied by it. The caller sweeps its own world there; a sweep that starts inside something
//   is the caller's to answer (0: no lean).
// - **No side asked** (0): the lean moves `back` toward upright and stops at exactly 0. Nothing is
//   asked of the world.
//
// The arithmetic stays in the caller's number type; a `free_share` that answers in another one
// does not compile, so nothing is widened and rounded back behind a game's golden.
//
// ge:summary The lean's rule alone, in float or double: grow to the limit, the free share, back
// ge:keywords move lean leaning lean-rule lean_moved free-share number-type float double
// ge:skill move
// ge:test tests/move_lean_test.cpp
#pragma once

#include <concepts>
#include <type_traits>
#include <utility>

namespace ge::move {

// The lean after one step (see above). `grow` and `back` are how far it may move this step.
template <std::floating_point T, class FreeShare>
T lean_moved(T lean, int side, std::type_identity_t<T> grow, std::type_identity_t<T> back,
             std::type_identity_t<T> limit, FreeShare&& free_share) {
  static_assert(std::is_same_v<std::invoke_result_t<FreeShare, T>, T>,
                "free_share answers in the lean's own number type: return a T");
  if (side != 0) {
    lean = side > 0 ? lean + grow : lean - grow;
    if (lean > limit) lean = limit;
    if (lean < -limit) lean = -limit;
    return lean * std::forward<FreeShare>(free_share)(lean);
  }
  if (lean > 0) return lean > back ? lean - back : T(0);
  if (lean < 0) return -lean > back ? lean + back : T(0);
  return lean;
}

}  // namespace ge::move
