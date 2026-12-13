// engine/core/size.hpp: to_size keeps every value size_t can hold.
//
// ge:summary Test: core::to_size narrows byte counts without change
// ge:keywords test size size-t narrowing
// ge:skill testing
#include "core/size.hpp"

#include <cstdint>
#include <limits>

#include "check.hpp"

TEST(to_size_keeps_every_value_size_t_holds) {
  CHECK(ge::core::to_size(0) == 0);
  CHECK(ge::core::to_size(4096) == 4096);
  const uint64_t top = std::numeric_limits<size_t>::max();
  CHECK(ge::core::to_size(top) == std::numeric_limits<size_t>::max());
}
