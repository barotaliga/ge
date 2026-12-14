// A 64-bit byte count or offset as size_t, checked. Buffer sizes and file offsets are uint64_t
// everywhere (a GPU buffer's GetSize, a save chunk's offset), but memory calls take size_t, which
// is 32 bits on wasm32. `to_size` is the one place that narrowing happens: free on a 64-bit
// target, and on a 32-bit one a value past size_t stops the program with a line saying so (such a
// count can never be a real allocation there, so carrying on would only corrupt memory).
//
// ge:summary to_size: a uint64_t byte count narrowed to size_t, checked on 32-bit targets
// ge:keywords size size-t narrowing wasm32 32-bit byte-count offset shorten
// ge:skill write-code
// ge:test tests/core_size_test.cpp
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace ge::core {

inline size_t to_size(uint64_t v) {
  if constexpr (sizeof(size_t) < sizeof(uint64_t)) {
    if (v > (std::numeric_limits<size_t>::max)()) {  // parenthesised: windows.h defines max
      std::fprintf(stderr,
                   "core::to_size: %llu bytes do not fit this target's size_t; a count this "
                   "large is a corrupt size upstream: find where it was computed\n",
                   static_cast<unsigned long long>(v));
      std::abort();
    }
  }
  return static_cast<size_t>(v);
}

}  // namespace ge::core
