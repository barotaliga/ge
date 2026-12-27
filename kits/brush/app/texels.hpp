// AN ATLAS LEVEL'S BYTES, tens of megabytes: `resize` leaves what it adds unwritten, where a plain
// vector writes it all to zero on the one thread that asks. `fill_texels` then writes several
// levels side by side, each thread the first to touch its own pages, which is most of the cost.
//
// ge:summary A byte vector that resizes unwritten, and several atlas levels filled side by side
// ge:keywords texels atlas level uninitialised default-init allocator fill first-touch parallel
// ge:skill brush perf
// ge:test tests/brush_texels_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>
#include <vector>

#include "core/side_work.hpp"

namespace ge::brush::app {

// The standard allocator, except that an element given no value is left as the memory was.
template <class T>
struct Unwritten : std::allocator<T> {
  template <class U>
  struct rebind {
    using other = Unwritten<U>;
  };
  Unwritten() = default;
  template <class U>
  Unwritten(const Unwritten<U>&) noexcept {}
  template <class U>
  void construct(U* at) noexcept(std::is_nothrow_default_constructible_v<U>) {
    ::new (static_cast<void*>(at)) U;
  }
  template <class U, class... Args>
  void construct(U* at, Args&&... args) {
    ::new (static_cast<void*>(at)) U(std::forward<Args>(args)...);
  }
};

using Texels = std::vector<uint8_t, Unwritten<uint8_t>>;

// One level to be made `bytes` long (a multiple of 4), every texel of it `texel`.
struct TexelFill {
  Texels* level = nullptr;
  size_t bytes = 0;
  uint8_t texel[4] = {0, 0, 0, 0};
};

inline void fill_texels(const std::vector<TexelFill>& fills) {
  constexpr size_t kPiece = size_t{2} << 20;
  std::vector<std::pair<const TexelFill*, size_t>> pieces;
  for (const TexelFill& f : fills) {
    f.level->resize(f.bytes);
    for (size_t at = 0; at < f.bytes; at += kPiece) pieces.emplace_back(&f, at);
  }
  core::run_pieces(pieces.size(), {}, {}, [&](size_t i) {
    const auto [f, at] = pieces[i];
    uint32_t texel;
    std::memcpy(&texel, f->texel, 4);
    uint8_t* const to = f->level->data() + at;
    const size_t bytes = std::min(kPiece, f->bytes - at);
    if (texel == 0) {
      std::memset(to, 0, bytes);
      return;
    }
    for (size_t t = 0; t + 4 <= bytes; t += 4) std::memcpy(to + t, &texel, 4);
  });
}

}  // namespace ge::brush::app
